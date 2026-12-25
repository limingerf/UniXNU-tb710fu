// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "AvdFrames.h"
#include <cassert>
using namespace avd26;

int main() {
    Frames f;
    Submission s{};
    SurfaceRecord surface{};
    s.selected = s.alternate = surface.key = 42;
    surface.surfaceId = 42;
    s.sequence = 0xffffffff;
    const auto a = f.reserve(s, surface);
    assert(a && !f.idle());
    s.sequence = 0;
    assert(!f.reserve(s, surface));
    surface.surfaceId = 43;
    s.selected = s.alternate = surface.key = 43;
    const auto b = f.reserve(s, surface);
    assert(b && a != b);
    s.sequence = 16;
    s.selected = s.alternate = surface.key = surface.surfaceId = 44;
    assert(!f.reserve(s, surface));
    assert(!f.find(0) && !f.retire(-1));
    // CAPTURE results arrive in reverse order. An input buffer index
    // or a zero-based sequence must never be used as the Iris tag.
    uint64_t args[6];
    assert(f.oldest() == f.find(a));
    f.oldest()->arguments(args, 0x13b);
    assert(args[2] == 0x13b && args[3] == 15);
    f.find(b)->arguments(args);
    Event e{};
    assert(event(0,args,6,e) && !e.value && !e.extra[1]);
    assert(f.retire(b) && !f.retire(b));
    const auto c = f.reserve(s, surface);
    assert(c != b && c && !f.find(b));
    f.find(a)->arguments(args);
    assert(event(0,args,6,e) && e.value == UINT32_MAX && e.extra[1] == 15);
    assert(f.retire(a));
    assert(f.oldest() == f.find(c));
    assert(f.find(c)->sequence == 16 && f.retire(c) && f.idle());
    assert(!f.oldest());
}
