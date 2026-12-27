/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* HID descriptors and report packing for the TB710FU digitizer and keys.
 *
 * The descriptors are written by hand and the report writers are checked
 * against them: scripts/check-tb710fu-input-host.py parses the descriptors
 * with a small HID item interpreter, sums the Input field widths and asserts
 * that the writers fill exactly that many bits. That is the property that
 * keeps the two halves from drifting apart, not a comment.
 *
 * Both devices carry exactly one input report, so neither descriptor needs a
 * Report ID: the report bytes below are the whole transaction.
 *
 * Digitizer layout (61 bytes):
 *   byte  0      Contact Count          (0..10)
 *   per finger, 6 bytes:
 *     byte 0     Contact Identifier     (8 bits)
 *     byte 1     Tip Switch, In Range   (2 bits) + 6 bits padding
 *     bytes 2-3  X, logical 0..3199     (16 bits)
 *     bytes 4-5  Y, logical 0..1999     (16 bits)
 * A finger slot whose identifier is absent is emitted with Tip Switch and
 * In Range cleared and coordinates left at the previous value.
 *
 * Key layout (1 byte): Power, Volume Increment, Volume
 * Decrement as three absolute bits plus five constant bits.
 *
 * Pogo keyboard layout (9-byte input, 1-byte LED output): an 8-byte standard
 * USB boot keyboard report followed by one byte of Consumer-page media bits
 * (Mute, Volume Up/Down, Display Brightness Up/Down).  IOHIDEventDriver stores
 * Consumer-page elements in its keyboard element list and routes them to
 * IOHIDConsumer, which provides native volume/brightness OSD and auto-repeat.
 * The LED output element stays a separate 1-byte report so macOS Caps Lock
 * feedback reaches the Pogo firmware unchanged.
 */
#ifndef TB710FU_HID_H
#define TB710FU_HID_H

#include <stdint.h>
#include <stddef.h>

#define TB710FU_HID_TOUCH_REPORT_ID     3u
#define TB710FU_HID_TOUCH_BYTES         62u
#define TB710FU_HID_TOUCH_PAYLOAD_BYTES 61u
#define TB710FU_HID_TOUCH_MAX_CONTACTS  10u
#define TB710FU_HID_TOUCH_LOGICAL_X     3199u
#define TB710FU_HID_TOUCH_LOGICAL_Y     1999u
#define TB710FU_HID_TOUCH_NORM_MAX      32767u

#define TB710FU_HID_KEY_BYTES         1u
#define TB710FU_HID_POINTER_BYTES     5u
#define TB710FU_HID_POINTER_MAX       32767u
#define TB710FU_HID_PEN_REPORT_ID     4u
#define TB710FU_HID_PEN_BYTES         10u

#define TB710FU_HID_KEYBOARD_BYTES        9u
#define TB710FU_HID_KEYBOARD_LED_BYTES    1u
#define TB710FU_HID_KEYBOARD_LED_CAPS     (1u << 1)   /* LED usage 0x02 */

/* Byte 8 of the Pogo keyboard input report: Consumer page 0x0C usages. */
#define TB710FU_HID_KB_CSMR_MUTE          (1u << 0)   /* 0x00E2 Mute */
#define TB710FU_HID_KB_CSMR_VOL_UP        (1u << 1)   /* 0x00E9 Volume Increment */
#define TB710FU_HID_KB_CSMR_VOL_DOWN      (1u << 2)   /* 0x00EA Volume Decrement */
#define TB710FU_HID_KB_CSMR_BRIGHT_UP     (1u << 3)   /* 0x006F Brightness Increment */
#define TB710FU_HID_KB_CSMR_BRIGHT_DOWN   (1u << 4)   /* 0x0070 Brightness Decrement */

/* Flags returned by tb710fu_pogo_key_on_mmkey(). */
#define TB710FU_POGO_KEY_FLAG_FN_TOGGLED  1u
#define TB710FU_POGO_KEY_FLAG_TP_TOGGLED  2u

/* Held Pogo key state across 0x11 (keyboard) and 0x12 (consumer) frames.
 * fn_mode is the driver-side star-key lock and survives release_all/detach. */
struct tb710fu_pogo_key_state {
    uint8_t kb_modifiers;
    uint8_t kb_keys[6];
    uint16_t mm_usage[2];
    int fn_mode;
};

/* Resolution the Pogo wheel/Z elements make macOS derive.
 *
 * IOHIDEventService::determineResolution() divides before shifting and
 * truncates, so the declared ranges give (65534 / 660) = 99, i.e. 99 << 16.
 * That clears the 18 << 16 pixel-precise threshold and stays just under the
 * real scroll-consume threshold: IOHIPointing's SCROLL_CONSUME_RESOLUTION is
 * 100 << 16 (fixed 100.0), and consumeClearThreshold is zero until the axis
 * resolution reaches that value.  At 99 << 16 one integer count is only about
 * 3.1 points (versus 10 at 31 << 16), which is what keeps both finger-follow
 * and the post-lift momentum tail from looking like coarse stairs.
 * Tb710fuInputHostTests.c recomputes this from the descriptor bytes. */
