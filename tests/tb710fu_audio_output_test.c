/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* macOS: xcrun clang -Wall -Wextra -Werror -Ipackage/Tb710fuAudio
 * tests/tb710fu_audio_output_test.c -framework CoreFoundation -framework IOKit
 * -o audio-output-test && ./audio-output-test */
#include <IOKit/IOKitLib.h>
#include <assert.h>
#include <stdio.h>

/* Simulate an unavailable service until the test supplies a mapped header. */
static io_service_t noService(mach_port_t port, CFDictionaryRef match)
{
    (void)port;
    CFRelease(match);
    return IO_OBJECT_NULL;
}
static uint32_t selectors[16], count, failSelector;
static int32_t args[16];
static kern_return_t recordCall(io_connect_t connect, uint32_t selector, const uint64_t *in,
                                uint32_t n, uint64_t *out, uint32_t *nout)
{
    assert(connect == 1 && n == 1 && !out && !nout && count < 16);
    selectors[count] = selector;
    args[count++] = (int32_t)in[0];
    return selector == failSelector ? kIOReturnError : kIOReturnSuccess;
}
#define IOServiceGetMatchingService noService
#define IOConnectCallScalarMethod recordCall
#include "../hal/Tb710fuAudioPlugIn.c"

static CFPropertyListRef state;
static OSStatus readError, writeError;
static unsigned writes;
static OSStatus copyState(AudioServerPlugInHostRef host, CFStringRef key, CFPropertyListRef *out)
{
    assert(host && CFEqual(key, kOutputStateKey));
    assert(!pthread_mutex_trylock(&gLock));
    pthread_mutex_unlock(&gLock);
    *out = state ? CFRetain(state) : NULL;
    return readError;
}
static OSStatus writeState(AudioServerPlugInHostRef host, CFStringRef key, CFPropertyListRef value)
{
    assert(host && CFEqual(key, kOutputStateKey));
    assert(!pthread_mutex_trylock(&gLock));
    pthread_mutex_unlock(&gLock);
    ++writes;
    if (writeError) return writeError;
    if (state) CFRelease(state);
    state = CFRetain(value);
    return 0;
}
static const AudioServerPlugInHostInterface host = {
    .CopyFromStorage = copyState, .WriteToStorage = writeState
};
static OSStatus set(AudioObjectID obj, AudioObjectPropertySelector sel, const void *p)
{
    AudioObjectPropertyAddress addr = {sel, kAudioObjectPropertyScopeGlobal, 0};
    return SetPropertyData(NULL, obj, 0, &addr, 0, NULL, 4, p);
}
static void reload(float volume, UInt32 muted)
{
    count = 0;
    assert(!Initialize(NULL, &host));
    assert(gVolumeScalar == volume && gMuted == muted);
}
static void invalid(Float64 value, CFTypeRef flag)
{
    CFNumberRef v = CFNumberCreate(NULL, kCFNumberFloat64Type, &value);
    const void *keys[] = {CFSTR("volume"), CFSTR("muted")};
    const void *values[] = {v, flag};
    CFRelease(state);
    state = CFDictionaryCreate(NULL, keys, values, flag ? 2 : 1,
                              &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(v);
    reload(0, 1);
}

int main(void)
{
    const UInt32 yes = 1, no = 0;
    const Float32 low = 0.125f, zero = 0, db = -40, bad = NAN;
    const AudioObjectPropertySelector scalar = kAudioLevelControlPropertyScalarValue;
    const AudioObjectPropertySelector mute = kAudioBooleanControlPropertyValue;
    reload(0, 1);
    assert(!writes && !gShared);
    assert(StartIO(NULL, kObjDevice, 0) != 0 && !gIoUsers);
    assert(!set(kObjVolume, scalar, &low));
    reload(low, 1);
    assert(!set(kObjMute, mute, &no));
    reload(low, 0);
    assert(!set(kObjInVolume, scalar, &low) && writes == 2);
    assert(set(kObjVolume, scalar, &bad) != 0 && writes == 2);
    readError = kAudioHardwareUnspecifiedError;
    reload(0, 1);
    readError = 0;
    reload(low, 0);

    static Tb710fuAudioSharedHeader header;
    gShared = &header;
    gConnect = 1;
    failSelector = kTb710fuAudioSetVolume;
    assert(StartIO(NULL, kObjDevice, 0) != 0 && !gIoUsers);
    assert(count == 2 && selectors[1] == kTb710fuAudioSetMute && args[1] == 1);
    count = 0;
    failSelector = kTb710fuAudioStart;
    assert(StartIO(NULL, kObjDevice, 0) != 0 && !gIoUsers);
    assert(count == 4 && selectors[3] == kTb710fuAudioStop);
    count = failSelector = 0;
    assert(!StartIO(NULL, kObjDevice, 0) && count == 3);
    assert(selectors[0] == kTb710fuAudioSetVolume && args[0] == -36);
    assert(selectors[1] == kTb710fuAudioSetMute && args[1] == 0);
    assert(selectors[2] == kTb710fuAudioStart && writes == 2);
    count = 0;
    failSelector = kTb710fuAudioSetMute;
    assert(set(kObjMute, mute, &yes) != 0 && gMuted);
    assert(selectors[count-1] == kTb710fuAudioSetVolume && args[count-1] == -96);
    assert(set(kObjMute, mute, &no) != 0 && gMuted);
    assert(selectors[count-1] == kTb710fuAudioSetVolume && args[count-1] == -96);
    assert(!StopIO(NULL, kObjDevice, 0));
    assert(StartIO(NULL, kObjDevice, 0) != 0 && !gIoUsers);
    failSelector = 0;
    reload(low, 1);
    assert(!set(kObjMute, mute, &yes));
    reload(low, 1);
    assert(count == 2 && selectors[0] == kTb710fuAudioSetMute && args[0] == 1);
    assert(selectors[1] == kTb710fuAudioSetVolume && args[1] == -36);
    assert(!set(kObjVolume, kAudioLevelControlPropertyDecibelValue, &db));
    reload(dbToScalar(db), 1);
    writeError = kAudioHardwareUnspecifiedError;
    assert(set(kObjVolume, scalar, &zero) == writeError && gVolumeScalar == zero);
    writeError = 0;
    assert(!set(kObjVolume, scalar, &zero));
    reload(0, 1);
    assert(args[1] == -96);
    invalid(1, NULL);
    invalid(1, CFSTR("false"));
    invalid(1.1, kCFBooleanFalse);
    invalid(-1, kCFBooleanFalse);
    invalid(NAN, kCFBooleanFalse);
    CFRelease(state);
    puts("PASS: output storage, mute/gain ordering, late device and error paths");
    return 0;
}
