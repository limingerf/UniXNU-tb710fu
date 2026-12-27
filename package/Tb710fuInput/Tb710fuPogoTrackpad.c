/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "Tb710fuPogoTrackpad.h"

#include <string.h>

/* Generic Desktop mouse report (id 0x02), then the Touch Pad collection and
 * the two vendor input collections (0x3f and 0x44) that make the device a
 * Magic Trackpad 2 compatible HID interface.  Descriptor items are written
 * out explicitly so the declared sizes can be checked on the host. */
const uint8_t tb710fu_pogo_tp_descriptor[] = {
    /* Generic Desktop / Mouse, physical pointer with three buttons. */
    0x05u, 0x01u,             /* Usage Page (Generic Desktop) */
    0x09u, 0x02u,             /* Usage (Mouse) */
    0xA1u, 0x01u,             /* Collection (Application) */
    0x09u, 0x01u,             /*   Usage (Pointer) */
    0xA1u, 0x00u,             /*   Collection (Physical) */
    0x05u, 0x09u,             /*     Usage Page (Button) */
    0x19u, 0x01u,             /*     Usage Minimum (1) */
    0x29u, 0x03u,             /*     Usage Maximum (3) */
    0x15u, 0x00u,             /*     Logical Minimum (0) */
    0x25u, 0x01u,             /*     Logical Maximum (1) */
    0x85u, 0x02u,             /*     Report ID (2) */
    0x95u, 0x03u,             /*     Report Count (3) */
    0x75u, 0x01u,             /*     Report Size (1) */
    0x81u, 0x02u,             /*     Input (Data,Var,Abs) */
    0x95u, 0x01u,             /*     Report Count (1) */
    0x75u, 0x05u,             /*     Report Size (5) */
    0x81u, 0x01u,             /*     Input (Const) */
    0x05u, 0x01u,             /*     Usage Page (Generic Desktop) */
    0x09u, 0x30u,             /*     Usage (X) */
    0x09u, 0x31u,             /*     Usage (Y) */
    0x15u, 0x81u,             /*     Logical Minimum (-127) */
    0x25u, 0x7Fu,             /*     Logical Maximum (127) */
    0x75u, 0x08u,             /*     Report Size (8) */
    0x95u, 0x02u,             /*     Report Count (2) */
    0x81u, 0x06u,             /*     Input (Data,Var,Rel) */
    0x95u, 0x04u,             /*     Report Count (4) */
    0x75u, 0x08u,             /*     Report Size (8) */
    0x81u, 0x01u,             /*     Input (Const) */
    0xC0u,                    /*   End Collection (Physical) */
    0xC0u,                    /* End Collection (Mouse) */
    /* Digitizers / Touch Pad, vendor input report 0x3f (16 bytes). */
    0x05u, 0x0Du,             /* Usage Page (Digitizers) */
    0x09u, 0x05u,             /* Usage (Touch Pad) */
    0xA1u, 0x01u,             /* Collection (Application) */
    0x06u, 0x00u, 0xFFu,      /*   Usage Page (Vendor Defined 0xFF00) */
    0x09u, 0x0Cu,             /*   Usage (0x0C) */
    0x15u, 0x00u,             /*   Logical Minimum (0) */
    0x26u, 0xFFu, 0x00u,      /*   Logical Maximum (255) */
    0x75u, 0x08u,             /*   Report Size (8) */
    0x95u, 0x10u,             /*   Report Count (16) */
    0x85u, 0x3Fu,             /*   Report ID (0x3F) */
    0x81u, 0x22u,             /*   Input (Data,Var,Abs,NoPreferred) */
    0xC0u,                    /* End Collection (Touch Pad) */
    /* Vendor collection with the large report 0x44 input array. */
    0x06u, 0x00u, 0xFFu,      /* Usage Page (Vendor Defined 0xFF00) */
    0x09u, 0x0Cu,             /* Usage (0x0C) */
    0xA1u, 0x01u,             /* Collection (Application) */
    0x06u, 0x00u, 0xFFu,      /*   Usage Page (Vendor Defined 0xFF00) */
    0x09u, 0x0Cu,             /*   Usage (0x0C) */
    0x15u, 0x00u,             /*   Logical Minimum (0) */
    0x26u, 0xFFu, 0x00u,      /*   Logical Maximum (255) */
    0x85u, 0x44u,             /*   Report ID (0x44) */
    0x75u, 0x08u,             /*   Report Size (8) */
    0x96u, 0x6Bu, 0x05u,      /*   Report Count (0x056B) */
    0x81u, 0x00u,             /*   Input (Data,Array,Abs) */
    /* MTCompactV7 input report 0x31 plus the 6 TLV feature items. */
    0x09u, 0x01u,             /*   Usage (1) */
    0x95u, 0x8Bu,             /*   Report Count (139 = 4 + 9*15) */
    0x85u, 0x31u,             /*   Report ID (0x31) */
    0x81u, 0x02u,             /*   Input (Data,Var,Abs) */
    0x85u, 0xD1u, 0x95u, 0x01u, 0xB1u, 0x02u, /* Feature 0xD1 (1B) */
    0x85u, 0xD3u, 0x95u, 0x0Eu, 0xB1u, 0x02u, /* Feature 0xD3 (14B) */
    0x85u, 0xD9u, 0x95u, 0x10u, 0xB1u, 0x02u, /* Feature 0xD9 (16B) */
    0x85u, 0xD0u, 0x95u, 0x0Fu, 0xB1u, 0x02u, /* Feature 0xD0 (15B) */
    0x85u, 0xA1u, 0x95u, 0x06u, 0xB1u, 0x02u, /* Feature 0xA1 (6B) */
    0x85u, 0x7Fu, 0x95u, 0x02u, 0xB1u, 0x02u, /* Feature 0x7F (2B) */
    0xC0u                     /* End Collection */
};

