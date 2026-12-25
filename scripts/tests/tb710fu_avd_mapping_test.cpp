// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "AvdDispatch.h"
#include "AvdFrames.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace avd26;

static void put(uint8_t *p, uint32_t value) {
    memcpy(p, &value, 4);
}

int main() {
    Stream stream{irisParser, Codec::AVC, 128, 96, 100, 8, 40};
    uint8_t create[464] = {128,0,0,0,96};
    create[0x15c] = 1;
    create[0x11c] = 6;
    assert(stream.matches({create,464}));
    stream.depth = 10;
    assert(!stream.valid());
    stream.codec = Codec::HEVC;
    stream.profileId = 2;
    assert(stream.valid() && !stream.matches({create,464}));
    create[0x15c] = 2;
    assert(stream.matches({create,464}));
    stream.profile.deviceType = 0;
    assert(!stream.valid());
    assert(!permitted(Stage::Initial,Method::Create));
    assert(permitted(Stage::Initial,Method::Receiver));
    assert(permitted(Stage::Registered,Method::Create));
    assert(!permitted(Stage::Running,Method::CryptSession));
    assert(!permitted(Stage::Draining,Method::Submit));
    assert(permitted(Stage::Draining,Method::Unmap));
    assert(!permitted(Stage::Closed,Method::DeviceType));
    assert(permitted(Stage::Closed,Method::Unmap));
    assert(!permitted(Stage::Closed,Method::Destroy));
    static_assert(sizeof(Mapping) < 256, "bounded connection table");

    uint8_t request[48] = {7}, lookup[0xc68] = {}, drop[184] = {};
    request[8] = request[40] = 1;
    request[20] = 3;
    put(lookup,0xdeadbeef);
    put(lookup+0x18,7);
    put(lookup+0x20,18432);
    put(lookup+0x48,0x34323076);
    put(lookup+0x58,2);
    put(lookup+0x88,128);
    put(lookup+0x90,96);
    put(lookup+0xa8,128);
    put(lookup+0xb0,12288);
    put(lookup+0x120,64);
    put(lookup+0x128,48);
    put(lookup+0x138,12288);
    put(lookup+0x140,128);
    put(lookup+0x148,6144);
    Mapping m;
    const Bytes req{request,48}, unmap{drop,184};
    auto bind = [&] { return m.surface(req,{lookup,sizeof lookup},128,96); };
    {
        uint8_t packed[sizeof lookup];
        memcpy(packed, lookup, sizeof lookup);
        put(packed+0x48, 0x70343230);
        put(packed+0xb8, 0x01030004);
        put(packed+0x150, 0x01030008);
        put(packed+0xa8, 172);
        put(packed+0xb0, 172*96);
        put(packed+0x138, 172*96);
        put(packed+0x140, 172);
        put(packed+0x148, 172*48);
        put(packed+0x20, 172*144);
        Mapping pm;
        assert(pm.surface(req,{packed,sizeof packed},128,96));
        pm = {};
        packed[0xb8] = 2;
        assert(!pm.surface(req,{packed,sizeof packed},128,96));
    }
    request[41] = 2;
    assert(!bind());
    request[41] = 1;
    assert(bind());
    request[41] = 0;
    assert(!m.addRef(req));
    m = {};
    for (auto at : {0x80,0x18,0xf4,0x18c,0xb0,0x148,0x120,0x138}) {
        lookup[at] ^= 1;
        assert(!bind() && !m.refs);
        lookup[at] ^= 1;
    }
    assert(bind() && !bind());
    request[5] = request[46] = 7;
    assert(m.matches(req));
    assert(!wideWord(m.reply) && word(m.reply+0x98) == 7 && word(m.reply+0x38) == 12288);
    assert(word(m.reply+0x50) == 128 && word(m.reply+0x68) == 64 &&
           word(m.reply+0x74) == 48 && word(m.reply+0x80) == 6144);
    assert(m.addRef(req) && m.refs == 2);
    request[0] = 8;
    assert(!m.addRef(req));
    request[0] = 7;
    memcpy(drop,m.reply,176);
    SurfaceRecord surface;
    assert(surface.bind(req,m.descriptor()));
    Frames pending;
    Submission frame{};
    frame.selected = frame.alternate = 7;
    const auto tag = pending.reserve(frame,surface);
    assert(tag && pending.busy(7) && !pending.busy(8));
    assert(m.removeRef(unmap,pending.busy(7)) && m.refs == 1);
    assert(!m.removeRef(unmap,pending.busy(7)));
    assert(pending.retire(tag) && !pending.busy(7));
    drop[7]++;
    assert(!m.removeRef(unmap,false));
    drop[7]--;
    assert(m.removeRef(unmap,false) && !m.refs && !m.removeRef(unmap,false));

    put(request,UINT32_MAX);
    request[20] = 5;
    request[42] = 1;
    put(request+32,4096);
    assert(!m.coded(req));
    memset(request+24,255,8);
    assert(!m.coded(req));
    memset(request+24,0,8);
    put(request+24,0x10000);
    assert(m.coded(req));
    uint8_t command[2888] = {}, data[16] = {};
    memcpy(command+16,m.reply,176);
    put(command+0x160,16);
    const Bytes cmd{command,2888};
    CodedBuffer sample;
    assert(m.covers(cmd,16) && !m.covers(cmd,15));
    assert(sample.bindPrefix(req,m.descriptor(),{data,16}) && sample.sample(cmd).size == 16);
    command[16]++;
    assert(!m.covers(cmd,16) && !sample.sample(cmd).data);
    command[16]--;
    put(command+0x160,4097);
    assert(!m.covers(cmd,4097) && !sample.sample(cmd).data);

    Scratch scratch;
    put(request,0);
    put(request+8,4096);
    put(request+16,1);
    put(request+20,6);
    request[42] = 0;
    assert(scratch.decode(req) && scratch.size == 4096 && scratch.address == 0x10000);
    scratch.encode(drop);
    assert(word(drop+0x2c) == scratch.size && word(drop+0xac) == 1);
    assert(!scratch.release(unmap));
    drop[176] = 1;
    drop[4]++;
    assert(!scratch.release(unmap));
    drop[4]--;
    assert(scratch.release(unmap) && !scratch.release(unmap));
    request[44] = 0x20;
    assert(!scratch.decode(req));
    request[44] = 0;
    request[32] = 1;
    assert(!scratch.decode(req));
}
