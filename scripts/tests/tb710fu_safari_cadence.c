// SPDX-License-Identifier: BSD-2-Clause-Patent
// Sample callback cadence on macOS without recording screen content.
// Each line is a wall-clock timestamp (microseconds) for pairing with
// Date.now() on a local page. This does not measure panel presentation.
#include <CoreVideo/CoreVideo.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

enum { Capacity = 16000 };
static atomic_uint count;
static uint64_t ticks[Capacity];

static CVReturn tick(CVDisplayLinkRef link, const CVTimeStamp *now,
                     const CVTimeStamp *output, CVOptionFlags in,
                     CVOptionFlags *out, void *context)
{
    (void)link; (void)now; (void)output; (void)in; (void)out; (void)context;
    // One display link, one callback thread. Publish only completed entries.
    unsigned i = atomic_load_explicit(&count, memory_order_relaxed);
    if (i < Capacity) {
        ticks[i] = clock_gettime_nsec_np(CLOCK_REALTIME) / 1000;
        atomic_store_explicit(&count, i + 1, memory_order_release);
    }
    return kCVReturnSuccess;
}

int main(void)
{
    CVDisplayLinkRef link = NULL;
    if (CVDisplayLinkCreateWithActiveCGDisplays(&link)) return 1;
    if (CVDisplayLinkSetOutputCallback(link, tick, NULL) || CVDisplayLinkStart(link)) {
        CVDisplayLinkRelease(link);
        return 1;
    }
    sleep(30);
    CVReturn status = CVDisplayLinkStop(link);
    CVDisplayLinkRelease(link);
    unsigned n = atomic_load_explicit(&count, memory_order_acquire);
    if (status || n < 2 || n == Capacity) return 1;
    for (unsigned i = 0; i < n; ++i) printf("%llu\n", (unsigned long long)ticks[i]);
    return 0;
}