const size_t tb710fu_pogo_tp_descriptor_bytes = sizeof(tb710fu_pogo_tp_descriptor);

/* rDEVICE_BASIC_INFO: 14 payload bytes (18 rows x 26 columns, Max Packet 1024). */
static const uint8_t kTrackpadD3[] = {
    0xD3u, 0x01u, 18u, 26u, 0x07u, 0x95u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x04u, 0x00u, 0x00u, 0x00u, 0x00u
};
static const uint8_t kTrackpadD0[] = {
    0xD0u, 0x02u, 0x01u, 0x00u, 0x10u, 0x01u, 0x00u, 0x1Au,
    0x00u, 0x02u, 0x10u, 0x02u, 0x01u, 0x0Cu, 0x02u, 0x00u
};
static const uint8_t kTrackpadA1[] = {
    0xA1u, 0x00u, 0x00u, 0x04u, 0x00u, 0x00u, 0x02u
};
/* Critical errors: report ID plus two zero payload bytes. */
static const uint8_t kTrackpad7F[] = { 0x7Fu, 0x00u, 0x00u };
/* Report id plus one payload byte; the ack declares a payload length of 1. */
static const uint8_t kTrackpad73[] = { 0x73u, 0x01u };

void tb710fu_pogo_tp_init(struct tb710fu_pogo_tp_state *state)
{
    if (!state) return;
    memset(state, 0, sizeof(*state));
}

void tb710fu_pogo_tp_reset(struct tb710fu_pogo_tp_state *state, uint64_t now_ns)
{
    if (!state) return;
    memset(state, 0, sizeof(*state));
    state->epoch_ns = now_ns;
    state->started = 1u;
}

static unsigned raw_id(const struct tb710fu_pogo_tp_contact *contact)
{
    return (unsigned)contact->id & 0x0Fu;
}

static uint16_t scale_coordinate(uint16_t value, uint16_t input_max, uint16_t output_max)
{
    const uint64_t scaled = ((uint64_t)value * output_max + (uint64_t)input_max / 2u) /
                            (uint64_t)input_max;
    return (uint16_t)(scaled > output_max ? output_max : scaled);
}

static uint32_t next_ts21(struct tb710fu_pogo_tp_state *state, uint64_t at_ns)
{
    uint32_t target_ms;

    if (at_ns < state->epoch_ns) at_ns = state->epoch_ns;
    target_ms = (uint32_t)((at_ns - state->epoch_ns) / 1000000ull) & 0x1FFFFFu;
    if (!state->ts_started) {
        state->ts_started = 1u;
        state->last_ts21 = target_ms;
    } else if ((int32_t)(target_ms - state->last_ts21) <= 0) {
        /* MultitouchSupport needs dt > 0: bursts within the same millisecond
         * get consecutive +1 ms stamps instead of duplicate timestamps. */
        state->last_ts21 = (state->last_ts21 + 1u) & 0x1FFFFFu;
    } else {
        state->last_ts21 = target_ms;
    }
    return state->last_ts21;
}

