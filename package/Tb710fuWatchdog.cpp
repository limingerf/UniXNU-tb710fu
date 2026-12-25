/* SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 * Tb710fuWatchdog -- publish the IOWatchdog nub so /usr/libexec/watchdogd
 * can take its "service connected" branch instead of trapping with `brk #1`.
 *
 * Why this file exists
 * --------------------
 * watchdogd's connection body (verified offline with
 * .work/UniXNU/scripts/check-watchdogd-branches.py against
 * sha256 ded4c688e1c2add74acf3e7f9eea5fe2c2c569180ce81492221877944d913a01)
 * is:
 *
 *   IOServiceMatching("IOWatchdog")  @0x10000b454
 *   IOServiceGetMatchingService      @0x10000b448
 *   sysctlbyname("kern.hv_vmm_present") @0x10000bb5c
 *   IOServiceOpen(..., type=1)       @0x10000b460
 *   -> brk #1 at 0x10000ab0c when the service lookup returns 0 and
 *      kern.hv_vmm_present == 0 ("unable to lookup").
 *
 * So the daemon needs exactly one thing from the kernel: an IOService whose
 * C++ metaclass name is "IOWatchdog".  It does not need the SoC watchdog
 * hardware to work.
 *
 * That class is already linked into the kernel we ship: the prelinked
 * com.apple.driver.AppleARMWatchdogTimer kext contributes
 * __ZN10IOWatchdog10gMetaClassE, IOWatchdog::start/newUserClient/
 * checkWatchdog/userspaceCheckin and __ZTV10IOWatchdog (see
 * .work/kernel-44502932009-nm.txt).  What is missing on TB710FU is an
 * *instance*: the kext's personality is
 *
 *   IOProviderClass = AppleARMIODevice
 *   IONameMatch     = wdt,s5l8960x
 *
 * i.e. an Apple-silicon device-tree node that this board's ADT does not have,
 * so AppleARMWatchdogTimer::start() never runs and IOWatchdog::start() (which
 * AppleARMWatchdogTimer::start calls directly at 0xfffffe0008d08a44) never
 * runs either.  `ioreg IOWatchdog` on the device returns shown=0.
 *
 * Why we do not reimplement the driver
 * ------------------------------------
 * AppleARMWatchdogTimer carries ~50 MMIO/SMC methods (_readReg32,
 * _armWatchdogMechanism, _armAONWatchdogTmr, _setSMCWatchdogDeadline,
 * enablePanicLongPeriodWatchdog, ...) and 21 `start.cold.N` assertion paths.
 * SM8650 is not an Apple SoC; there is no register layout to reimplement
 * against.  What we *can* do is start the class that is already there, with
 * all of its userspace-checkin ABI (newUserClient, userspaceCheckin,
 * checkWatchdog, defang refcount) intact.
 *
 * Why we cannot use OSMetaClass::allocClassWithName()
 * ---------------------------------------------------
 * IOWatchdog::MetaClass::alloc() is `mov x0, #0; ret` at
 * 0xfffffe0008d0b6a0 -- the class is abstract-by-allocator, exactly like
 * IOHIDDevice (see package/Tb710fuInput/Tb710fuInputProbe.cpp, which
 * documents the same finding and works around it the same way).  So
 * allocClassWithName("IOWatchdog") returns NULL and we must construct the
 * object ourselves: class operator new, then the C2 constructor with the
 * live metaclass, then adopt the vtable the C2 installs for us.
 *
 * Why we cannot just call IOService::start(provider)
 * --------------------------------------------------
 * IOWatchdog::start(IOService *, uint64_t, uint64_t) is NOT virtual -- it is
 * absent from __ZTV10IOWatchdog and no 8-byte word in __TEXT/__DATA_CONST/
 * __DATA holds a pointer to it (checked over all 383 segments).  It is the
 * only code that allocates fWorkLoop/fCommandGate at [self+144]/[self+160],
 * and IOWatchdog::newUserClient dereferences both.  So the 3-argument start
 * must be called by address.  It ends by calling super::start(provider),
 * which is what publishes the service into the IOService plane.
 *
 * What starting it does (and does not) arm
 * ----------------------------------------
 * With no boot-arg, IOWatchdog::start() sets [self+168]=1 (SoC watchdog),
 * [self+169]=1, [self+172]=1, [self+139]=1 -- but the SoC watchdog *hardware*
 * is only ever armed by AppleARMWatchdogTimer::_armWatchdogMechanism, which
 * does not run here.  The userspace deadline [self+200] is initialised to
 * UINT64_MAX (disarmed) and is only armed to a 90 s deadline by
 * IOWatchdog::userspaceCheckin(), i.e. after watchdogd actually checks in.
 * checkWatchdog() panics only when that deadline expires.
 */

