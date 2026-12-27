/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* See Tb710fuHid.h for the layouts this implements. */

#include "Tb710fuHid.h"

#include <string.h>

#define HID_USAGE_PAGE          0x05u
#define HID_USAGE               0x09u
#define HID_COLLECTION          0xA1u
#define HID_END_COLLECTION      0xC0u
#define HID_LOGICAL_MIN         0x15u
#define HID_LOGICAL_MAX         0x25u /* or 0x26 with two bytes */
#define HID_REPORT_SIZE         0x75u
#define HID_REPORT_COUNT        0x95u
#define HID_INPUT               0x81u

#define HID_PAGE_DIGITIZER      0x0Du
#define HID_PAGE_DESKTOP        0x01u
#define HID_PAGE_CONSUMER       0x0Cu

#define DIGITIZER_TOUCH_SCREEN  0x04u
#define DIGITIZER_FINGER        0x22u
#define DIGITIZER_TIP_SWITCH    0x42u
#define DIGITIZER_TOUCH_VALID   0x47u
#define DIGITIZER_CONTACT_ID    0x51u
#define DIGITIZER_CONTACT_COUNT 0x54u
#define DESKTOP_X               0x30u
#define DESKTOP_Y               0x31u
#define DESKTOP_KEYBOARD        0x06u
#define CONSUMER_CONTROL        0x01u
#define CONSUMER_POWER          0x30u
#define CONSUMER_VOLUME_UP      0xE9u
#define CONSUMER_VOLUME_DOWN    0xEAu
#define CONSUMER_MUTE           0xE2u
#define CONSUMER_BRIGHTNESS_UP  0x6Fu
#define CONSUMER_BRIGHTNESS_DOWN 0x70u

#define INPUT_DATA_VAR_ABS      0x02u
#define INPUT_CONST_VAR_ABS     0x03u

/* Native macOS 27.3 ten-finger Touch Screen collection (matches UniXNU
 * NativeHidInput.cpp): Tip Switch (0x42), Touch Valid / Confidence (0x47),
 * Contact Identifier (0x51), normalized X/Y (0..32767), trailing Contact Count
 * (0x54). Without Touch Valid=1, IOHIDEventDriver treats contacts as palm. */
#define FINGER_COLLECTION                                                        \
    HID_USAGE, DIGITIZER_FINGER,                                                 \
    HID_COLLECTION, 0x02,                     /* Logical */                      \
      HID_USAGE, DIGITIZER_TIP_SWITCH,                                           \
      HID_LOGICAL_MIN, 0x00,                                                     \
      HID_LOGICAL_MAX, 0x01,                                                     \
      HID_REPORT_SIZE, 1,                                                        \
      HID_REPORT_COUNT, 1,                                                       \
      HID_INPUT, INPUT_DATA_VAR_ABS,                                             \
      HID_USAGE, DIGITIZER_TOUCH_VALID,                                          \
      HID_INPUT, INPUT_DATA_VAR_ABS,                                             \
      HID_REPORT_SIZE, 6,                                                        \
      HID_REPORT_COUNT, 1,                                                       \
      HID_INPUT, INPUT_CONST_VAR_ABS,                                            \
      HID_USAGE, DIGITIZER_CONTACT_ID,                                           \
      HID_REPORT_SIZE, 8,                                                        \
      HID_REPORT_COUNT, 1,                                                       \
      HID_LOGICAL_MIN, 0x00,                                                     \
      0x26, 0xFF, 0x00,                       /* Logical Maximum 255 */          \
      HID_INPUT, INPUT_DATA_VAR_ABS,                                             \
      HID_USAGE_PAGE, HID_PAGE_DESKTOP,                                          \
      HID_USAGE, DESKTOP_X,                                                      \
      HID_LOGICAL_MIN, 0x00,                                                     \
      0x26, 0xFF, 0x7F,                       /* Logical Maximum 32767 */        \
      HID_REPORT_SIZE, 16,                                                       \
      HID_REPORT_COUNT, 1,                                                       \
      HID_INPUT, INPUT_DATA_VAR_ABS,                                             \
      HID_USAGE, DESKTOP_Y,                                                      \
      HID_INPUT, INPUT_DATA_VAR_ABS,                                             \
      HID_USAGE_PAGE, HID_PAGE_DIGITIZER,                                        \
    HID_END_COLLECTION