static void header_v7(uint8_t *header, uint32_t ts21, unsigned button)
{
    const uint32_t word = ((ts21 & 0x1FFFFFu) << 3) | (button ? 1u : 0u);
    header[0] = 0x31u;
    header[1] = (uint8_t)(word & 0xFFu);
    header[2] = (uint8_t)((word >> 8) & 0xFFu);
    header[3] = (uint8_t)((word >> 16) & 0xFFu);
}

struct encoded_finger {
    uint8_t bytes[TB710FU_MT2_FINGER_BYTES];
};

static void encode_finger(struct encoded_finger *finger, unsigned slot_id,
                          uint16_t raw_x, uint16_t raw_y,
                          unsigned state, unsigned pressure, int lifted)
{
    /* MTCompactV7 unpack: mt_x = 2 * raw13_x, mt_y = 2 * raw13_y + 5000.
     * Map raw X [0, 3211] -> mt_x [-4350, +4350] and raw Y [0 (hinge),
     * 1879 (near edge)] -> mt_y [4900, 0]. */
    const uint16_t x_half = scale_coordinate(raw_x, TB710FU_POGO_TP_X_MAX,
                                             (uint16_t)(TB710FU_MT2_SURFACE_WIDTH / 2u));
    const uint16_t y_full = scale_coordinate(raw_y, TB710FU_POGO_TP_Y_MAX,
                                             (uint16_t)TB710FU_MT2_SURFACE_HEIGHT);
    const int32_t rx13 = (int32_t)x_half - (int32_t)(TB710FU_MT2_SURFACE_WIDTH / 4u);
    const int32_t mt_y_target = (int32_t)TB710FU_MT2_SURFACE_HEIGHT - (int32_t)y_full;
    const int32_t ry13 = (mt_y_target - 5000) / 2;
    const uint32_t word = ((uint32_t)rx13 & 0x1FFFu) |
                          (((uint32_t)ry13 & 0x1FFFu) << 13) |
                          ((TB710FU_MT2_FINGER_INDEX & 0x07u) << 26) |
                          ((state & 0x07u) << 29);

    memset(finger, 0, sizeof(*finger));
    finger->bytes[0] = (uint8_t)(word & 0xFFu);
    finger->bytes[1] = (uint8_t)((word >> 8) & 0xFFu);
    finger->bytes[2] = (uint8_t)((word >> 16) & 0xFFu);
    finger->bytes[3] = (uint8_t)((word >> 24) & 0xFFu);
    if (!lifted) {
        finger->bytes[4] = 100u; /* touch major (~8 mm) */
        finger->bytes[5] = 100u; /* touch minor (~7 mm) */
        finger->bytes[6] = 30u;  /* size */
        finger->bytes[7] = (uint8_t)pressure;
    }
    /* Angle bits 5..7 = 4 (neutral angle), bit 4 clear, slot id 1..15. */
    finger->bytes[8] = (uint8_t)((slot_id & 0x0Fu) | (0x04u << 5));
}

static void build_report(struct tb710fu_pogo_tp_report *report,
                         struct tb710fu_pogo_tp_state *state,
                         uint64_t at_ns, unsigned button,
                         const struct encoded_finger *fingers, unsigned count)
{
    unsigned i;

    memset(report, 0, sizeof(*report));
    header_v7(report->bytes, next_ts21(state, at_ns), button);
    for (i = 0u; i < count; ++i) {
        memcpy(report->bytes + TB710FU_MT2_HEADER_BYTES +
                   i * TB710FU_MT2_FINGER_BYTES,
               fingers[i].bytes, TB710FU_MT2_FINGER_BYTES);
    }
    report->length = (uint8_t)(TB710FU_MT2_HEADER_BYTES +
                               count * TB710FU_MT2_FINGER_BYTES);
}