#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <libkern/OSKextLib.h>
#include <libkern/c++/OSDictionary.h>
#include <libkern/c++/OSMetaClass.h>
#include <libkern/c++/OSSymbol.h>
#include <libkern/libkern.h>
#include <mach/kmod.h>
#include <pexpert/pexpert.h>
#include <ptrauth.h>
#include <stdint.h>
#include <string.h>

extern "C" kmod_info_t g_kernel_kmod_info;

namespace {

/* Kernel virtual addresses as they appear in .work/kernel-44502932009-nm.txt.
 * The running kernel is slid; resolve_slide() recovers the delta. */
constexpr uintptr_t kIOWatchdogMetaClassVA = 0xfffffff00cb11900ULL; /* __ZN10IOWatchdog10gMetaClassE */
constexpr uintptr_t kIOWatchdogC2VA        = 0xfffffff008d0b604ULL; /* __ZN10IOWatchdogC2EPK11OSMetaClass */
constexpr uintptr_t kIOWatchdogNewVA       = 0xfffffff008d0b6acULL; /* __ZN10IOWatchdognwEm */
constexpr uintptr_t kIOWatchdogStartVA     = 0xfffffff008d0b6d8ULL; /* __ZN10IOWatchdog5startEP9IOServiceyy */
constexpr uintptr_t kIOWatchdogGlobalVA    = 0xfffffff00cb11928ULL; /* __ZN10IOWatchdog12_gIOWatchdogE */

typedef void (*CtorFn)(void *, const OSMetaClass *);
typedef void *(*NewFn)(size_t);
typedef bool (*StartFn)(void *, IOService *, uint64_t, uint64_t);

uintptr_t gWatchdogSlide;
bool gWatchdogSlideKnown;
const OSMetaClass *gWatchdogMeta;
uint32_t gWatchdogStarted;

const OSMetaClass *find_meta_class(const char *name)
{
	const OSSymbol *symbol = OSSymbol::withCString(name);
	const OSMetaClass *meta = nullptr;

	if (!symbol) {
		return nullptr;
	}
	meta = OSMetaClass::getMetaClassWithName(symbol);
	symbol->release();
	return meta;
}

bool resolve_slide(void)
{
	if (gWatchdogSlideKnown) {
		return gWatchdogMeta != nullptr;
	}
	gWatchdogSlideKnown = true;

	const OSMetaClass *meta = find_meta_class("IOWatchdog");
	if (!meta) {
		/* com.apple.driver.AppleARMWatchdogTimer is prelinked into the kernel
		 * cache, but its personality (wdt,s5l8960x) never matches on SM8650 so
		 * its C++ static constructors (IOWatchdog::gMetaClass) do not run until
		 * we explicitly load the kext by identifier. */
		const OSReturn loadRc =
		    OSKextLoadKextWithIdentifier("com.apple.driver.AppleARMWatchdogTimer");
		meta = find_meta_class("IOWatchdog");
		if (!meta) {
			printf("TB710FU Watchdog: metaclass IOWatchdog not in kernel (kext load=0x%x)\n",
			       (unsigned int)loadRc);
			return false;
		}
	}

	/* Match Tb710fuInputProbe.cpp: on macOS ARM64 the prelinked kernel runs at
	 * 0xfffffe00... which is numerically below the 0xfffffff0... static VA in
	 * kernel-*-nm.txt; unsigned two's-complement wrap-around preserves exact
	 * relative offsets for va + slide. */
	uintptr_t actual = (uintptr_t)meta;
	uintptr_t slide = actual - kIOWatchdogMetaClassVA;
	/* The kernel is mapped with 16 KiB pages; anything else means we matched
	 * a different kernel (or a decoy metaclass) and every offset below would
	 * be wrong. */
	if ((slide & 0x3fffull) != 0) {
		printf("TB710FU Watchdog: implausible kernel slide 0x%lx (actual=0x%lx)\n",
		       (unsigned long)slide, (unsigned long)actual);
		return false;
	}

	gWatchdogSlide = slide;
	gWatchdogMeta = meta;
	return true;
}

template <typename Fn>
Fn rebase(uintptr_t va)
{
	void *address = (void *)(va + gWatchdogSlide);
	return reinterpret_cast<Fn>(ptrauth_sign_unauthenticated(
	    address, ptrauth_key_function_pointer, 0));
}

constexpr unsigned kWatchdogVtableSlots = 276u;
constexpr uint16_t kWatchdogMetaClassBaseDiversity = 0xcda1u;
constexpr unsigned kWatchdogPureSlot0 = 272u; /* +0x880 */
constexpr unsigned kWatchdogPureSlot1 = 273u; /* +0x888 */
constexpr unsigned kWatchdogPureSlot2 = 274u; /* +0x890 */

static const uint16_t kWatchdogVtableDiversity[kWatchdogVtableSlots] = {
    0x3771u, 0x56b7u, 0xbaa2u, 0x3607u, 0x2e4au, 0x3a87u, 0x89a9u, 0xfffcu, 0xfc74u, 0x5635u, 0xbe60u, 0x32e5u,
    0x9209u, 0xb518u, 0x565fu, 0xab6du, 0x8ee2u, 0x46e9u, 0xe986u, 0x7ec6u, 0xb1d4u, 0x4a6au, 0xedc5u, 0x0112u,
    0xb5b6u, 0x2429u, 0x69d8u, 0x682cu, 0x7886u, 0x1f38u, 0x3b4bu, 0xb785u, 0xe3f2u, 0x5a9bu, 0xfb88u, 0x9439u,
    0x69d2u, 0x3c13u, 0x7d04u, 0x5c68u, 0x6a10u, 0x7a2au, 0xaf75u, 0x137eu, 0x0655u, 0xb634u, 0xd8c1u, 0xf903u,
    0x7094u, 0x29d3u, 0x8344u, 0x4e01u, 0x0103u, 0x2aafu, 0xaa49u, 0x93adu, 0x1fd6u, 0xeab2u, 0x1e42u, 0xd6dfu,
    0x8d1bu, 0xfaa7u, 0x9bb1u, 0x6307u, 0xf467u, 0x4f9eu, 0xca63u, 0xb616u, 0xfc65u, 0xcd21u, 0xaeb2u, 0xb713u,
    0xa726u, 0x1e4bu, 0x8cadu, 0x6e18u, 0x7974u, 0x43aau, 0x12e9u, 0x4578u, 0x4275u, 0xff53u, 0x1814u, 0x122eu,
    0x13f6u, 0x1d35u, 0xacb1u, 0x7eb0u, 0x1262u, 0x82ebu, 0x164eu, 0x37a5u, 0xb659u, 0x6c51u, 0xa20fu, 0xb3b6u,
    0x6bcbu, 0x5a20u, 0x5062u, 0x00d7u, 0x7c85u, 0x8a26u, 0x3539u, 0x688bu, 0x1e60u, 0x1955u, 0x0689u, 0xc256u,
    0xa383u, 0xf021u, 0x1f0au, 0xb4bbu, 0x8ffcu, 0xb5b9u, 0x8764u, 0x5d96u, 0x80d9u, 0x0c9cu, 0x5d0au, 0xcbccu,
    0x617du, 0x848au, 0x2312u, 0x3540u, 0xc257u, 0x3025u, 0x9fc2u, 0x5038u, 0xc666u, 0x6cc3u, 0x550cu, 0xa19au,
    0xa51bu, 0x4577u, 0x573cu, 0x1a4eu, 0x6c3du, 0xb049u, 0xc4b2u, 0xa40cu, 0x2275u, 0xb5aeu, 0xa7deu, 0xae96u,
    0xc369u, 0x4963u, 0x0a6cu, 0xe6f4u, 0x728eu, 0x694fu, 0x70deu, 0x14c3u, 0x5672u, 0xb7e1u, 0x227du, 0xabfeu,
    0x6ceau, 0xd052u, 0x7594u, 0xc960u, 0xbb00u, 0x84cfu, 0xf137u, 0x7c4eu, 0xb8b1u, 0xdfbau, 0x56a1u, 0xa315u,
    0x851du, 0xa2f8u, 0xce49u, 0x11d5u, 0xe617u, 0x9643u, 0x63aeu, 0x1096u, 0x8cf3u, 0x13a6u, 0x5fa0u, 0x42b6u,
    0x15d7u, 0x721du, 0x51f7u, 0x0bd5u, 0x18ecu, 0x8603u, 0xcf30u, 0xc90du, 0x7d59u, 0x4897u, 0x3c68u, 0xb085u,
    0x4529u, 0x639fu, 0xccfbu, 0x55ebu, 0xe933u, 0xaec3u, 0x5ec5u, 0x5219u, 0xc6b2u, 0x8a43u, 0x4a20u, 0xd9f2u,
    0x981au, 0xa27fu, 0xc4f9u, 0x6b87u, 0x60a1u, 0x7e78u, 0x36aau, 0x86efu, 0x9be9u, 0x7318u, 0x93b7u, 0x638eu,
    0x61a6u, 0x9175u, 0x136bu, 0xdb58u, 0x4a31u, 0x0988u, 0x5393u, 0xabe0u, 0x0ad9u, 0x6c99u, 0xd52du, 0xe213u,
    0x308fu, 0xd78du, 0x3a1du, 0xa390u, 0x240bu, 0x1b89u, 0x8d3cu, 0x2652u, 0x7f14u, 0x0759u, 0x63c4u, 0x800fu,
    0x9cc2u, 0x02acu, 0x785fu, 0xcc6bu, 0x82cdu, 0x808eu, 0x37ceu, 0xa4c7u, 0xe8deu, 0xa343u, 0x4bc0u, 0xf8a6u,
    0xac7fu, 0x7974u, 0xea1bu, 0x4b35u, 0x9eb4u, 0x595au, 0x5b2bu, 0x699eu, 0x2b52u, 0xf40eu, 0x0ddbu, 0x0f88u,
    0x8700u, 0x36c3u, 0x058eu, 0xf16eu, 0x3a71u, 0xda1eu, 0x10b6u, 0x8654u, 0xe2f7u, 0x59b4u, 0x7d00u, 0xb78au,
};

alignas(16) uint64_t gWatchdogVtable[kWatchdogVtableSlots];

uint64_t watchdog_pure_virtual_noop(void *self, uint64_t a1, uint64_t a2, uint64_t a3)
{
	(void)self;
	(void)a1;
	(void)a2;
	(void)a3;
	return 0u;
}

bool adopt_watchdog_vtable(IOService *service)
{
	void *live = ptrauth_strip(*(void **)(void *)service, ptrauth_key_cxx_vtable_pointer);
	if (!live || ((uintptr_t)live >> 48) < 0x8000u) {
		printf("TB710FU Watchdog: live vtable pointer unusable\n");
		return false;
	}
	for (unsigned i = 0u; i < kWatchdogVtableSlots; ++i) {
		const uint64_t entry = ((const uint64_t *)live)[i];
		const void *raw = ptrauth_strip((const void *)(uintptr_t)entry,
		                                ptrauth_key_function_pointer);
		if (!entry || ((uintptr_t)raw >> 48) < 0x8000u) {
			printf("TB710FU Watchdog: vtable slot %u invalid\n", i);
			return false;
		}
		gWatchdogVtable[i] = (uint64_t)(uintptr_t)ptrauth_sign_unauthenticated(
		    (void *)raw, ptrauth_key_function_pointer,
		    ptrauth_blend_discriminator((void *)&gWatchdogVtable[i],
		                                kWatchdogVtableDiversity[i]));
	}

	/* Replace IOWatchdog's three pure-virtual SoC watchdog hardware slots
	 * (+0x880/+0x888/+0x890) with safe no-ops so IOWatchdog::start() and
	 * watchdogd check-ins never trap on ___cxa_pure_virtual. */
	void *noopRaw = ptrauth_strip((void *)&watchdog_pure_virtual_noop,
	                              ptrauth_key_function_pointer);
	const unsigned pureSlots[3] = {kWatchdogPureSlot0, kWatchdogPureSlot1, kWatchdogPureSlot2};
	for (unsigned k = 0u; k < 3u; ++k) {
		const unsigned s = pureSlots[k];
		gWatchdogVtable[s] = (uint64_t)(uintptr_t)ptrauth_sign_unauthenticated(
		    noopRaw, ptrauth_key_function_pointer,
		    ptrauth_blend_discriminator((void *)&gWatchdogVtable[s],
		                                kWatchdogVtableDiversity[s]));
	}

	*(void **)(void *)service = ptrauth_sign_unauthenticated(
	    (void *)gWatchdogVtable, ptrauth_key_cxx_vtable_pointer,
	    ptrauth_blend_discriminator((void *)service, kWatchdogMetaClassBaseDiversity));
	return true;
}

} /* namespace */