const uint8_t tb710fu_hid_touch_descriptor[] = {
    HID_USAGE_PAGE, HID_PAGE_DIGITIZER,
    HID_USAGE, DIGITIZER_TOUCH_SCREEN,
    HID_COLLECTION, 0x01,                        /* Application */
    0x85, TB710FU_HID_TOUCH_REPORT_ID,           /* Report ID 3 */

    FINGER_COLLECTION, FINGER_COLLECTION, FINGER_COLLECTION, FINGER_COLLECTION,
    FINGER_COLLECTION, FINGER_COLLECTION, FINGER_COLLECTION, FINGER_COLLECTION,
    FINGER_COLLECTION, FINGER_COLLECTION,

    HID_USAGE, DIGITIZER_CONTACT_COUNT,
    HID_REPORT_SIZE, 8,
    HID_REPORT_COUNT, 1,
    HID_LOGICAL_MIN, 0x00,
    0x26, 0xFF, 0x00,                            /* Logical Maximum 255 */
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_END_COLLECTION,
};
const uint8_t tb710fu_hid_keys_descriptor[] = {
    /* Primary usage must be Keyboard (1,6): on 26C5035r the only personality
     * declaring (0x0C,0x01) is "Peppy Touch Display" gated on Transport=FIFO.
     * "HID Keyboard Driver" matches (1,6) and handles Consumer-page media keys. */
    HID_USAGE_PAGE, HID_PAGE_DESKTOP,
    HID_USAGE, DESKTOP_KEYBOARD,
    HID_COLLECTION, 0x01,                        /* Application */
    HID_USAGE_PAGE, HID_PAGE_CONSUMER,
    HID_USAGE, CONSUMER_CONTROL,
    HID_COLLECTION, 0x02,                        /* Logical */
    HID_USAGE, CONSUMER_POWER,
    HID_USAGE, CONSUMER_VOLUME_UP,
    HID_USAGE, CONSUMER_VOLUME_DOWN,
    HID_LOGICAL_MIN, 0x00,
    HID_LOGICAL_MAX, 0x01,
    HID_REPORT_SIZE, 1,
    HID_REPORT_COUNT, 3,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_REPORT_SIZE, 5,
    HID_REPORT_COUNT, 1,
    HID_INPUT, INPUT_CONST_VAR_ABS,
    HID_END_COLLECTION,                          /* Logical, consumer */
    HID_END_COLLECTION,
};

const uint8_t tb710fu_hid_keyboard_descriptor[] = {
    /* Standard USB boot keyboard for the Pogo cover: 8-bit modifier bitmap,
     * one reserved byte, six key usages, followed by five Consumer-page media
     * bits plus three constant padding bits (1 extra input byte, report stays
     * free of Report IDs).  The LED output report is part of the boot keyboard
     * descriptor and is required for macOS to send Caps Lock feedback; the
     * probe forwards bit 1 to the Pogo firmware so the physical Caps Lock
     * indicator follows the system lock state. */
    HID_USAGE_PAGE, HID_PAGE_DESKTOP,
    HID_USAGE, DESKTOP_KEYBOARD,
    HID_COLLECTION, 0x01u,                       /* Application */
    HID_USAGE_PAGE, 0x07u,                       /* Keyboard/Keypad */
    0x19u, 0xE0u,                                /* Usage Minimum (Left Control) */
    0x29u, 0xE7u,                                /* Usage Maximum (Right GUI) */
    HID_LOGICAL_MIN, 0x00u,
    HID_LOGICAL_MAX, 0x01u,
    HID_REPORT_SIZE, 1u,
    HID_REPORT_COUNT, 8u,
    HID_INPUT, INPUT_DATA_VAR_ABS,               /* Modifier byte */
    HID_REPORT_COUNT, 1u,
    HID_REPORT_SIZE, 8u,
    HID_INPUT, 0x01u,                            /* Constant reserved byte */
    HID_REPORT_COUNT, 6u,
    HID_REPORT_SIZE, 8u,
    HID_LOGICAL_MIN, 0x00u,
    0x26u, 0xFFu, 0x00u,                         /* Logical Maximum 255 */
    HID_USAGE_PAGE, 0x07u,
    0x19u, 0x00u,                                /* Usage Minimum 0 */
    0x2Au, 0xFFu, 0x00u,                         /* Usage Maximum 255 */
    HID_INPUT, 0x00u,                            /* Input (Data, Array) */
    HID_USAGE_PAGE, HID_PAGE_CONSUMER,
    HID_USAGE, CONSUMER_CONTROL,
    HID_COLLECTION, 0x02u,                       /* Logical: Consumer Control */
    HID_USAGE, CONSUMER_MUTE,                    /* 0xE2 */
    HID_USAGE, CONSUMER_VOLUME_UP,               /* 0xE9 */
    HID_USAGE, CONSUMER_VOLUME_DOWN,             /* 0xEA */
    HID_USAGE, CONSUMER_BRIGHTNESS_UP,           /* 0x6F */
    HID_USAGE, CONSUMER_BRIGHTNESS_DOWN,         /* 0x70 */
    HID_LOGICAL_MIN, 0x00u,
    HID_LOGICAL_MAX, 0x01u,
    HID_REPORT_SIZE, 1u,
    HID_REPORT_COUNT, 5u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_REPORT_COUNT, 1u,
    HID_REPORT_SIZE, 3u,
    HID_INPUT, INPUT_CONST_VAR_ABS,              /* 3-bit constant padding */
    HID_END_COLLECTION,
    HID_USAGE_PAGE, 0x08u,                       /* LEDs */
    0x19u, 0x01u,                                /* Usage Minimum (Num Lock) */
    0x29u, 0x05u,                                /* Usage Maximum (Kana) */
    HID_LOGICAL_MIN, 0x00u,
    HID_LOGICAL_MAX, 0x01u,
    HID_REPORT_COUNT, 5u,
    HID_REPORT_SIZE, 1u,
    0x91u, INPUT_DATA_VAR_ABS,                   /* Output (Data, Var, Abs) */
    HID_REPORT_COUNT, 1u,
    HID_REPORT_SIZE, 3u,
    0x91u, INPUT_CONST_VAR_ABS,                  /* Output (Const, Var, Abs) */
    HID_END_COLLECTION,
};

