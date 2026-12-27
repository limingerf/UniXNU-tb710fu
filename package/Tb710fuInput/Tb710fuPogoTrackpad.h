/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Pogo contacts to Apple embedded trackpad MTCompactV7 HID reports.
 *
 * Matched by AppleTopCaseDriverV2's "Mac MTP MT" personality (Transport=FIFO,
 * parser-type=1000, BuildAMDAtStart=true, BuildAMDWithMTInit=false).  Input
 * frames use MTCompactV7 (Report ID 0x31, 4-byte header + 9-byte contacts).
 * Pogo hardware reports up to four raw contacts with logical coordinates
 * X 0..3211 and Y 0..1879 on an 87.0 x 49.0 mm surface.  Coordinates map into
 * physical 0.01 mm units: mt_x = 2 * raw13_x in [-4350, +4350] and
 * mt_y = 2 * raw13_y + 5000 in [0, 4900] (near-edge y=1879 -> 0, hinge y=0 ->
 * 4900).
 *
 * Report 0x31 layout:
 *   [0]      0x31 (MTCompactV7 report ID)
 *   [1..3]   24-bit LE word ((ms & 0x1FFFFF) << 3) | button
 *   [4..]    finger records (9 bytes each)
 *
 * Finger record (9 bytes, little endian bit fields):
 *   bits  0..12   signed 13-bit X ((mt_x) / 2)
 *   bits 13..25   signed 13-bit Y ((mt_y - 5000) / 2)
 *   bits 26..28   finger type (2 = regular finger)
 *   bits 29..31   state: 3 = MakeTouch, 4 = Touching, 7 = OutOfRange
 *   byte 4..7     touch major (100), touch minor (100), size (30), pressure
 *   byte 8        identifier/slot (1..15) in the low nibble, angle bits = 4
 */
#ifndef TB710FU_POGO_TRACKPAD_H
#define TB710FU_POGO_TRACKPAD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TB710FU_POGO_TP_X_MAX             3211u
#define TB710FU_POGO_TP_Y_MAX             1879u
#define TB710FU_POGO_TP_RAW_IDS           16u
#define TB710FU_POGO_TP_FINGERS_MAX       4u

#define TB710FU_POGO_TP_PHYSICAL_X        870u   /* 87.0 mm in 0.1 mm units */
#define TB710FU_POGO_TP_PHYSICAL_Y        490u   /* 49.0 mm in 0.1 mm units */
/* Actual Pogo surface dimensions in 0.01 mm units for the D9 descriptor. */
#define TB710FU_MT2_SURFACE_WIDTH         8700u  /* 87.00 mm in 0.01 mm units */
#define TB710FU_MT2_SURFACE_HEIGHT        4900u  /* 49.00 mm in 0.01 mm units */

#define TB710FU_MT2_HEADER_BYTES          4u
#define TB710FU_MT2_FINGER_BYTES          9u
#define TB710FU_MT2_MAX_FINGERS           15u
#define TB710FU_MT2_FIRST_PAYLOAD_BITS    56u  /* the descriptor's 7-byte report 0x02 */
#define TB710FU_MT2_REPORT_MAX            (TB710FU_MT2_HEADER_BYTES + \
                                           TB710FU_MT2_FINGER_BYTES * TB710FU_MT2_MAX_FINGERS)
#define TB710FU_POGO_TP_MAX_REPORTS       4u

#define TB710FU_MT2_STATE_INACTIVE        0x00u
#define TB710FU_MT2_STATE_START           0x03u
#define TB710FU_MT2_STATE_ACTIVE          0x04u
#define TB710FU_MT2_STATE_STOP            0x07u

#define TB710FU_MT2_FINGER_UNDEFINED      0u
#define TB710FU_MT2_FINGER_INDEX          2u
#define TB710FU_MT2_FINGER_LAST           5u

