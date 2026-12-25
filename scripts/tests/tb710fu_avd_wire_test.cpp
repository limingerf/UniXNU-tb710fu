// SPDX-License-Identifier: BSD-2-Clause-Patent
// Offline synthetic records only. No IOConnect calls or device access.
#include "AvdWire.h"
#include <cassert>
#include <cstring>
using namespace avd26;

int main() {
    uint8_t map[48] = {42}, reply[176] = {}, unmap[184] = {};
    SurfaceRecord record;
    reply[0x98] = 9;
    assert(!record.bind({map,48},{reply,176}));
    reply[0x98] = 42;
    assert(record.bind({map, sizeof map}, {reply, sizeof reply}));
    assert(!record.bind({map, sizeof map}, {reply, sizeof reply}));
    assert(record.surfaceId == 42 && record.key == 42);
    memcpy(unmap, reply, sizeof reply);
    unmap[176] = 1; // Unmap adds a trailer.

    uint8_t command[2888] = {};
    command[0x12c] = 34;
    command[0x128] = command[0x150] = 42;
    command[0x154] = 10;
    command[0x158] = 1;
    command[0x14c] = 2;
    command[0x164] = 7;
    command[0x568] = 11;
    Submission frame{};
    assert(submission({command, sizeof command}, frame));
    assert(record.selectedBy(frame) && frame.slot() == 2);
    uint32_t a, b;
    assert(frame.pair(0, a, b) && a == 7 && b == 0);
    assert(frame.pair(1, a, b) && a == 0 && b == 11);
    assert(!frame.pair(2, a, b));
    command[0x158] = 0;
    assert(submission({command, sizeof command}, frame) && !record.selectedBy(frame));
    command[0x128] = command[0x154] = 42;
    assert(submission({command, sizeof command}, frame) && record.selectedBy(frame));

    Event completion;
    uint64_t args[] = {0, 23, 0, 2, 14, 7};
    assert(event(0, args, 6, completion));
    assert(sameSlot(frame, completion) && completion.value == 23 && completion.extra[2] == 14);
    args[2] = uint64_t(-9);
    assert(event(0,args,6,completion) && completion.status() == -9 && completion.slot() == 2);
    args[2] = 0;
    args[3] = 3;
    assert(event(0, args, 6, completion) && !sameSlot(frame, completion));
    args[0] = 1;
    assert(event(0, args, 6, completion) && !sameSlot(frame, completion));
    assert(!completion.extra[1] && !completion.extra[2]);
    assert(!event(1, args, 6, completion));
    assert(!event(0, args, 5, completion));
    assert(!sameSlot(frame, completion));
    assert(!submission({command, sizeof command - 1}, frame));
    assert(!frame.pair(0, a, b));
    command[0x14c] = 0;
    command[0x14d] = 1;
    assert(submission({command, sizeof command}, frame) && frame.pair(255, a, b));
    command[0x14c] = 1;
    assert(!submission({command, sizeof command}, frame));

    unmap[175] = 1;
    assert(!record.release({unmap, sizeof unmap}));
    unmap[175] = 0;
    assert(record.release({unmap, sizeof unmap}));
    assert(!record.release({unmap, sizeof unmap}));
    map[0] = 0;
    assert(!record.bind({map, sizeof map}, {reply, sizeof reply}));
    assert(!Bytes({command, sizeof command}).matches(static_cast<Method>(99)));
}
