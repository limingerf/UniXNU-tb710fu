// SPDX-License-Identifier: BSD-2-Clause-Patent
// Synthetic replay, including two submissions that reuse the same slot.
#include "AvdTransfer.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace avd26;

int main() {
    const iris::Picture nv{24, {0, 4, 4}, {16, 4, 2}, false};
    const iris::Picture wide{48, {0, 8, 4}, {32, 8, 2}, true};
    uint8_t image[24], first[24] = {}, second[48] = {};
    for (unsigned i = 0; i < sizeof image; ++i) image[i] = i + 1;
    uint8_t map[48] = {1}, descriptor[176] = {}, unmap[184] = {};
    uint8_t command[2888] = {};
    Transfer transfer;
    descriptor[0x98] = 1;
    assert(!transfer.bind({map,48}, {descriptor,176}, 2, nv, first, sizeof first));
    assert(!transfer.bind({map,48}, {descriptor,176}, 1, nv, first, 23));
    assert(transfer.bind({map,48}, {descriptor,176}, 1, nv, first, sizeof first));
    memcpy(unmap, descriptor, sizeof descriptor);
    map[0] = 2;
    assert(!transfer.bind({map,48}, {descriptor,176}, 2, wide, second, sizeof second));
    descriptor[0x98] = 2;
    uint8_t shared[32] = {};
    Transfer other;
    assert(other.bind({map,48}, {descriptor,176}, 2, nv, shared, sizeof shared));
    map[0] = 3;
    descriptor[0x98] = 3;
    assert(!other.bind({map,48}, {descriptor,176}, 3, nv, shared+8, 24));
    command[0x128] = command[0x154] = 2;
    assert(other.submit({command,2888},4,4));
    assert(!other.complete({0,0,{}},nv,shared+8,24));
    assert(other.complete({0,0,{}},nv,image,sizeof image));
    map[0] = 2;
    descriptor[0x98] = 2;
    assert(transfer.bind({map,48}, {descriptor,176}, 2, wide, second, sizeof second));
    command[0x12c] = 1;
    command[0x128] = command[0x154] = 1;
    CodedBuffer coded;
    uint8_t request[48] = {255,255,255,255}, token[176] = {23}, release[184] = {23};
    uint8_t packet[] = {0,0,0,2,0x65,0x77}, annex[12] = {};
    request[32] = 6;
    command[0x160] = 6;
    assert(!coded.bind({request,48}, {token,176}, {packet,5}));
    assert(coded.bind({request,48}, {token,176}, {packet,6}));
    assert(!coded.sample({command,2888}).data);
    memcpy(command + 16, token, sizeof token);
    uint32_t written = 1;
    assert(!transfer.submitSample({command,2888},4,4,coded,4,false,annex,5,written));
    assert(!written);
    uint8_t create[464] = {4,0,0,0,16,0,0,0,6,0,0,4,4};
    uint8_t params[] = {0,0,0,2,0x67,0x77};
    Configuration cfg{};
    assert(!configuration({create,463},{params,6},cfg));
    assert(!configuration({create,464},{params,5},cfg));
    create[12] = 2;
    assert(!configuration({create,464},{params,6},cfg));
    for (uint8_t n : {1,2,3,4}) {
        create[11] = create[12] = n;
        assert(configuration({create,464},{params,6},cfg) == (n != 3));
    }
    assert(cfg.width == 4 && cfg.codedHeight == 16 && cfg.lengthBytes == 4);
    assert(!transfer.submitSample({command,2888},4,4,coded,4,false,packet,6,written));
    assert(!transfer.submitSample({command,2888},4,4,coded,4,false,first,12,written));
    params[3] = 3;
    assert(!transfer.submitSample({command,2888},4,4,coded,4,false,annex,12,written,cfg.parameters));
    assert(!written);
    params[3] = 2;
    assert(transfer.submitSample({command,2888},cfg.width,4,coded,cfg.lengthBytes,false,
                                 annex,12,written,cfg.parameters));
    assert(written == 12 && !memcmp(annex,"\0\0\0\1\x67\x77\0\0\0\1\x65\x77",12));
    assert(coded.release({release,184}));
    assert(!coded.sample({command,2888}).data);
    assert(!transfer.release({unmap,184}));
    command[0x128] = command[0x154] = 2;
    command[0x12c] = 17;
    assert(!transfer.submit({command,2888}, 4, 4));
    command[0x12c] = 2;
    assert(transfer.submit({command,2888}, 4, 4));
    auto finish = [&](uint64_t seq, uint64_t slot, uint64_t mode = 0) {
        uint64_t args[] = {mode, seq, 0, slot, 0, 0};
        Event e;
        return event(0, args, 6, e) && transfer.complete(e, nv, image, sizeof image);
    };
    assert(!finish(2, 2, 1));
    assert(!finish(2, 1));
    assert(finish(2, 2));
    for (unsigned i = 0; i < sizeof image; ++i) {
        assert(!first[i]);
        assert(second[i*2] == 0 && second[i*2+1] == image[i]);
    }
    assert(!finish(2, 2));
    assert(finish(1, 1));
    assert(!memcmp(first, image, sizeof image));
    assert(transfer.release({unmap,184}));
    command[0x12c] = 17;
    assert(transfer.submit({command,2888}, 4, 4));
    assert(!finish(1, 1));
    assert(finish(17, 1));
    command[0x12c] = 18;
    assert(transfer.submit({command,2888}, 4, 4));
    transfer.reset();
    assert(!finish(18, 2));
    assert(!transfer.submit({command,2888}, 4, 4));
}
