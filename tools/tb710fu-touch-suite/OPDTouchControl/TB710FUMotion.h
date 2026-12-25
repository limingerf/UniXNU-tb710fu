#pragma once
#include <sys/sysctl.h>
#include <cstdio>
#include <cstdlib>

static inline int tbQuarterTurn(int x, int y, int z) {
    // Flat or oblique poses are not rotation requests.
    if (std::abs(z) > 7500) return -1;
    if (std::abs(x) > 6500 && std::abs(y) < 4000) return x > 0 ? 0 : 2;
    if (std::abs(y) > 6500 && std::abs(x) < 4000) return y > 0 ? 1 : 3;
    return -1;
}

static inline int tbReadQuarterTurn() {
    const char *sources[] = { "kern.tb710fu_gravity", "kern.tb710fu_accel" };
    for (const char *name : sources) {
        char buf[64] = {};
        size_t n = sizeof(buf) - 1;
        int x, y, z;
        if (!sysctlbyname(name, buf, &n, nullptr, 0) &&
            std::sscanf(buf, "%d,%d,%d", &x, &y, &z) == 3)
            return tbQuarterTurn(x, y, z);
    }
    return -1;
}