struct tb710fu_pogo_tp_contact {
    uint8_t id;         /* raw contact id, low nibble */
    uint8_t tip;        /* 1 = finger down, 0 = release record */
    uint16_t x;         /* raw X, 0..3211 */
    uint16_t y;         /* raw Y, 0..1879 */
};

struct tb710fu_pogo_tp_report {
    uint8_t length;
    uint8_t bytes[TB710FU_MT2_REPORT_MAX];
};

struct tb710fu_pogo_tp_state {
    uint16_t active;               /* raw ids currently down */
    uint8_t slot_id[TB710FU_POGO_TP_RAW_IDS]; /* assigned MT slot 1..15, 0 = free */
    uint16_t last_x[TB710FU_POGO_TP_RAW_IDS];
    uint16_t last_y[TB710FU_POGO_TP_RAW_IDS];
    uint16_t retired_last;         /* slot bitmask (bits 1..15) lifted last frame */
    uint8_t last_button;
    uint8_t started;
    uint8_t ts_started;
    uint32_t last_ts21;            /* last emitted 21-bit ms timestamp */
    uint64_t epoch_ns;
};

extern const uint8_t tb710fu_pogo_tp_descriptor[];
extern const size_t tb710fu_pogo_tp_descriptor_bytes;

void tb710fu_pogo_tp_init(struct tb710fu_pogo_tp_state *state);
void tb710fu_pogo_tp_reset(struct tb710fu_pogo_tp_state *state, uint64_t now_ns);

/* Consume one raw Pogo touch frame.  `count` is the number of RAWPT entries
 * including Tip=0 release entries.  Returns 0..TB710FU_POGO_TP_MAX_REPORTS
 * complete HID input reports in timestamp order. */
unsigned tb710fu_pogo_tp_feed(struct tb710fu_pogo_tp_state *state,
                              uint64_t now_ns,
                              const struct tb710fu_pogo_tp_contact *contacts,
                              unsigned count, unsigned button,
                              struct tb710fu_pogo_tp_report *reports);

/* Lift every active contact and release the button (detach, disable, lease
 * handoff).  Equivalent to feeding an empty frame with button 0. */
unsigned tb710fu_pogo_tp_cancel(struct tb710fu_pogo_tp_state *state,
                                uint64_t now_ns,
                                struct tb710fu_pogo_tp_report *reports);

/* Build the reply to a host feature command received as report id 0x01. */
int tb710fu_pogo_tp_make_reply(const uint8_t *request, size_t request_len,
                               uint8_t *out, size_t out_capacity,
                               size_t *out_len);

/* Build the answer to a getReport(report_id) request.  Cached replies from a
 * preceding report id 0x01 command are returned for report_id 0x01.
 * Returns 1 when a response was produced, 0 for an unknown report id. */
int tb710fu_pogo_tp_get_report(uint8_t report_id,
                               const uint8_t *cached, size_t cached_len,
                               uint8_t *out, size_t out_capacity,
                               size_t *out_len);

/* Multiply a 16.16 fixed-point curve gain coefficient by a precomputed
 * 16.16 degree-root multiplier (linear factor^(1/degree) so output scales
 * uniformly).  Integer-only so it is safe in the XNU kernel.  Clamps to
 * INT32_MAX. */
uint32_t tb710fu_pogo_tp_scale_gain(uint32_t gain, uint32_t mult_16_16);

/* True when a raw snapshot is pure movement for the currently active contact
 * set (same set of Tip=1 raw IDs, no leaving contact and unchanged button).
 * Pure-movement frames may be skipped in favor of a later frame without losing
 * any touch-down, lift or button transition. */
int tb710fu_pogo_tp_is_pure_move(const struct tb710fu_pogo_tp_state *state,
                                 const struct tb710fu_pogo_tp_contact *contacts,
                                 unsigned count, unsigned button);

#ifdef __cplusplus
}
#endif

#endif /* TB710FU_POGO_TRACKPAD_H */