const uint8_t tb710fu_hid_pointer_descriptor[] = {
    /* Absolute desktop pointer (Mouse 0x01/0x02): left button (1 bit) + 7 pad +
     * absolute X/Y (16-bit each, 0..32767) = 5 bytes, no Report ID. Matches
     * AppleUserHIDDrivers Mouse/Pointer personality on macOS 27.3. */
    HID_USAGE_PAGE, HID_PAGE_DESKTOP,
    HID_USAGE, 0x02u,                            /* Mouse */
    HID_COLLECTION, 0x01u,                       /* Application */
    HID_USAGE, 0x01u,                            /* Pointer */
    HID_COLLECTION, 0x00u,                       /* Physical */
    HID_USAGE_PAGE, 0x09u,                       /* Button */
    HID_USAGE, 0x01u,                            /* Button 1 (Left) */
    HID_LOGICAL_MIN, 0x00u,
    HID_LOGICAL_MAX, 0x01u,
    HID_REPORT_SIZE, 1u,
    HID_REPORT_COUNT, 1u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_REPORT_SIZE, 7u,
    HID_REPORT_COUNT, 1u,
    HID_INPUT, INPUT_CONST_VAR_ABS,
    HID_USAGE_PAGE, HID_PAGE_DESKTOP,
    HID_USAGE, DESKTOP_X,
    HID_USAGE, DESKTOP_Y,
    HID_LOGICAL_MIN, 0x00u,
    0x26u, 0xFFu, 0x7Fu,                         /* Logical Maximum 32767 */
    HID_REPORT_SIZE, 16u,
    HID_REPORT_COUNT, 2u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_END_COLLECTION,
    HID_END_COLLECTION,
};

const uint8_t tb710fu_hid_pen_descriptor[] = {
    /* Active Stylus Digitizer (0x0D/0x02 Pen -> 0x20 Stylus), Report ID 4, 9-byte payload:
     * byte 0: Tip(0x42), Barrel(0x44), SecBarrel(0x5A), Invert(0x3C), InRange(0x32), 3 pad
     * bytes 1-2: X (0..32000, physical 0..2735 in 0.1mm)
     * bytes 3-4: Y (0..20000, physical 0..1710 in 0.1mm)
     * bytes 5-6: Tip Pressure (0x30, 0..4095)
     * byte 7: X Tilt (0x3D, -60..60 deg)
     * byte 8: Y Tilt (0x3E, -60..60 deg) */
    HID_USAGE_PAGE, HID_PAGE_DIGITIZER,
    HID_USAGE, 0x02u,                            /* Pen */
    HID_COLLECTION, 0x01u,                       /* Application */
    0x85u, TB710FU_HID_PEN_REPORT_ID,            /* Report ID 4 */
    HID_USAGE, 0x20u,                            /* Stylus */
    HID_COLLECTION, 0x00u,                       /* Physical */
    HID_USAGE, 0x42u,                            /* Tip Switch */
    HID_USAGE, 0x44u,                            /* Barrel Switch */
    HID_USAGE, 0x5Au,                            /* Secondary Barrel Switch */
    HID_USAGE, 0x3Cu,                            /* Invert */
    HID_USAGE, 0x32u,                            /* In Range */
    HID_LOGICAL_MIN, 0x00u,
    HID_LOGICAL_MAX, 0x01u,
    HID_REPORT_SIZE, 1u,
    HID_REPORT_COUNT, 5u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_REPORT_SIZE, 3u,
    HID_REPORT_COUNT, 1u,
    HID_INPUT, INPUT_CONST_VAR_ABS,
    HID_USAGE_PAGE, HID_PAGE_DESKTOP,
    0x55u, 0x0Eu,                                /* Unit Exponent (-2: 0.1 mm) */
    0x65u, 0x11u,                                /* Unit (cm) */
    HID_USAGE, DESKTOP_X,
    HID_LOGICAL_MIN, 0x00u,
    0x26u, 0x00u, 0x7Du,                         /* Logical Maximum 32000 */
    0x35u, 0x00u,                                /* Physical Minimum 0 */
    0x46u, 0xAFu, 0x0Au,                         /* Physical Maximum 2735 (273.5 mm) */
    HID_REPORT_SIZE, 16u,
    HID_REPORT_COUNT, 1u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_USAGE, DESKTOP_Y,
    0x26u, 0x20u, 0x4Eu,                         /* Logical Maximum 20000 */
    0x46u, 0xAEu, 0x06u,                         /* Physical Maximum 1710 (171.0 mm) */
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_USAGE_PAGE, HID_PAGE_DIGITIZER,
    0x55u, 0x00u,                                /* Unit Exponent (0) */
    0x65u, 0x00u,                                /* Unit (None) */
    HID_USAGE, 0x30u,                            /* Tip Pressure */
    0x26u, 0xFFu, 0x0Fu,                         /* Logical Maximum 4095 */
    0x45u, 0x00u,                                /* Physical Maximum 0 */
    HID_REPORT_SIZE, 16u,
    HID_REPORT_COUNT, 1u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_USAGE, 0x3Du,                            /* X Tilt */
    HID_USAGE, 0x3Eu,                            /* Y Tilt */
    0x15u, 0xC4u,                                /* Logical Minimum -60 */
    0x25u, 0x3Cu,                                /* Logical Maximum 60 */
    0x35u, 0xC4u,                                /* Physical Minimum -60 */
    0x45u, 0x3Cu,                                /* Physical Maximum 60 */
    0x65u, 0x14u,                                /* Unit (Degrees) */
    HID_REPORT_SIZE, 8u,
    HID_REPORT_COUNT, 2u,
    HID_INPUT, INPUT_DATA_VAR_ABS,
    HID_END_COLLECTION,
    HID_END_COLLECTION,
};

