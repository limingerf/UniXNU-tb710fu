// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once

#include <stdint.h>

// CDC operates at USB 2.0 full/high speed even on a SuperSpeed host.
// bMaxPower is in 2 mA units. Wait for the SET_CONFIGURATION status stage.
#define TB710FU_USB2_CONFIGURED_MA 500u

#ifdef __cplusplus
extern "C"
#endif
uint32_t tb710fu_cdc_usb_session(void);
