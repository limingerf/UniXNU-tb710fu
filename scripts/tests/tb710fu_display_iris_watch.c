// SPDX-License-Identifier: BSD-2-Clause-Patent
// Run over SSH and retain stdout on the host if the tablet stops responding.
#include <CoreVideo/CoreVideo.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <time.h>
#include <unistd.h>

static atomic_uint ticks;

static CVReturn tick(CVDisplayLinkRef link, const CVTimeStamp *now,
                     const CVTimeStamp *output, CVOptionFlags in,
                     CVOptionFlags *out, void *context)
{
    (void)link; (void)now; (void)output; (void)in; (void)out; (void)context;
    atomic_fetch_add_explicit(&ticks, 1, memory_order_relaxed);
    return kCVReturnSuccess;
}

static int snapshot(void)
{
    char buf[16384];
    size_t len = sizeof(buf) - 1;
    if (sysctlbyname("hw.tb710fu_iris33_status", buf, &len, NULL, 0)) {
        perror("iris status");
        return 1;
    }
    buf[len] = 0;
    char *vt = strstr(buf, "iris33-vtpv:");
    if (!vt) return 1;
    char *end = strpbrk(vt, "\r\n");
    if (end) *end = 0;
    end = strstr(vt, " log=");
    if (end) *end = 0;
    // Never record driver message bodies or page content.
    printf("t_ms=%llu ticks=%u %s\n",
           (unsigned long long)(clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 1000000),
           atomic_exchange_explicit(&ticks, 0, memory_order_relaxed), vt);
    return fflush(stdout) != 0;
}

int main(int argc, char **argv)
{
    char *end;
    errno = 0;
    long seconds = argc == 2 ? strtol(argv[1], &end, 10) : 0;
    if (errno || seconds < 1 || seconds > 3600 || *end) {
        fprintf(stderr, "usage: %s SECONDS (1..3600)\n", argv[0]);
        return 2;
    }
    CVDisplayLinkRef link = NULL;
    if (CVDisplayLinkCreateWithActiveCGDisplays(&link) != kCVReturnSuccess) return 1;
    int status = 1;
    if (CVDisplayLinkSetOutputCallback(link, tick, NULL) == kCVReturnSuccess &&
        CVDisplayLinkStart(link) == kCVReturnSuccess) {
        for (long i = 0; i <= seconds; i++) {
            if (i) sleep(1);
            status = snapshot();
            if (status) break;
        }
        CVDisplayLinkStop(link);
    }
    CVDisplayLinkRelease(link);
    return status;
}
