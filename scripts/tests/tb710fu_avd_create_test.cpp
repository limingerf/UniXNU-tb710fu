// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "AvdCreate.h"
#include "AvdReplay.h"
#include <cassert>
#include <cstring>

using namespace avd26;

int main() {
    uint8_t request[464] = {128,0,0,0,96}, out[200], control[60];
    request[0x11c] = 6;
    request[0x15c] = 1;
    request[0x128] = 5;
    request[0x13d] = 7;
    memset(out, 0xdb, sizeof out);
    memset(control, 0xcd, sizeof control);
    static_assert(CreateStorage::ringSize == 58624, "16 client slots");
    CreateStorage regions{0x100000000ull, 0x200000000ull, 0x300000000ull};
    UserParserProfile p{0x1a,0,1,0,1048576};
    static_assert(!parserAvailable(13) && !parserAvailable(14) && !parserAvailable(0x193));
    unsigned real = 0;
    for (uint32_t type = 0; type < 512; ++type) real += parserAvailable(type);
    assert(real == 16);
    auto create = [&] { return regions.encode(p, {request,464}, out, 200, control, 60); };
    assert(!regions.encode(p,{request,464},out,199,control,60));
    assert(!regions.encode(p,{request,464},out,200,control,59));
    p.deviceCount = 0;
    assert(!create());
    p.deviceCount = 1;
    assert(p.entryBytes(3840, 2160) == 0x100000);
    p.maxInstructionEntryBytes = 0x800000;
    assert(!p.valid());
    p.deviceType = 0x12d;
    assert(p.valid());
    assert(p.entryBytes(4096, 2024) == 0x100000);
    assert(p.entryBytes(3840, 2160) == 0x800000);
    p.maxInstructionEntryBytes = 16384;
    assert(!create());
    p.maxInstructionEntryBytes = 0x800000;
    regions.auxiliaryAddress = regions.ringAddress;
    assert(!create() && out[0] == 0xdb && control[0] == 0xcd);
    regions.auxiliaryAddress = 0x200000000ull;
    request[0x11c] = 3;
    assert(!create());
    request[0x11c] = 6;
    request[0x15c] = 4;
    assert(!create());
    request[0x15c] = 1;
    assert(create());
    assert(word(out + 0x14) == 1 && word(out + 0x1c) == 2 && word(out + 0x2c) == 3);
    assert(word(out + 0x38) == 1048576 && word(out + 0x40) == 0x12d);
    assert(word(out + 0x44) == 0 && word(out + 0xb4) == 1 && !word(out + 0xc4));
    assert(control[0] == 1 && control[1] == 6 && control[2] == 1 && !control[3]);
    assert(!memcmp(control + 4, request, 8) && control[16] == 1 && control[17] == 1);
    assert(!control[59]);
    ParsedSession parsed;
    assert(ParsedSession::read({out,200},parsed) && !parsed.supportsReplay(Codec::AVC));
    // Sequence properties appear only after user-side parsing.
    memcpy(out + 0x48, request, 8);
    assert(ParsedSession::read({out,200},parsed) && parsed.supportsReplay(Codec::AVC));
}
