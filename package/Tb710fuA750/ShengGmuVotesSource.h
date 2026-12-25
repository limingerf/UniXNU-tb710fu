/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* TB710FU SM8650Q-AB GPU/GMU OPPs, DDR bandwidth table and A750 BCM policy.
 *
 * Provenance:
 *   - GPU OPPs (12 levels, 231..903 MHz): TB710FU adt-input.dts qcom,gpu-pwrlevels-0
 *   - GMU OPPs (260/625 MHz): TB710FU adt-input.dts qcom,gmu-freq-table
 *   - DDR BW table: TB710FU adt-input.dts qcom,bus-table-ddr
 *   - BCM policy: Linux drivers/gpu/drm/msm/adreno/a7xx_catalog.c (0x43051401)
 */
#pragma once
#include <stdint.h>

#define SHENG_GMU_VOTES_CHIP_ID 0x43051401u

typedef struct {
    uint64_t hz;
    uint32_t level, kbps, acd_present, acd;
} ShengGmuOpp;

#define SHENG_GPU_OPPS_BASE 13u
#define SHENG_GPU_OPPS 15u
static const ShengGmuOpp sheng_gpu_opps[SHENG_GPU_OPPS] = {
    {         0ull, 0x000u,        0u, 0, 0x00000000u},
    { 231000000ull, 0x034u,  2136718u, 1, 0xc82f5ffdu},
    { 310000000ull, 0x038u,  2136718u, 1, 0xc82c5ffdu},
    { 366000000ull, 0x03cu,  6074218u, 1, 0xc02e5ffdu},
    { 422000000ull, 0x040u,  8171875u, 1, 0xc02d5ffdu},
    { 500000000ull, 0x050u,  8171875u, 1, 0xc02a5ffdu},
    { 578000000ull, 0x080u,  8171875u, 1, 0x882c5ffdu},
    { 629000000ull, 0x090u, 10687500u, 1, 0x882a5ffdu},
    { 680000000ull, 0x0c0u, 12449218u, 1, 0x882a5ffdu},
    { 720000000ull, 0x0e0u, 12449218u, 1, 0x882a5ffdu},
    { 770000000ull, 0x100u, 12449218u, 1, 0x882a5ffdu},
    { 834000000ull, 0x140u, 14398437u, 1, 0x882a5ffdu},
    { 903000000ull, 0x180u, 16500000u, 1, 0x882a5ffdu},
    { 950000000ull, 0x1a0u, 14398437u, 0, 0x00000000u},
    {1000000000ull, 0x1a0u, 16500000u, 1, 0x882a5ffdu},
};

#define SHENG_GMU_OPPS 3u
static const ShengGmuOpp sheng_gmu_opps[SHENG_GMU_OPPS] = {
    {        0ull, 0x00u, 0u, 0, 0},
    {260000000ull, 0x40u, 0u, 0, 0},
    {625000000ull, 0x80u, 0u, 0, 0},
};

#define SHENG_GPU_BANDWIDTHS 10u
static const uint32_t sheng_gpu_bandwidths[SHENG_GPU_BANDWIDTHS] = {
    0u, 2136718u, 3000000u, 6074218u, 6671875u,
    8171875u, 10687500u, 12449218u, 14398437u, 16500000u,
};

static const AdrenoHfiBcm sheng_bcm_policy[3] = {
    {.buswidth = 16u, .fixed = 0u, .perfmode = 0u, .perfmode_kbps = 0u},
    {.buswidth =  4u, .fixed = 0u, .perfmode = 0u, .perfmode_kbps = 0u},
    {.buswidth =  0u, .fixed = 1u, .perfmode = 4u, .perfmode_kbps = 10687500u},
};