const unsigned tb710fu_hid_touch_descriptor_bytes =
    (unsigned)(sizeof(tb710fu_hid_touch_descriptor) / sizeof(tb710fu_hid_touch_descriptor[0]));
const unsigned tb710fu_hid_keys_descriptor_bytes =
    (unsigned)(sizeof(tb710fu_hid_keys_descriptor) / sizeof(tb710fu_hid_keys_descriptor[0]));
const unsigned tb710fu_hid_keyboard_descriptor_bytes =
    (unsigned)(sizeof(tb710fu_hid_keyboard_descriptor) / sizeof(tb710fu_hid_keyboard_descriptor[0]));
const unsigned tb710fu_hid_pointer_descriptor_bytes =
    (unsigned)(sizeof(tb710fu_hid_pointer_descriptor) / sizeof(tb710fu_hid_pointer_descriptor[0]));
const unsigned tb710fu_hid_pen_descriptor_bytes =
    (unsigned)(sizeof(tb710fu_hid_pen_descriptor) / sizeof(tb710fu_hid_pen_descriptor[0]));

/* ---- bit writer ---- */

struct bit_writer {
    uint8_t *report;
    size_t bytes;
    unsigned bit;
    int overflow;
};

static void put_bits(struct bit_writer *writer, uint32_t value, unsigned bits)
{
    unsigned i;

    for (i = 0u; i < bits; ++i) {
        const unsigned index = writer->bit >> 3;
        const unsigned offset = writer->bit & 7u;

        if (index >= writer->bytes) {
            writer->overflow = 1;
            return;
        }
        if ((value >> i) & 1u) writer->report[index] |= (uint8_t)(1u << offset);
        writer->bit++;
    }
}

/* ---- report writers ---- */

unsigned tb710fu_hid_touch_report(const struct tb710fu_hid_contact *contacts, unsigned count,
                                  uint8_t *report, size_t bytes)
{
    struct bit_writer writer;
    unsigned i;

    if (!report || bytes < TB710FU_HID_TOUCH_BYTES) return 0;
    if (count > TB710FU_HID_TOUCH_MAX_CONTACTS) return 0;
    if (count != 0u && !contacts) return 0;
    memset(report, 0, bytes);
    report[0] = TB710FU_HID_TOUCH_REPORT_ID;
    writer.report = report + 1u;
    writer.bytes = bytes - 1u;
    writer.bit = 0u;
    writer.overflow = 0;

    for (i = 0u; i < TB710FU_HID_TOUCH_MAX_CONTACTS; ++i) {
        const struct tb710fu_hid_contact *contact = i < count ? &contacts[i] : NULL;
        uint16_t x, y;
        uint32_t flags;

        if (!contact || (contact->id == 0u && !contact->active)) {
            put_bits(&writer, 0u, 8u);
            put_bits(&writer, 0u, 8u);
            put_bits(&writer, 0u, 16u);
            put_bits(&writer, 0u, 16u);
            continue;
        }
        x = contact->x > TB710FU_HID_TOUCH_NORM_MAX ? TB710FU_HID_TOUCH_NORM_MAX : contact->x;
        y = contact->y > TB710FU_HID_TOUCH_NORM_MAX ? TB710FU_HID_TOUCH_NORM_MAX : contact->y;
        flags = contact->active ? 0x03u : 0x02u; /* bit0=TipSwitch, bit1=TouchValid */
        put_bits(&writer, flags, 2u);
        put_bits(&writer, 0u, 6u);
        put_bits(&writer, contact->id, 8u);
        put_bits(&writer, (uint32_t)x, 16u);
        put_bits(&writer, (uint32_t)y, 16u);
    }
    put_bits(&writer, count, 8u);
    if (writer.overflow || writer.bit != TB710FU_HID_TOUCH_PAYLOAD_BYTES * 8u) return 0;
    return TB710FU_HID_TOUCH_BYTES;
}

