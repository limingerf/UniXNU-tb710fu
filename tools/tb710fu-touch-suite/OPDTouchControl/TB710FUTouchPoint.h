// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once
#include "Opd2515TouchGesture.h"
#include "Tb710fuHid.h"

inline void tbLogicalTouchPoint(int32_t x, int32_t y, bool normalized, uint8_t turn,
                                double &outX, double &outY) {
    using namespace opd2515_touch;
    if (normalized) {
        // Undo norm_touch_coord before applying the same quarter turn as the keyboard.
        constexpr int32_t n = TB710FU_HID_TOUCH_NORM_MAX;
        static_assert(kPanelMaxX == TB710FU_HID_TOUCH_LOGICAL_X && kPanelMaxY == TB710FU_HID_TOUCH_LOGICAL_Y);
        x = (x * kPanelMaxX + n / 2) / n;
        y = (y * kPanelMaxY + n / 2) / n;
    }
    int32_t lx, ly, maxX, maxY;
    physToLogicalPx(x, y, turn, lx, ly);
    logicalBoundsForRotation(turn, maxX, maxY);
    outX = double(lx) / maxX;
    outY = double(ly) / maxY;
}