unsigned tb710fu_pogo_tp_feed(struct tb710fu_pogo_tp_state *state,
                              uint64_t now_ns,
                              const struct tb710fu_pogo_tp_contact *contacts,
                              unsigned count, unsigned button,
                              struct tb710fu_pogo_tp_report *reports)
{
    uint16_t prior;
    uint16_t next_active = 0u;
    uint16_t leaving;
    uint16_t seen = 0u;
    uint16_t assigned = 0u;
    uint8_t old_slot[TB710FU_POGO_TP_RAW_IDS];
    uint16_t used_slots = 0u;
    uint16_t retired_mask = 0u;
    struct encoded_finger fingers[TB710FU_MT2_MAX_FINGERS];
    unsigned finger_count = 0u;
    unsigned any_active = 0u;
    unsigned primary_assigned = 0u;
    unsigned pressed = button ? 1u : 0u;
    unsigned emitted = 0u;
    unsigned i, pass;

    if (!state || !reports) return 0u;
    if (!contacts) count = 0u;
    if (count > TB710FU_POGO_TP_FINGERS_MAX) count = TB710FU_POGO_TP_FINGERS_MAX;
    if (!state->started) {
        state->epoch_ns = now_ns;
        state->started = 1u;
    }

    prior = state->active;
    for (i = 0u; i < count; ++i) {
        if (contacts[i].tip) next_active |= (uint16_t)(1u << raw_id(&contacts[i]));
    }
    leaving = (uint16_t)(prior & ~next_active);

    /* Keep old slot ids for Stop records, then release slots of contacts that
     * are leaving. */
    memset(old_slot, 0, sizeof(old_slot));
    for (i = 0u; i < TB710FU_POGO_TP_RAW_IDS; ++i) {
        const uint16_t bit = (uint16_t)(1u << i);
        old_slot[i] = state->slot_id[i];
        if (!(prior & bit) || (leaving & bit)) state->slot_id[i] = 0u;
        if (state->slot_id[i] != 0u)
            used_slots |= (uint16_t)(1u << state->slot_id[i]);
        if ((leaving & bit) && old_slot[i] != 0u)
            used_slots |= (uint16_t)(1u << old_slot[i]);
    }

    /* Assign a free MT slot (1..15) per new contact.  Avoid slots lifted on
     * the previous frame on the first pass so MultitouchSupport's
     * mt_CleanupOldPaths sees a frame boundary without them. */
    for (i = 0u; i < count; ++i) {
        const unsigned id = raw_id(&contacts[i]);
        const uint16_t bit = (uint16_t)(1u << id);
        unsigned slot = 0u;
        if (!contacts[i].tip || !(next_active & bit)) continue;
        if (assigned & bit) continue;
        if ((prior & bit) && state->slot_id[id] != 0u) continue;
        assigned |= bit;
        for (pass = 0u; pass < 2u && slot == 0u; ++pass) {
            unsigned s;
            for (s = 1u; s <= TB710FU_MT2_MAX_FINGERS; ++s) {
                const uint16_t sb = (uint16_t)(1u << s);
                if (used_slots & sb) continue;
                if (pass == 0u && (state->retired_last & sb)) continue;
                slot = s;
                break;
            }
        }
        if (slot == 0u) slot = 1u;
        state->slot_id[id] = (uint8_t)slot;
        used_slots |= (uint16_t)(1u << slot);
    }

    /* Active contacts first (in hardware order), then Stop records for
     * contacts that left this frame. */
    for (i = 0u; i < count && finger_count < TB710FU_MT2_MAX_FINGERS; ++i) {
        const unsigned id = raw_id(&contacts[i]);
        const uint16_t bit = (uint16_t)(1u << id);
        if (seen & bit) continue;
        if (next_active & bit) {
            const unsigned pressure = pressed
                ? (primary_assigned ? 10u : 100u) : 10u;
            encode_finger(&fingers[finger_count], state->slot_id[id],
                          contacts[i].x, contacts[i].y,
                          ((prior & bit) && old_slot[id] != 0u)
                              ? TB710FU_MT2_STATE_ACTIVE : TB710FU_MT2_STATE_START,
                          pressure, 0);
            primary_assigned = 1u;
            state->last_x[id] = contacts[i].x;
            state->last_y[id] = contacts[i].y;
            any_active = 1u;
            seen |= bit;
            ++finger_count;
        } else if ((leaving & bit) && old_slot[id] != 0u) {
            encode_finger(&fingers[finger_count], old_slot[id],
                          state->last_x[id], state->last_y[id],
                          TB710FU_MT2_STATE_STOP, 0u, 1);
            retired_mask |= (uint16_t)(1u << old_slot[id]);
            seen |= bit;
            ++finger_count;
        }
    }
    for (i = 0u; i < TB710FU_POGO_TP_RAW_IDS && finger_count < TB710FU_MT2_MAX_FINGERS; ++i) {
        const uint16_t bit = (uint16_t)(1u << i);
        if ((leaving & bit) && !(seen & bit) && old_slot[i] != 0u) {
            encode_finger(&fingers[finger_count], old_slot[i], state->last_x[i], state->last_y[i],
                          TB710FU_MT2_STATE_STOP, 0u, 1);
            retired_mask |= (uint16_t)(1u << old_slot[i]);
            seen |= bit;
            ++finger_count;
        }
    }
    state->active = next_active;
    state->retired_last = retired_mask;