unsigned tb710fu_hid_key_report(unsigned keys, uint8_t *report, size_t bytes)
{
    if (!report || bytes < TB710FU_HID_KEY_BYTES) return 0;
    report[0] = (uint8_t)(keys & 0x7u);
    return TB710FU_HID_KEY_BYTES;
}

unsigned tb710fu_hid_pointer_report(int down, uint16_t x, uint16_t y,
                                    uint8_t *report, size_t bytes)
{
    if (!report || bytes < TB710FU_HID_POINTER_BYTES) return 0;
    if (x > TB710FU_HID_POINTER_MAX) x = TB710FU_HID_POINTER_MAX;
    if (y > TB710FU_HID_POINTER_MAX) y = TB710FU_HID_POINTER_MAX;
    report[0] = down ? 1u : 0u;
    report[1] = (uint8_t)(x & 0xFFu);
    report[2] = (uint8_t)(x >> 8);
    report[3] = (uint8_t)(y & 0xFFu);
    report[4] = (uint8_t)(y >> 8);
    return TB710FU_HID_POINTER_BYTES;
}

unsigned tb710fu_hid_pen_report(int in_range, int tip, int barrel1, int barrel2,
                                uint16_t x, uint16_t y, uint16_t pressure,
                                int8_t tilt_x, int8_t tilt_y,
                                uint8_t *report, size_t bytes)
{
    uint8_t flags = 0u;

    if (!report || bytes < TB710FU_HID_PEN_BYTES) return 0;
    if (x > 32000u) x = 32000u;
    if (y > 20000u) y = 20000u;
    if (pressure > 4095u) pressure = 4095u;
    if (tilt_x > 60) tilt_x = 60;
    if (tilt_x < -60) tilt_x = -60;
    if (tilt_y > 60) tilt_y = 60;
    if (tilt_y < -60) tilt_y = -60;

    if (tip) flags |= (1u << 0);
    if (barrel1) flags |= (1u << 1);
    if (barrel2) flags |= (1u << 2);
    if (in_range) flags |= (1u << 4);

    report[0] = TB710FU_HID_PEN_REPORT_ID;
    report[1] = flags;
    report[2] = (uint8_t)(x & 0xFFu);
    report[3] = (uint8_t)(x >> 8);
    report[4] = (uint8_t)(y & 0xFFu);
    report[5] = (uint8_t)(y >> 8);
    report[6] = (uint8_t)(pressure & 0xFFu);
    report[7] = (uint8_t)(pressure >> 8);
    report[8] = (uint8_t)tilt_x;
    report[9] = (uint8_t)tilt_y;
    return TB710FU_HID_PEN_BYTES;
}

unsigned tb710fu_hid_keyboard_led_report(unsigned leds, uint8_t *report, size_t bytes)
{
    if (!report || bytes < TB710FU_HID_KEYBOARD_LED_BYTES) return 0;
    report[0] = (uint8_t)(leds & 0x1Fu);
    return TB710FU_HID_KEYBOARD_LED_BYTES;
}

/* ---- Pogo keyboard / F-row state machine ---- */

#define POGO_CSMR_MUTE         0x00E2u
#define POGO_CSMR_VOL_UP       0x00E9u
#define POGO_CSMR_VOL_DOWN     0x00EAu
#define POGO_CSMR_BRIGHT_UP    0x006Fu
#define POGO_CSMR_BRIGHT_DOWN  0x0070u
#define POGO_CSMR_SCREEN_LOCK  0x038Eu
#define POGO_CSMR_MIC_MUTE     0x0391u
#define POGO_CSMR_TP_TOGGLE    0x0392u
#define POGO_CSMR_SEARCH       0x0393u
#define POGO_CSMR_FULL_SCREEN  0x0394u
#define POGO_CSMR_ASPECT       0x0395u
#define POGO_CSMR_FN_TOGGLE    0x0398u

#define POGO_HID_PRINT_SCREEN  0x46u
#define POGO_HID_F7            0x40u