/*
 * Entry point, weak-imported and called from package/Macos27Services.cpp the
 * same way tb710fu_input_start() and tb710fu_cpufreq_start() are.
 */
extern "C" void
tb710fu_watchdog_start(void)
{
	uint32_t expected = 0;
	if (!__atomic_compare_exchange_n(&gWatchdogStarted, &expected, 1u, false,
	                                 __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		return;
	}

	unsigned int enabled = 1;
	if (PE_parse_boot_argn("tb710fu-watchdog", &enabled, sizeof(enabled)) &&
	    enabled == 0u) {
		printf("TB710FU Watchdog: disabled by tb710fu-watchdog=0\n");
		return;
	}

	if (!resolve_slide()) {
		return;
	}

	/* Already started by someone else?  _gIOWatchdog is set at the end of
	 * IOWatchdog::start(); starting twice would leak a work loop. */
	void *const *global = (void *const *)(kIOWatchdogGlobalVA + gWatchdogSlide);
	if (*global) {
		printf("TB710FU Watchdog: IOWatchdog already running\n");
		return;
	}

	const OSMetaClass *meta = gWatchdogMeta;
	const unsigned int classSize = meta->getClassSize();
	/* IOWatchdog::MetaClass::MetaClass passes 0xf8 (248 bytes) on macOS 27.3. */
	if (classSize < 128u || classSize > 4096u) {
		printf("TB710FU Watchdog: implausible IOWatchdog size %u\n", classSize);
		return;
	}

	OSDictionary *matching = IOService::serviceMatching("IOResources");
	IOService *resources = matching
	    ? IOService::waitForMatchingService(matching, 5000000000ULL)
	    : nullptr;
	if (matching) {
		matching->release();
	}
	if (!resources) {
		printf("TB710FU Watchdog: no IOResources\n");
		return;
	}

	NewFn allocate = rebase<NewFn>(kIOWatchdogNewVA);
	CtorFn construct = rebase<CtorFn>(kIOWatchdogC2VA);
	StartFn start = rebase<StartFn>(kIOWatchdogStartVA);

	void *storage = allocate(classSize);
	if (!storage) {
		printf("TB710FU Watchdog: allocation failed\n");
		resources->release();
		return;
	}

	construct(storage, meta);

	IOService *service = reinterpret_cast<IOService *>(storage);
	if (!adopt_watchdog_vtable(service)) {
		service->release();
		resources->release();
		return;
	}
	if (!service->init()) {
		printf("TB710FU Watchdog: IOWatchdog init failed\n");
		service->release();
		resources->release();
		return;
	}
	if (!service->attach(resources)) {
		printf("TB710FU Watchdog: IOWatchdog attach failed\n");
		service->release();
		resources->release();
		return;
	}

	/* The three-argument overload takes (provider, arg2, arg3); the real
	 * caller passes (provider, 0, flags) and we have no flags to pass. */
	if (!start(storage, resources, 0, 0)) {
		printf("TB710FU Watchdog: IOWatchdog start failed\n");
		service->detach(resources);
		service->release();
		resources->release();
		return;
	}

	/* watchdogd looks up an IOService with IOPMUPrimary=true right after
	 * opening IOWatchdog, and aborts via os_assert if none exists. */
	service->setProperty("IOPMUPrimary", 1ULL, 32);
	service->registerService();
	resources->release();
	printf("TB710FU Watchdog: IOWatchdog published, watchdogd can connect\n");
}
