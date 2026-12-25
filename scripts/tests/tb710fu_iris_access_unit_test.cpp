// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "IrisAccessUnit.h"
#include <cassert>
#include <cstring>

int main() {
    const uint8_t avc[] = {2, 0x67, 1, 2, 0x65, 2};
    const uint8_t annex[] = {0,0,0,1,0x67,1, 0,0,0,1,0x65,2};
    iris::AccessUnit plan(false);
    assert(plan.appendSample(avc, sizeof avc, 1));
    assert(plan.isSync() && !plan.temporalId() && plan.size() == sizeof annex);
    uint8_t out[sizeof annex] = {};
    iris::AccessUnit sample(false, out, sizeof out);
    assert(sample.appendSample(avc, sizeof avc, 1));
    assert(!memcmp(annex, out, sizeof out));
    iris::AccessUnit split(false, out, sizeof out);
    assert(split.append(avc + 1, 2) && split.append(avc + 4, 2));
    assert(!memcmp(annex, out, sizeof out) && split.isSync());
    assert(!split.append(avc + 1, 2));

    const uint8_t hevc[] = {0,2,64,1, 0,2,38,3, 0,2,2,1};
    iris::AccessUnit h(true);
    assert(h.appendSample(hevc, sizeof hevc, 2));
    assert(h.size() == 18 && h.temporalId() == 2 && h.isSync());
    for (unsigned width = 1; width <= 4; ++width) {
        const uint8_t delta[] = {0,0,0,2,2,1};
        iris::AccessUnit d(true);
        assert(d.appendSample(delta + 4 - width, width + 2, width));
        assert(!d.isSync() && !d.temporalId() && d.size() == 6);
    }
    iris::AccessUnit shortBuffer(false, out, sizeof out - 1);
    assert(!shortBuffer.appendSample(avc, sizeof avc, 1));
    iris::AccessUnit invalid(true);
    assert(!invalid.appendSample(avc, sizeof avc - 1, 1));
    assert(!invalid.appendSample(hevc, sizeof hevc - 3, 2));
    assert(!invalid.appendSample(hevc, sizeof hevc, 0));
    assert(!invalid.appendSample(hevc, sizeof hevc, 5));
    assert(!invalid.append(nullptr, 2));
    assert(!invalid.append(hevc, 1));
    assert(!invalid.append(hevc, 0));
}