/* Official lenovo_keyboard fn_row_key(): only F1..F9 positions remap. */
static uint8_t pogo_fn_row_hid(uint16_t usage)
{
    switch (usage) {
    case POGO_CSMR_MUTE:        return 0x3Au;   /* F1 */
    case POGO_CSMR_VOL_DOWN:    return 0x3Bu;   /* F2 */
    case POGO_CSMR_VOL_UP:      return 0x3Cu;   /* F3 */
    case POGO_CSMR_MIC_MUTE:    return 0x3Du;   /* F4 */
    case POGO_CSMR_BRIGHT_DOWN: return 0x3Eu;   /* F5 */
    case POGO_CSMR_BRIGHT_UP:   return 0x3Fu;   /* F6 */
    case POGO_CSMR_FULL_SCREEN: return 0x41u;   /* F8 */
    case POGO_CSMR_ASPECT:      return 0x42u;   /* F9 */
    default:                    return 0u;
    }
}

static int pogo_u16_in_pair(const uint16_t pair[2], uint16_t value)
{
    return pair[0] == value || pair[1] == value;
}

/* Same busy rule as Arch keyboard.c fn_row_busy() and Windows PogoKeyFnRowBusy():
 * refuse a star toggle while PrintScreen/F7 or an F-row media key is held (or
 * arrives in the same frame), so a mode switch never strands a key release. */
static int pogo_fn_row_busy(const struct tb710fu_pogo_key_state *state,
                            const uint16_t old_u[2], const uint16_t new_u[2])
{
    unsigned i;
    for (i = 0u; i < 6u; ++i) {
        if (state->kb_keys[i] == POGO_HID_PRINT_SCREEN) return 1;
    }
    for (i = 0u; i < 2u; ++i) {
        if (pogo_fn_row_hid(old_u[i]) != 0u || pogo_fn_row_hid(new_u[i]) != 0u) return 1;
    }
    return 0;
}

static void pogo_add_kb_usage(uint8_t kb[8], unsigned *count, uint8_t usage)
{
    unsigned i;
    if (!usage || *count >= 6u) return;
    for (i = 0u; i < *count; ++i) {
        if (kb[2u + i] == usage) return;
    }
    kb[2u + (*count)++] = usage;
}

void tb710fu_pogo_key_init(struct tb710fu_pogo_key_state *state)
{
    if (!state) return;
    memset(state, 0, sizeof(*state));
}

void tb710fu_pogo_key_release_all(struct tb710fu_pogo_key_state *state)
{
    int fn_mode;
    if (!state) return;
    fn_mode = state->fn_mode;
    memset(state, 0, sizeof(*state));
    state->fn_mode = fn_mode;
}

void tb710fu_pogo_key_on_keypress(struct tb710fu_pogo_key_state *state,
                                  const uint8_t *payload, size_t bytes)
{
    if (!state || !payload || bytes < 9u) return;
    state->kb_modifiers = payload[2];
    memcpy(state->kb_keys, &payload[3], 6u);
}

unsigned tb710fu_pogo_key_on_mmkey(struct tb710fu_pogo_key_state *state,
                                   const uint8_t *payload, size_t bytes)
{
    uint16_t old_u[2], new_u[2];
    unsigned flags = 0u;
    unsigned i;

    if (!state || !payload || bytes < 6u) return 0u;
    old_u[0] = state->mm_usage[0];
    old_u[1] = state->mm_usage[1];
    for (i = 0u; i < 2u; ++i) {
        new_u[i] = (uint16_t)((uint16_t)payload[2u + 2u * i] |
                              ((uint16_t)payload[3u + 2u * i] << 8));
    }
    for (i = 0u; i < 2u; ++i) {
        const uint16_t u = new_u[i];
        if (!u || pogo_u16_in_pair(old_u, u)) continue;
        if (u == POGO_CSMR_FN_TOGGLE) {
            if (!pogo_fn_row_busy(state, old_u, new_u)) {
                state->fn_mode = !state->fn_mode;
                flags |= TB710FU_POGO_KEY_FLAG_FN_TOGGLED;
            }
        } else if (u == POGO_CSMR_TP_TOGGLE) {
            flags |= TB710FU_POGO_KEY_FLAG_TP_TOGGLED;
        }
    }
    state->mm_usage[0] = new_u[0];
    state->mm_usage[1] = new_u[1];
    return flags;
}