#define TB710FU_HID_POGO_SCROLL_LOGICAL_MIN  (-32767)
#define TB710FU_HID_POGO_SCROLL_LOGICAL_MAX  32767
#define TB710FU_HID_POGO_SCROLL_PHYSICAL_MIN (-330)
#define TB710FU_HID_POGO_SCROLL_PHYSICAL_MAX 330
#define TB710FU_HID_POGO_SCROLL_RESOLUTION   99

#define TB710FU_HID_KEY_POWER         (1u << 0)
#define TB710FU_HID_KEY_VOLUME_UP     (1u << 1)
#define TB710FU_HID_KEY_VOLUME_DOWN   (1u << 2)

struct tb710fu_hid_contact {
    uint8_t id;
    int active;         /* 1 = tip down + touch valid (0x03), 0 = tip up + touch valid (0x02) */
    uint16_t x;         /* normalized 0..32767 */
    uint16_t y;         /* normalized 0..32767 */
};

/* One relative scroll axis as macOS reads it back out of a descriptor. */
struct tb710fu_hid_scroll_axis {
    int valid;          /* 1 = a Generic Desktop Wheel/Z relative field was found */
    unsigned usage;     /* 0x38 = Wheel (vertical), 0x32 = Z (horizontal) */
    unsigned report_size;
    int32_t logical_min;
    int32_t logical_max;
    int32_t physical_min;
    int32_t physical_max;
    unsigned unit_exponent;
};

extern const uint8_t tb710fu_hid_touch_descriptor[];
extern const unsigned tb710fu_hid_touch_descriptor_bytes;
extern const uint8_t tb710fu_hid_keys_descriptor[];
extern const unsigned tb710fu_hid_keys_descriptor_bytes;
extern const uint8_t tb710fu_hid_pointer_descriptor[];
extern const unsigned tb710fu_hid_pointer_descriptor_bytes;
extern const uint8_t tb710fu_hid_pen_descriptor[];
extern const unsigned tb710fu_hid_pen_descriptor_bytes;
extern const uint8_t tb710fu_hid_keyboard_descriptor[];
extern const unsigned tb710fu_hid_keyboard_descriptor_bytes;

/* Pack one touch report. Returns the filled length (TB710FU_HID_TOUCH_BYTES) or
 * 0 on a malformed argument. `contacts` must hold `count` entries; slots
 * without an identifier are padded with inactive zeroed fingers. */
unsigned tb710fu_hid_touch_report(const struct tb710fu_hid_contact *contacts, unsigned count,
                                  uint8_t *report, size_t bytes);

/* Pack one key report. Returns TB710FU_HID_KEY_BYTES or 0. */
unsigned tb710fu_hid_key_report(unsigned keys, uint8_t *report, size_t bytes);

/* Pack one absolute pointer report (button + 16-bit X/Y in 0..32767). */
unsigned tb710fu_hid_pointer_report(int down, uint16_t x, uint16_t y,
                                    uint8_t *report, size_t bytes);

/* Pack one active stylus report (Report ID 4 + 9-byte payload = 10 bytes). */
unsigned tb710fu_hid_pen_report(int in_range, int tip, int barrel1, int barrel2,
                                uint16_t x, uint16_t y, uint16_t pressure,
                                int8_t tilt_x, int8_t tilt_y,
                                uint8_t *report, size_t bytes);

/* Pack the one-byte keyboard LED output report (Num Lock, Caps Lock, Scroll
 * Lock, Compose, Kana in bits 0..4).  Returns TB710FU_HID_KEYBOARD_LED_BYTES
 * or 0. */
unsigned tb710fu_hid_keyboard_led_report(unsigned leds, uint8_t *report, size_t bytes);

void tb710fu_pogo_key_init(struct tb710fu_pogo_key_state *state);
void tb710fu_pogo_key_release_all(struct tb710fu_pogo_key_state *state);
void tb710fu_pogo_key_on_keypress(struct tb710fu_pogo_key_state *state,
                                  const uint8_t *payload, size_t bytes);
unsigned tb710fu_pogo_key_on_mmkey(struct tb710fu_pogo_key_state *state,
                                   const uint8_t *payload, size_t bytes);
unsigned tb710fu_pogo_key_build_report(const struct tb710fu_pogo_key_state *state,
                                        uint8_t *report, size_t bytes);

/* Minimal HID item interpreter used by the host tests: returns the total
 * number of Input-report bits the descriptor declares for `report_id`, or 0
 * when the descriptor is inconsistent. */
unsigned tb710fu_hid_report_bits(const uint8_t *descriptor, size_t bytes, unsigned report_id);

/* Same interpreter for Output (host-to-device) report bits, e.g. the keyboard
 * LED byte. */
unsigned tb710fu_hid_report_output_bits(const uint8_t *descriptor, size_t bytes, unsigned report_id);

/* Report the first relative Generic Desktop Wheel/Z field in the descriptor so
 * the tests can re-derive the scroll resolution macOS will compute. Returns 1
 * when such a field was found and `out` was filled in. */
int tb710fu_hid_scroll_axis(const uint8_t *descriptor, size_t bytes, unsigned report_id,
                            struct tb710fu_hid_scroll_axis *out);

#endif /* TB710FU_HID_H */
