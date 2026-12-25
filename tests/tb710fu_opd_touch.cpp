// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <cassert>
#include <cmath>
#include <cstdio>
#include "TB710FUTouchPoint.h"

int main() {
    using namespace opd2515_touch;
    for (uint8_t turn = 0; turn < 4; ++turn) {
        int32_t w, h;
        logicalBoundsForRotation(turn, w, h);
        for (int x = 0; x <= kPanelMaxX; ++x) {
            for (int y = 0; y <= kPanelMaxY; ++y) {
                double lx, ly;
                tbLogicalTouchPoint(x * 32767 / kPanelMaxX, y * 32767 / kPanelMaxY, true, turn, lx, ly);
                int32_t px, py;
                logicalToPhysPx(std::lround(lx * w), std::lround(ly * h), turn, px, py);
                assert(px == x && py == y);
            }
        }
    }
    puts("PASS: all 3200 x 2000 points at four display rotations");
}