unsigned tb710fu_pogo_key_build_report(const struct tb710fu_pogo_key_state *state,
                                        uint8_t *report, size_t bytes)
{
    uint8_t kb[8] = {};
    uint8_t csmr = 0u;
    uint8_t mods;
    unsigned count = 0u;
    unsigned i;

    if (!state || !report || bytes < TB710FU_HID_KEYBOARD_BYTES) return 0u;
    mods = state->kb_modifiers;
    for (i = 0u; i < 6u; ++i) {
        uint8_t k = state->kb_keys[i];
        if (!k) continue;
        if (state->fn_mode && k == POGO_HID_PRINT_SCREEN) k = POGO_HID_F7;
        pogo_add_kb_usage(kb, &count, k);
    }
    if (state->fn_mode) {
        for (i = 0u; i < 2u; ++i) {
            pogo_add_kb_usage(kb, &count, pogo_fn_row_hid(state->mm_usage[i]));
        }
    } else {
        for (i = 0u; i < 2u; ++i) {
            switch (state->mm_usage[i]) {
            case POGO_CSMR_MUTE:
                csmr |= TB710FU_HID_KB_CSMR_MUTE;
                break;
            case POGO_CSMR_VOL_UP:
                csmr |= TB710FU_HID_KB_CSMR_VOL_UP;
                break;
            case POGO_CSMR_VOL_DOWN:
                csmr |= TB710FU_HID_KB_CSMR_VOL_DOWN;
                break;
            case POGO_CSMR_BRIGHT_UP:
                csmr |= TB710FU_HID_KB_CSMR_BRIGHT_UP;
                break;
            case POGO_CSMR_BRIGHT_DOWN:
                csmr |= TB710FU_HID_KB_CSMR_BRIGHT_DOWN;
                break;
            case POGO_CSMR_SEARCH:
                /* Left GUI + Space: Spotlight / search. */
                mods |= 0x08u;
                pogo_add_kb_usage(kb, &count, 0x2Cu);
                break;
            case POGO_CSMR_SCREEN_LOCK:
                /* Ctrl + Cmd + Q: macOS Lock Screen. */
                mods |= 0x09u;
                pogo_add_kb_usage(kb, &count, 0x14u);
                break;
            case POGO_CSMR_FULL_SCREEN:
                /* Ctrl + Cmd + F: macOS standard toggle full screen. */
                mods |= 0x09u;
                pogo_add_kb_usage(kb, &count, 0x09u);
                break;
            default:
                /* 0x391 (mic mute), 0x395 and unknown 0x39x codes have no native
                 * macOS Consumer mapping in IOHIDConsumer; do not invent chords. */
                break;
            }
        }
    }
    kb[0] = mods;
    memcpy(report, kb, sizeof(kb));
    report[8] = csmr;
    return TB710FU_HID_KEYBOARD_BYTES;
}

/* ---- descriptor interpreter (host tests and the probe's self-check) ---- */

struct hid_state {
    unsigned report_id;
    unsigned report_size;
    unsigned report_count;
    int32_t logical_max;
    int32_t logical_min;
    int32_t physical_max;
    int32_t physical_min;
    unsigned usages[8];         /* Usage items accumulate until a Main item. */
    unsigned usage_count;
    unsigned usage_page;
    unsigned unit_exponent;
    int has_count;
    int has_size;
    int has_physical;
    int in_collection;
    unsigned bits;
};

/* HID data values are two's complement; sign extend the declared width. */
static int32_t hid_signed(unsigned value, unsigned size)
{
    switch (size) {
    case 1u: return (int32_t)(int8_t)value;
    case 2u: return (int32_t)(int16_t)value;
    case 4u: return (int32_t)value;
    default: return 0;
    }
}

/* First scroll axis that Apple's determineResolution() can classify.
 * `valid` is 1 when a Generic Desktop Wheel or Z element was seen; the caller
 * then evaluates the same formula macOS uses:
 *     (logicalMax - logicalMin) / (physicalMax - physicalMin), scaled by the
 *     unit exponent, compared against the 18 << 16 precise-scroll threshold. */