    if (finger_count > 0u) {
        build_report(&reports[emitted], state, now_ns, pressed, fingers, finger_count);
        ++emitted;
        if (any_active == 0u && pressed == 0u) {
            /* One OutOfRange (state 7) frame followed at +1 ms by an empty
             * 4-byte frame so mt_CleanupOldPaths retires every slot. */
            build_report(&reports[emitted], state, now_ns + 1000000ull,
                         0u, fingers, 0u);
            ++emitted;
        }
    } else if (pressed != state->last_button) {
        build_report(&reports[emitted], state, now_ns, pressed, fingers, 0u);
        ++emitted;
    }
    state->last_button = (uint8_t)pressed;
    return emitted;
}

int tb710fu_pogo_tp_is_pure_move(const struct tb710fu_pogo_tp_state *state,
                                 const struct tb710fu_pogo_tp_contact *contacts,
                                 unsigned count, unsigned button)
{
    uint16_t tips = 0u;
    unsigned i;
    if (!state || (!contacts && count != 0u)) return 0;
    for (i = 0u; i < count; ++i) {
        if (contacts[i].tip) {
            tips |= (uint16_t)(1u << (contacts[i].id & 0x0Fu));
        }
    }
    return tips == state->active &&
           ((button != 0u) == (state->last_button != 0u));
}

unsigned tb710fu_pogo_tp_cancel(struct tb710fu_pogo_tp_state *state,
                                uint64_t now_ns,
                                struct tb710fu_pogo_tp_report *reports)
{
    if (!state || !reports) return 0u;
    return tb710fu_pogo_tp_feed(state, now_ns, NULL, 0u, 0u, reports);
}

static int put_bytes(uint8_t *out, size_t out_capacity, size_t *position,
                     const uint8_t *bytes, size_t count)
{
    if (!out || !position || *position > out_capacity ||
        count > out_capacity - *position) return 0;
    if (count > 0u) memcpy(out + *position, bytes, count);
    *position += count;
    return 1;
}

static int put_byte(uint8_t *out, size_t out_capacity, size_t *position, uint8_t value)
{
    return put_bytes(out, out_capacity, position, &value, 1u);
}

static void put_u16le(uint8_t *dst, uint16_t value)
{
    dst[0] = (uint8_t)(value & 0xFFu);
    dst[1] = (uint8_t)((value >> 8) & 0xFFu);
}

static void put_u32le(uint8_t *dst, uint32_t value)
{
    dst[0] = (uint8_t)(value & 0xFFu);
    dst[1] = (uint8_t)((value >> 8) & 0xFFu);
    dst[2] = (uint8_t)((value >> 16) & 0xFFu);
    dst[3] = (uint8_t)((value >> 24) & 0xFFu);
}

static int append_surface_description(uint8_t *out, size_t out_capacity,
                                      size_t *position)
{
    uint8_t block[17];
    const uint16_t width = (uint16_t)TB710FU_MT2_SURFACE_WIDTH;
    const uint16_t height = (uint16_t)TB710FU_MT2_SURFACE_HEIGHT;
    const int16_t min_x = -(int16_t)(width / 2u);
    const int16_t max_x = (int16_t)(width / 2u);

    /* Sensor Surface Descriptor must be strictly 16 payload bytes:
     * width u32, height u32, minX i16, minY i16, maxX i16, maxY i16. */
    block[0] = 0xD9u;
    put_u32le(block + 1u, width);
    put_u32le(block + 5u, height);
    put_u16le(block + 9u, (uint16_t)min_x);
    put_u16le(block + 11u, 0u);
    put_u16le(block + 13u, (uint16_t)max_x);
    put_u16le(block + 15u, height);
    return put_bytes(out, out_capacity, position, block, sizeof(block));
}

