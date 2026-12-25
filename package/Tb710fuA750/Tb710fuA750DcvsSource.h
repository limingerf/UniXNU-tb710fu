/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* TB710FU GPU thermal zones and DCVS frequency/DDR tables from adt-input.dts.
 *   - tsens2@c22a000: sensors 1..8 (gpuss-0..7), tj_cfg trip 95000 mC, hyst 5000 mC.
 */
#pragma once
#include <stdint.h>

static constexpr uint64_t kTbGpuThermalBase = 0x0c22a000ull;
static constexpr int kTbGpuTripDeciC = 950;
static constexpr int kTbGpuHysteresisDeciC = 50;
static constexpr unsigned kTbGpuMHz[] = {
    0, 231, 310, 366, 422, 500, 578, 629, 680, 720, 770, 834, 903, 950, 1000,
};
static constexpr unsigned kTbGpuDdrKbps[] = {
    0, 2136718, 3000000, 6074218, 6671875, 8171875, 10687500, 12449218, 14398437, 16500000,
};