int tb710fu_hid_scroll_axis(const uint8_t *descriptor, size_t bytes, unsigned report_id,
                            struct tb710fu_hid_scroll_axis *out)
{
    struct hid_state state;
    size_t offset = 0;

    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!descriptor || bytes == 0u) return 0;
    memset(&state, 0, sizeof(state));
    state.report_id = 0u;

    while (offset < bytes) {
        const uint8_t prefix = descriptor[offset];
        unsigned size;
        unsigned value = 0u;
        size_t payload;

        if (prefix == 0xFEu) {
            const unsigned length = offset + 1u < bytes ? descriptor[offset + 1] : 0u;
            offset += 3u + length;
            continue;
        }
        size = prefix & 0x3u;
        if (size == 3u) size = 4u;
        payload = (size_t)size;
        if (offset + 1u + payload > bytes) return 0;
        switch (size) {
        case 1u: value = descriptor[offset + 1u]; break;
        case 2u: value = (unsigned)descriptor[offset + 1u] |
                         ((unsigned)descriptor[offset + 2u] << 8); break;
        case 4u: value = (unsigned)descriptor[offset + 1u] |
                         ((unsigned)descriptor[offset + 2u] << 8) |
                         ((unsigned)descriptor[offset + 3u] << 16) |
                         ((unsigned)descriptor[offset + 4u] << 24); break;
        default: value = 0u; break;
        }

        switch (prefix & 0xFCu) {
        case 0x04u: /* Usage Page */
            state.usage_page = value;
            break;
        case 0x08u: /* Usage */
            if (state.usage_count < sizeof(state.usages) / sizeof(state.usages[0])) {
                state.usages[state.usage_count] = value;
            }
            state.usage_count++;
            break;
        case 0x14u: /* Logical Minimum */
            state.logical_min = hid_signed(value, size);
            break;
        case 0x24u: /* Logical Maximum */
            state.logical_max = hid_signed(value, size);
            break;
        case 0x34u: /* Physical Minimum */
            state.physical_min = hid_signed(value, size);
            state.has_physical = 1;
            break;
        case 0x44u: /* Physical Maximum */
            state.physical_max = hid_signed(value, size);
            state.has_physical = 1;
            break;
        case 0x54u: /* Unit Exponent */
            state.unit_exponent = value & 0x0Fu;
            break;
        case 0x74u: /* Report Size */
            state.report_size = value;
            state.has_size = 1;
            break;
        case 0x94u: /* Report Count */
            state.report_count = value;
            state.has_count = 1;
            break;
        case 0x80u: { /* Input: bit0 Constant, bit1 Variable, bit2 Relative. */
            unsigned index;

            if (state.report_id == report_id &&
                (value & 0x01u) == 0u &&        /* not Constant padding */
                (value & 0x02u) != 0u &&        /* Variable, not Array */
                (value & 0x04u) != 0u &&        /* Relative only */
                state.usage_page == 0x01u &&
                state.report_size == 16u &&
                state.report_count >= 1u) {
                for (index = 0u; index < state.usage_count; ++index) {
                    if (index >= sizeof(state.usages) / sizeof(state.usages[0])) break;
                    if (state.usages[index] != 0x38u && state.usages[index] != 0x32u) continue;
                    if (out->valid) break;
                    out->valid = 1;
                    out->usage = state.usages[index];
                    out->report_size = state.report_size;
                    out->logical_min = state.logical_min;
                    out->logical_max = state.logical_max;
                    out->physical_min = state.physical_min;
                    out->physical_max = state.physical_max;
                    out->unit_exponent = state.unit_exponent;
                }
            }
            /* A Main item consumes the pending Usage items. */
            state.usage_count = 0u;
            break;
        }
        case 0xA0u: /* Collection also consumes them. */
            state.usage_count = 0u;
            break;
        default:
            break;
        }
        offset += 1u + payload;
    }
    return out->valid;
}

static unsigned hid_report_bits_kind(const uint8_t *descriptor, size_t bytes,
                                     unsigned report_id, unsigned main_item)
{
    struct hid_state state;
    size_t offset = 0;

    if (!descriptor || bytes == 0u) return 0;
    memset(&state, 0, sizeof(state));
    state.report_id = 0u; /* descriptors without a report id report to id 0 */

    while (offset < bytes) {
        const uint8_t prefix = descriptor[offset];
        unsigned size;
        unsigned value = 0u;
        size_t payload;

        if (prefix == 0xFEu) {
            /* long item: skip its declared payload */
            const unsigned length = offset + 1u < bytes ? descriptor[offset + 1] : 0u;
            offset += 3u + length;
            continue;
        }
        size = prefix & 0x3u;
        if (size == 3u) size = 4u;
        payload = (size_t)size;
        if (offset + 1u + payload > bytes) return 0;
        switch (size) {
        case 1u: value = descriptor[offset + 1u]; break;
        case 2u: value = (unsigned)descriptor[offset + 1u] |
                         ((unsigned)descriptor[offset + 2u] << 8); break;
        case 4u: value = (unsigned)descriptor[offset + 1u] |
                         ((unsigned)descriptor[offset + 2u] << 8) |
                         ((unsigned)descriptor[offset + 3u] << 16) |
                         ((unsigned)descriptor[offset + 4u] << 24); break;
        default: value = 0u; break;
        }

        switch (prefix & 0xFCu) {
        case 0x84u: /* Report ID */
            state.report_id = value;
            break;
        case 0x74u: /* Report Size */
            state.report_size = value;
            state.has_size = 1;
            break;
        case 0x94u: /* Report Count */
            state.report_count = value;
            state.has_count = 1;
            break;
        case 0x24u: /* Logical Maximum */
            state.logical_max = value;
            break;
        case 0xA0u: /* Collection */
            state.in_collection = 1;
            break;
        case 0xC0u: /* End Collection */
            state.in_collection = 0;
            break;
        case 0x80u: /* Input */
        case 0x90u: /* Output */
            if ((prefix & 0xFCu) == main_item && state.report_id == report_id) {
                if (!state.has_size || !state.has_count) return 0;
                state.bits += state.report_size * state.report_count;
            }
            break;
        default:
            break;
        }
        offset += 1u + payload;
    }
    return state.bits;
}

unsigned tb710fu_hid_report_bits(const uint8_t *descriptor, size_t bytes, unsigned report_id)
{
    return hid_report_bits_kind(descriptor, bytes, report_id, 0x80u);
}

unsigned tb710fu_hid_report_output_bits(const uint8_t *descriptor, size_t bytes, unsigned report_id)
{
    return hid_report_bits_kind(descriptor, bytes, report_id, 0x90u);
}