int tb710fu_pogo_tp_get_report(uint8_t report_id,
                               const uint8_t *cached, size_t cached_len,
                               uint8_t *out, size_t out_capacity,
                               size_t *out_len)
{
    size_t position = 0u;
    int ok = 0;

    if (!out || !out_len) return 0;
    *out_len = 0u;
    switch (report_id) {
    case 0x00u:
        ok = put_byte(out, out_capacity, &position, 0x00u) &&
             put_byte(out, out_capacity, &position, 0x01u);
        break;
    case 0x01u:
        if (!cached || cached_len == 0u) return 0;
        ok = put_bytes(out, out_capacity, &position, cached, cached_len);
        break;
    case 0x02u:
        ok = put_byte(out, out_capacity, &position, 0x02u) &&
             put_byte(out, out_capacity, &position, 0x01u);
        break;
    case 0xD1u:
        /* Family ID 110 (0x6E): Apple Silicon built-in FIFO trackpad family. */
        ok = put_byte(out, out_capacity, &position, 0xD1u) &&
             put_byte(out, out_capacity, &position, 0x6Eu);
        break;
    case 0xD3u:
        ok = put_bytes(out, out_capacity, &position, kTrackpadD3, sizeof(kTrackpadD3));
        break;
    case 0xD0u:
        ok = put_bytes(out, out_capacity, &position, kTrackpadD0, sizeof(kTrackpadD0));
        break;
    case 0xA1u:
        ok = put_bytes(out, out_capacity, &position, kTrackpadA1, sizeof(kTrackpadA1));
        break;
    case 0xD9u:
        ok = append_surface_description(out, out_capacity, &position);
        break;
    case 0x7Fu:
        ok = put_bytes(out, out_capacity, &position, kTrackpad7F, sizeof(kTrackpad7F));
        break;
    case 0xC8u:
        ok = put_byte(out, out_capacity, &position, 0xC8u) &&
             put_byte(out, out_capacity, &position, 0x08u);
        break;
    case 0x73u:
        /* macOS 27 queries this capability before it starts delivering
         * trackpad contacts.  Like 0x7F the reply is the report id followed
         * by the one payload byte advertised in the command acknowledgement. */
        ok = put_bytes(out, out_capacity, &position, kTrackpad73, sizeof(kTrackpad73));
        break;
    case 0xDBu:
        /* Decline the aggregate TLV report so _cacheDeviceProperties reads
         * D1/D3/D9/D0/A1/7F individually via simpleGetReport. */
        return 0;
    default:
        return 0;
    }
    if (!ok) return 0;
    *out_len = position;
    return 1;
}

int tb710fu_pogo_tp_make_reply(const uint8_t *request, size_t request_len,
                               uint8_t *out, size_t out_capacity,
                               size_t *out_len)
{
    uint8_t command;
    uint8_t header[5];

    if (!out || !out_len) return 0;
    *out_len = 0u;
    if (!request || request_len < 2u) return 0;
    command = request[1];
    if (command == 0xD9u) {
        size_t position = 0u;
        if (!append_surface_description(out, out_capacity, &position)) return 0;
        *out_len = position;
        return 1;
    }
    header[0] = 0x01u;
    header[1] = command;
    header[2] = 0x00u;
    switch (command) {
    case 0xDBu: return 0;
    case 0xD1u: header[3] = 0x01u; header[4] = 0x00u; break;
    case 0xD3u: header[3] = 0x0Eu; header[4] = 0x00u; break;
    case 0xD0u: header[3] = 0x0Fu; header[4] = 0x00u; break;
    case 0xA1u: header[3] = 0x06u; header[4] = 0x00u; break;
    case 0x7Fu: header[3] = 0x02u; header[4] = 0x00u; break;
    case 0xC8u: header[3] = 0x01u; header[4] = 0x00u; break;
    case 0x73u: header[3] = 0x01u; header[4] = 0x00u; break;
    default: return 0;
    }
    if (out_capacity < sizeof(header)) return 0;
    memcpy(out, header, sizeof(header));
    *out_len = sizeof(header);
    return 1;
}

uint32_t tb710fu_pogo_tp_scale_gain(uint32_t gain, uint32_t mult_16_16)
{
    uint64_t scaled = ((uint64_t)gain * (uint64_t)mult_16_16 + 32768ull) >> 16;
    if (scaled > 0x7fffffffull) return 0x7fffffffu;
    return (uint32_t)scaled;
}
