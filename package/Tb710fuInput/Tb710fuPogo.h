/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Original 3-pin Pogo Keyboard & Touchpad (QUP1_SE7 UART + owb_ppp).
 *
 * Hardware facts from TB710FU-Archlinux (deploy/pogo-pen/) & TB710FU-WOA (tb710pogo):
 *   - Power rails: PM8550B ldob1 (1.800 V, HPM) & ldob8 (3.296 V, HPM) via RPMh TCS 2
 *   - QUP1_SE7 (0x00A9C000), 921600 baud 8N1 half-duplex
 *   - GPIO62/63 = qup1_se7 (func 1, 2mA, bias-disable), GPIO81 = plug (0=attached, 1=detached, pull-up)
 *   - GPIO100 = tx-en (1=TX + 450 us delay, 0=RX, output low 2mA), GPIO137 = uart-wake (input, bias-disable)
 *   - owb_ppp framing: 7E 7E FF [seed] [scrambled...] [crc8] 7E
 */
#ifndef TB710FU_POGO_H
#define TB710FU_POGO_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "Tb710fuHid.h"

#define TB710FU_POGO_PPP_FLAG1          0x7Eu
#define TB710FU_POGO_PPP_FLAG2          0xFFu
#define TB710FU_POGO_PPP_ESC            0x7Du
#define TB710FU_POGO_PPP_FLAG1_ESC      0x5Eu
#define TB710FU_POGO_PPP_ESC_ESC        0x5Du

#define TB710FU_POGO_EVT_KEYPRESS       0x11u
#define TB710FU_POGO_EVT_MMKEY          0x12u
#define TB710FU_POGO_EVT_TOUCH          0x13u
#define TB710FU_POGO_EVT_KB_DISABLE_STS 0x14u
#define TB710FU_POGO_EVT_SYNC_UPLINK    0x16u
#define TB710FU_POGO_EVT_HOST_CMD_ECHO  0x6Au

/* RPMh cmd-db & APPS RSC DRV2 (SM8650) */
#define TB710FU_POGO_CMD_DB_BASE        UINT64_C(0x081C60000)
#define TB710FU_POGO_CMD_DB_BYTES       0x20000u
#define TB710FU_POGO_RSC_DRV2_BASE      UINT64_C(0x17A20000)
#define TB710FU_POGO_RSC_BYTES          0x10000u
#define TB710FU_POGO_CMD_DB_MAGIC       0x0C0330DBu

/* GCC GPLL0 & QUP1_SE7 */
#define TB710FU_GCC_GPLL0_MODE          0x00000u
#define TB710FU_GCC_GPLL0_VOTE          0x52020u
#define TB710FU_QUP_HW_VER_2_5          0x20050000u

/* Additional QUPv3 GENI UART register offsets (qcom_geni_serial.c / geni-se.h) */
#define TB710FU_GENI_UART_LOOPBACK_CFG  0x22Cu
#define TB710FU_GENI_UART_IO_MACRO_CTRL 0x240u
#define TB710FU_GENI_UART_TX_TRANS_CFG  0x25Cu
#define TB710FU_GENI_UART_TX_WORD_LEN   0x268u
#define TB710FU_GENI_UART_TX_STOP_LEN   0x26Cu
#define TB710FU_GENI_UART_TX_TRANS_LEN  0x270u
#define TB710FU_GENI_UART_RX_TRANS_CFG  0x280u
#define TB710FU_GENI_UART_RX_WORD_LEN   0x28Cu
#define TB710FU_GENI_UART_RX_STALE_CNT  0x294u
#define TB710FU_GENI_UART_TX_PARITY_CFG 0x2A4u
#define TB710FU_GENI_UART_RX_PARITY_CFG 0x2A8u
#define TB710FU_GENI_UART_MANUAL_RFR    0x2ACu
#define TB710FU_GENI_S_CMD0             0x630u
#define TB710FU_GENI_S_CMD_CTRL         0x634u

#define TB710FU_GENI_PROTO_UART         2u
#define TB710FU_GENI_PACK_4X8_LSB_CFG0  0x0004380Eu
#define TB710FU_GENI_PACK_4X8_LSB_CFG1  0x000C3E0Eu
#define TB710FU_GENI_UART_CTS_MASK      (1u << 1)
#define TB710FU_GENI_UART_START_TX      (1u << 27)
#define TB710FU_GENI_UART_START_READ    (1u << 27)
#define TB710FU_GENI_S_CMD_ABORT        (1u << 1)
#define TB710FU_GENI_S_CMD_DONE         (1u << 0)
#define TB710FU_GENI_S_CMD_ABORT_DONE   (1u << 5)
#define TB710FU_GENI_S_STATUS_ACTIVE    (1u << 12)
#define TB710FU_GENI_M_TX_ERR_BITS      0x3Eu
#define TB710FU_GENI_S_RX_ERR_BITS      0x2Eu

static const uint8_t kOwbKeyDict[64] = {
    0xB8, 0x02, 0xD9, 0x57, 0xC6, 0x48, 0xC2, 0x13, 0xD7, 0xA6, 0x30, 0xBF, 0x40, 0xD3, 0x07, 0xCE,
    0xC3, 0xAB, 0xFA, 0x51, 0x62, 0x18, 0xBD, 0x84, 0x7D, 0xCA, 0xE0, 0xCF, 0xF2, 0xAC, 0xBC, 0x12,
    0xF5, 0x14, 0xD0, 0x72, 0xDC, 0x1A, 0x50, 0x00, 0x00, 0x32, 0xD1, 0x7B, 0x33, 0xB6, 0x10, 0xDD,
    0x6A, 0x21, 0xEB, 0x7E, 0x52, 0x5B, 0x3D, 0x9F, 0x85, 0xCB, 0x1F, 0x66, 0x73, 0x96, 0xA1, 0x60,
};

struct tb710fu_pogo_state {
    Region se7;
    Region txPin;
    Region rxPin;
    Region plugPin;
    Region txEnPin;
    Region wakePin;
    Region rsc;
    uint32_t ldob1Addr;
    uint32_t ldob8Addr;
    bool railsVoted;
    bool mapped;
    bool uartReady;
    bool attached;
    bool txActive;
    uint32_t txSeq;
    uint8_t parseState;
    uint8_t rxRaw[256];
    size_t rxRawLen;
    bool tpDisabled;
    struct tb710fu_pogo_key_state keys;
    uint8_t lastKbReport[TB710FU_HID_KEYBOARD_BYTES];
    int8_t trackId;
    bool touchHavePrev;
    int32_t touchPrevX;
    int32_t touchPrevY;
    int32_t accX;
    int32_t accY;
    uint8_t btnRaw;
    uint8_t btnRawCount;
    uint8_t btnCommitted;
    bool physClickIsRight;
    uint8_t prevTouchButtons;
    uint8_t prevActiveCount;
    uint8_t tapMaxFingers;
    bool tapMoved;
    bool tapPhysClicked;
    int32_t tapStartX;
    int32_t tapStartY;
    uint64_t tapStartNs;
    uint8_t tapPendingBtn;
    uint64_t tapReleaseNs;
    uint32_t rxFrames;
    uint32_t rxErrors;
    uint32_t txFrames;
    uint32_t echoFrames;
};

static inline uint32_t pogo_cmd_db_lookup(const uint8_t *db, size_t bytes, const char *name)
{
    auto le16 = [](const uint8_t *p) -> uint16_t {
        return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
    };
    auto le32 = [&](const uint8_t *p) -> uint32_t {
        return (uint32_t)le16(p) | ((uint32_t)le16(p + 2) << 16);
    };
    if (!db || bytes < 144u || le32(db + 4u) != TB710FU_POGO_CMD_DB_MAGIC) return 0u;
    uint8_t id[8] = {};
    for (unsigned i = 0; i < 8u && name[i]; ++i) id[i] = (uint8_t)name[i];
    for (unsigned s = 0; s < 8u; ++s) {
        const uint8_t *slave = db + 8u + 16u * s;
        if (!le16(slave)) break;
        const size_t headers = 144u + le16(slave + 2u);
        const size_t count = le16(slave + 6u);
        if (headers > bytes || count * 24u > bytes - headers) return 0u;
        for (size_t e = 0; e < count; ++e) {
            const uint8_t *ent = db + headers + 24u * e;
            if (memcmp(ent, id, 8u) == 0) return le32(ent + 16u);
        }
    }
    return 0u;
}

static inline bool pogo_vote_vrm_rails(struct tb710fu_pogo_state *st)
{
    if (!st || !st->rsc.va || !st->ldob1Addr || !st->ldob8Addr) return false;
    IOLock *lock = tb710fu_rpmh_tcs2_lock ? tb710fu_rpmh_tcs2_lock() : nullptr;
    if (!lock) return false;
    IOLockLock(lock);

    const uint32_t drvId = rd32(st->rsc, 0u);
    const bool v3 = ((drvId >> 16) & 0xFFu) >= 3u;
    const uint32_t tcsStride = 672u;
    const uint32_t waitOff = v3 ? 0x20u : 0x10u;
    const uint32_t ctrlOff = v3 ? 0x24u : 0x14u;
    const uint32_t enOff   = v3 ? 0x2Cu : 0x1Cu;
    const uint32_t msgOff  = v3 ? 0x34u : 0x30u;
    const uint32_t addrOff = v3 ? 0x38u : 0x34u;
    const uint32_t dataOff = v3 ? 0x3Cu : 0x38u;
    const uint32_t base    = tcsStride * 2u;

    const uintptr_t irqReg = st->rsc.va + 0xD00u;
    const uint32_t prevIrq = tb710fu_rpmh_irq_update
        ? tb710fu_rpmh_irq_update(irqReg, 1u << 2, 1u << 2)
        : UINT32_MAX;
    if (prevIrq == UINT32_MAX) {
        IOLockUnlock(lock);
        return false;
    }

    auto issue = [&](uint32_t addr, uint32_t val) {
        wr32(st->rsc, 0xD00u + base + ctrlOff, 0u);
        wr32(st->rsc, 0xD00u + 0x08u, 1u << 2);
        wr32(st->rsc, 0xD00u + base + msgOff, 8u | (1u << 8) | (1u << 16));
        wr32(st->rsc, 0xD00u + base + addrOff, addr);
        wr32(st->rsc, 0xD00u + base + dataOff, val);
        wr32(st->rsc, 0xD00u + base + waitOff, 1u);
        wr32(st->rsc, 0xD00u + base + enOff, 1u);
        wr32(st->rsc, 0xD00u + base + ctrlOff, 1u << 16);
        wr32(st->rsc, 0xD00u + base + ctrlOff, (1u << 16) | (1u << 24));
        IODelay(2000u);
        wr32(st->rsc, 0xD00u + 0x08u, 1u << 2);
        wr32(st->rsc, 0xD00u + base + ctrlOff, 0u);
        wr32(st->rsc, 0xD00u + base + enOff, 0u);
    };

    /* PM8550B ldob1 (1.800 V, HPM) & ldob8 (3.296 V, HPM) */
    issue(st->ldob1Addr + 8u, 7u);
    issue(st->ldob1Addr + 0u, 1800u);
    issue(st->ldob1Addr + 4u, 1u);
    issue(st->ldob8Addr + 8u, 7u);
    issue(st->ldob8Addr + 0u, 3296u);
    issue(st->ldob8Addr + 4u, 1u);

    (void)tb710fu_rpmh_irq_update(irqReg, 1u << 2, prevIrq & (1u << 2));
    IOLockUnlock(lock);
    st->railsVoted = true;
    return true;
}

static inline bool pogo_init_rails(struct tb710fu_pogo_state *st)
{
    Region cmdDb{};
    if (!map_region(TB710FU_POGO_CMD_DB_BASE, TB710FU_POGO_CMD_DB_BYTES, cmdDb) ||
        !map_region(TB710FU_POGO_RSC_DRV2_BASE, TB710FU_POGO_RSC_BYTES, st->rsc)) {
        if (cmdDb.keep) cmdDb.keep->release();
        TB710FU_LOG("pogo: rpmh cmd-db/rsc map failed\n");
        return false;
    }
    uint8_t *db = (uint8_t *)IOMallocData(TB710FU_POGO_CMD_DB_BYTES);
    if (!db) {
        cmdDb.keep->release();
        return false;
    }
    for (unsigned off = 0u; off < TB710FU_POGO_CMD_DB_BYTES; off += 4u) {
        const uint32_t w = rd32(cmdDb, off);
        db[off + 0u] = (uint8_t)(w & 0xFFu);
        db[off + 1u] = (uint8_t)((w >> 8) & 0xFFu);
        db[off + 2u] = (uint8_t)((w >> 16) & 0xFFu);
        db[off + 3u] = (uint8_t)((w >> 24) & 0xFFu);
    }
    cmdDb.keep->release();

    st->ldob1Addr = pogo_cmd_db_lookup(db, TB710FU_POGO_CMD_DB_BYTES, "ldob1");
    if (!st->ldob1Addr) st->ldob1Addr = pogo_cmd_db_lookup(db, TB710FU_POGO_CMD_DB_BYTES, "ldo1b");
    st->ldob8Addr = pogo_cmd_db_lookup(db, TB710FU_POGO_CMD_DB_BYTES, "ldob8");
    if (!st->ldob8Addr) st->ldob8Addr = pogo_cmd_db_lookup(db, TB710FU_POGO_CMD_DB_BYTES, "ldo8b");
    IOFreeData(db, TB710FU_POGO_CMD_DB_BYTES);

    const bool ok = pogo_vote_vrm_rails(st);
    TB710FU_LOG("pogo: rails ldob1=0x%x ldob8=0x%x voted=%u\n",
                st->ldob1Addr, st->ldob8Addr, ok ? 1u : 0u);
    return ok;
}

static inline void pogo_txen_set(struct tb710fu_pogo_state *st, bool tx)
{
    if (st->txEnPin.va == 0u) return;
    uint32_t io = rd32(st->txEnPin, 0x0004u);
    if (tx) io |= 2u;
    else    io &= ~2u;
    wr32(st->txEnPin, 0x0004u, io);
}

static inline void pogo_se_abort_rx(struct tb710fu_pogo_state *st)
{
    wr32(st->se7, TB710FU_GENI_S_CMD_CTRL, TB710FU_GENI_S_CMD_ABORT);
    for (unsigned i = 0u; i < 20000u; ++i) {
        if ((rd32(st->se7, TB710FU_GENI_S_CMD_CTRL) & TB710FU_GENI_S_CMD_ABORT) == 0u) break;
        IODelay(1);
    }
    wr32(st->se7, TB710FU_GENI_S_IRQ_CLEAR, TB710FU_GENI_S_CMD_DONE | TB710FU_GENI_S_CMD_ABORT_DONE);
    wr32(st->se7, TB710FU_GENI_FORCE_DEFAULT, TB710FU_GENI_FORCE_DEFAULT_BIT);
    wr32(st->se7, TB710FU_GENI_S_IRQ_CLEAR, 0xFFFFFFFFu);
    wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, 0xFFFFFFFFu);
}

static inline void pogo_se_abort_tx(struct tb710fu_pogo_state *st)
{
    wr32(st->se7, TB710FU_GENI_M_CMD_CTRL, TB710FU_GENI_M_CMD_ABORT);
    for (unsigned i = 0u; i < 20000u; ++i) {
        if ((rd32(st->se7, TB710FU_GENI_M_CMD_CTRL) & TB710FU_GENI_M_CMD_ABORT) == 0u) break;
        IODelay(1);
    }
    wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, TB710FU_GENI_M_CMD_DONE | TB710FU_GENI_M_CMD_ABORT_DONE);
    wr32(st->se7, TB710FU_GENI_FORCE_DEFAULT, TB710FU_GENI_FORCE_DEFAULT_BIT);
    wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, 0xFFFFFFFFu);
    wr32(st->se7, TB710FU_GENI_S_IRQ_CLEAR, 0xFFFFFFFFu);
}

static inline void pogo_se_arm_rx(struct tb710fu_pogo_state *st)
{
    uint32_t sCmd = rd32(st->se7, TB710FU_GENI_S_CMD0);
    sCmd &= ~(0x1Fu << 27);
    sCmd |= TB710FU_GENI_UART_START_READ;
    wr32(st->se7, TB710FU_GENI_S_CMD0, sCmd);
}

static inline size_t pogo_ppp_encode(const uint8_t *payload, size_t len, uint8_t seed,
                                     uint8_t *out, size_t outCap)
{
    if (!payload || !out || len == 0u || len > 128u || outCap < (len * 2u + 8u)) return 0u;
    size_t pos = 0u;
    uint8_t crc = 0u;
    out[pos++] = TB710FU_POGO_PPP_FLAG1;
    out[pos++] = TB710FU_POGO_PPP_FLAG1;
    out[pos++] = TB710FU_POGO_PPP_FLAG2;

    auto emit_esc = [&](uint8_t b) {
        if (b == TB710FU_POGO_PPP_FLAG1) {
            out[pos++] = TB710FU_POGO_PPP_ESC;
            out[pos++] = TB710FU_POGO_PPP_FLAG1_ESC;
            crc = (uint8_t)(crc + TB710FU_POGO_PPP_ESC + TB710FU_POGO_PPP_FLAG1_ESC);
        } else if (b == TB710FU_POGO_PPP_ESC) {
            out[pos++] = TB710FU_POGO_PPP_ESC;
            out[pos++] = TB710FU_POGO_PPP_ESC_ESC;
            crc = (uint8_t)(crc + TB710FU_POGO_PPP_ESC + TB710FU_POGO_PPP_ESC_ESC);
        } else {
            out[pos++] = b;
            crc = (uint8_t)(crc + b);
        }
    };

    seed &= 0x7Fu;
    emit_esc(seed);
    for (size_t i = 0u; i < len; ++i) {
        emit_esc((uint8_t)(payload[i] ^ kOwbKeyDict[(seed + i) & 63u]));
    }
    if (crc == TB710FU_POGO_PPP_FLAG1) {
        out[pos++] = TB710FU_POGO_PPP_ESC;
        out[pos++] = TB710FU_POGO_PPP_FLAG1_ESC;
    } else if (crc == TB710FU_POGO_PPP_ESC) {
        out[pos++] = TB710FU_POGO_PPP_ESC;
        out[pos++] = TB710FU_POGO_PPP_ESC_ESC;
    } else {
        out[pos++] = crc;
    }
    out[pos++] = TB710FU_POGO_PPP_FLAG1;
    return pos;
}

static inline int pogo_ppp_decode_frame(const uint8_t *frame, size_t len,
                                        uint8_t *outPayload, size_t outCap)
{
    if (!frame || !outPayload || len <= 4u) return -1;
    size_t head = 0u;
    while (head + 4u < len) {
        if (frame[head] == TB710FU_POGO_PPP_FLAG1 && frame[head + 1u] == TB710FU_POGO_PPP_FLAG2)
            break;
        ++head;
    }
    if (head + 4u >= len) return -1;
    head += 2u;

    size_t endFlag = head;
    while (endFlag < len && frame[endFlag] != TB710FU_POGO_PPP_FLAG1) ++endFlag;
    if (endFlag >= len || endFlag <= head + 1u) return -1;

    uint8_t crcCal = 0u;
    size_t tail = 0u;
    if (frame[endFlag - 1u] == TB710FU_POGO_PPP_ESC) return -1;
    if (endFlag >= head + 2u && frame[endFlag - 2u] == TB710FU_POGO_PPP_ESC) {
        if (frame[endFlag - 1u] == TB710FU_POGO_PPP_FLAG1_ESC) crcCal = TB710FU_POGO_PPP_FLAG1;
        else if (frame[endFlag - 1u] == TB710FU_POGO_PPP_ESC_ESC) crcCal = TB710FU_POGO_PPP_ESC;
        else return -1;
        tail = endFlag - 2u;
    } else {
        crcCal = frame[endFlag - 1u];
        tail = endFlag - 1u;
    }
    if (tail <= head) return -1;

    uint8_t raw[160];
    size_t rawLen = 0u;
    uint8_t crcSum = 0u;
    for (size_t i = head; i < tail;) {
        if (rawLen >= sizeof(raw)) return -1;
        if (frame[i] == TB710FU_POGO_PPP_ESC) {
            if (i + 1u >= tail) return -1;
            if (frame[i + 1u] == TB710FU_POGO_PPP_FLAG1_ESC) {
                raw[rawLen++] = TB710FU_POGO_PPP_FLAG1;
                crcSum = (uint8_t)(crcSum + TB710FU_POGO_PPP_ESC + TB710FU_POGO_PPP_FLAG1_ESC);
            } else if (frame[i + 1u] == TB710FU_POGO_PPP_ESC_ESC) {
                raw[rawLen++] = TB710FU_POGO_PPP_ESC;
                crcSum = (uint8_t)(crcSum + TB710FU_POGO_PPP_ESC + TB710FU_POGO_PPP_ESC_ESC);
            } else {
                return -1;
            }
            i += 2u;
        } else {
            crcSum = (uint8_t)(crcSum + frame[i]);
            raw[rawLen++] = frame[i++];
        }
    }
    if (crcSum != crcCal || rawLen < 2u || (rawLen - 1u) > outCap) return -1;

    const uint8_t seed = raw[0];
    const size_t payLen = rawLen - 1u;
    for (size_t i = 0u; i < payLen; ++i) {
        outPayload[i] = (uint8_t)(raw[1u + i] ^ kOwbKeyDict[(seed + i) & 63u]);
    }
    return (int)payLen;
}

static inline bool pogo_uart_vote_and_config_clocks(uint32_t *outHwVer, uint32_t *outOversampling)
{
    Region gcc{}, wrap1{};
    if (!map_region(TB710FU_GCC_BASE, 0x60000u, gcc) ||
        !map_region(TB710FU_QUP_WRAP1_BASE, TB710FU_QUP_WRAP1_BYTES, wrap1)) {
        if (gcc.keep) gcc.keep->release();
        return false;
    }

    wr32(gcc, TB710FU_GCC_GPLL0_VOTE, rd32(gcc, TB710FU_GCC_GPLL0_VOTE) | 1u);
    for (unsigned i = 0u; i < 20000u; ++i) {
        if ((rd32(gcc, TB710FU_GCC_GPLL0_MODE) & 0xC0000000u) == 0xC0000000u) break;
        IODelay(1);
    }

    (void)tb710fu_qup1_vote_update(TB710FU_GCC_WRAP1_COMMON, TB710FU_GCC_WRAP1_COMMON);
    wr32(gcc, 0x52010u, rd32(gcc, 0x52010u) | TB710FU_GCC_SE7_VOTE_MASK);

    const uint32_t hwver = rd32(wrap1, TB710FU_QUP_HW_VER);
    const uint32_t oversampling = (hwver >= TB710FU_QUP_HW_VER_2_5) ? 16u : 32u;
    if (outHwVer) *outHwVer = hwver;
    if (outOversampling) *outOversampling = oversampling;

    const uint32_t cmd = TB710FU_GCC_SE7_RCG_CMD;
    wr32(gcc, cmd + 0x08u, oversampling == 16u ? 0x0300u : 0x0600u);
    wr32(gcc, cmd + 0x0Cu, oversampling == 16u ? 0xC5F6u : 0xC8F6u);
    wr32(gcc, cmd + 0x10u, 0xC2F6u);
    wr32(gcc, cmd + 0x04u, 0x2601u);
    wr32(gcc, cmd, rd32(gcc, cmd) | 1u);
    for (unsigned i = 0u; i < 20000u; ++i) {
        if ((rd32(gcc, cmd) & 1u) == 0u) break;
        IODelay(1);
    }

    bool running = false;
    for (unsigned retry = 0u; retry < 25u; ++retry) {
        const uint32_t cbcr = rd32(gcc, TB710FU_GCC_SE7_CBCR);
        if (cbcr != UINT32_MAX && (cbcr & TB710FU_GCC_BRANCH_OFF) == 0u) {
            running = true;
            break;
        }
        IOSleep(1);
    }
    wrap1.keep->release();
    gcc.keep->release();
    return running;
}

static inline bool pogo_uart_init_hw(struct tb710fu_pogo_state *st)
{
    uint32_t hwver = 0u, oversampling = 16u;
    if (!pogo_uart_vote_and_config_clocks(&hwver, &oversampling)) {
        TB710FU_LOG("pogo: SE7 clock did not start; Pogo UART disabled\n");
        return false;
    }
    if (!map_region(TB710FU_SE7_BASE, TB710FU_SE7_BYTES, st->se7)) {
        TB710FU_LOG("pogo: SE7 MMIO did not map\n");
        return false;
    }

    const uint32_t fwRev = rd32(st->se7, TB710FU_GENI_FW_REVISION_RO);
    const uint32_t proto = (fwRev >> TB710FU_GENI_FW_PROTO_SHIFT) & 0xFFu;
    if (proto != TB710FU_GENI_PROTO_UART) {
        TB710FU_LOG("pogo: SE7 proto=%u (expected UART=2); Pogo UART disabled\n", proto);
        return false;
    }

    pogo_se_abort_rx(st);
    pogo_se_abort_tx(st);

    wr32(st->se7, TB710FU_GENI_GSI_EVENT_EN, 0u);
    wr32(st->se7, TB710FU_GENI_IRQ_EN, 0u);
    wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, 0xFFFFFFFFu);
    wr32(st->se7, TB710FU_GENI_S_IRQ_CLEAR, 0xFFFFFFFFu);
    wr32(st->se7, TB710FU_GENI_CGC_CTRL, rd32(st->se7, TB710FU_GENI_CGC_CTRL) | 0x7Fu);
    wr32(st->se7, TB710FU_GENI_DMA_GENERAL_CFG, rd32(st->se7, TB710FU_GENI_DMA_GENERAL_CFG) | 0x0Fu);
    wr32(st->se7, TB710FU_GENI_OUTPUT_CTRL, 0x7Fu);
    wr32(st->se7, TB710FU_GENI_FORCE_DEFAULT, TB710FU_GENI_FORCE_DEFAULT_BIT);
    wr32(st->se7, TB710FU_GENI_DMA_MODE_EN, 0u);
    wr32(st->se7, TB710FU_GENI_CLK_SEL, 0u);

    wr32(st->se7, TB710FU_GENI_TX_PACKING_CFG0, TB710FU_GENI_PACK_4X8_LSB_CFG0);
    wr32(st->se7, TB710FU_GENI_TX_PACKING_CFG1, TB710FU_GENI_PACK_4X8_LSB_CFG1);
    wr32(st->se7, TB710FU_GENI_RX_PACKING_CFG0, TB710FU_GENI_PACK_4X8_LSB_CFG0);
    wr32(st->se7, TB710FU_GENI_RX_PACKING_CFG1, TB710FU_GENI_PACK_4X8_LSB_CFG1);
    wr32(st->se7, TB710FU_GENI_BYTE_GRAN, 0u);

    wr32(st->se7, TB710FU_GENI_UART_MANUAL_RFR, 0u);
    wr32(st->se7, TB710FU_GENI_UART_LOOPBACK_CFG, 0u);
    wr32(st->se7, TB710FU_GENI_UART_TX_TRANS_CFG, TB710FU_GENI_UART_CTS_MASK);
    wr32(st->se7, TB710FU_GENI_UART_RX_TRANS_CFG, 0u);
    wr32(st->se7, TB710FU_GENI_UART_TX_PARITY_CFG, 0u);
    wr32(st->se7, TB710FU_GENI_UART_RX_PARITY_CFG, 0u);
    wr32(st->se7, TB710FU_GENI_UART_TX_WORD_LEN, 8u);
    wr32(st->se7, TB710FU_GENI_UART_RX_WORD_LEN, 8u);
    wr32(st->se7, TB710FU_GENI_UART_TX_STOP_LEN, 0u);
    wr32(st->se7, TB710FU_GENI_UART_RX_STALE_CNT, 160u);

    wr32(st->se7, TB710FU_GENI_SER_M_CLK_CFG, (1u << 4) | 1u);
    wr32(st->se7, TB710FU_GENI_SER_S_CLK_CFG, (1u << 4) | 1u);
    wr32(st->se7, TB710FU_GENI_RX_WATERMARK, 2u);
    wr32(st->se7, TB710FU_GENI_TX_WATERMARK, 2u);
    wr32(st->se7, TB710FU_GENI_RX_RFR_WATERMARK, 8u);
    wr32(st->se7, TB710FU_GENI_M_IRQ_EN, 0x4C00003Fu);
    wr32(st->se7, TB710FU_GENI_S_IRQ_EN, 0x0C00003Fu);

    const uint32_t words = rd32(st->se7, TB710FU_GENI_RX_FIFO_STATUS) & TB710FU_GENI_RX_WC_MASK;
    for (uint32_t i = 0u; i < words && i < 256u; ++i) (void)rd32(st->se7, TB710FU_GENI_RX_FIFO);
    wr32(st->se7, TB710FU_GENI_S_IRQ_CLEAR, 0xFFFFFFFFu);
    wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, 0xFFFFFFFFu);

    pogo_se_arm_rx(st);
    st->uartReady = true;
    TB710FU_LOG("pogo: SE7 UART 921600 ready (fw=0x%08x hwver=0x%08x os=%u)\n",
                fwRev, hwver, oversampling);
    return true;
}

static inline bool pogo_uart_write_raw(struct tb710fu_pogo_state *st, const uint8_t *data, size_t len)
{
    if (!st->uartReady || !data || len == 0u) return false;
    pogo_txen_set(st, true);
    IODelay(450);

    bool ok = true;
    for (size_t i = 0u; i < len; ++i) {
        uint32_t status = 0u;
        wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, 0xFFFFFFFFu);
        wr32(st->se7, TB710FU_GENI_UART_TX_TRANS_LEN, 1u);
        wr32(st->se7, TB710FU_GENI_M_CMD0, TB710FU_GENI_UART_START_TX);

        for (unsigned spin = 0u; spin < 10000u; ++spin) {
            status = rd32(st->se7, TB710FU_GENI_M_IRQ_STATUS);
            if ((status & TB710FU_GENI_M_TX_FIFO_WATERMARK) != 0u) break;
            IODelay(10);
        }
        if ((status & TB710FU_GENI_M_TX_FIFO_WATERMARK) == 0u) {
            pogo_se_abort_tx(st);
            ok = false;
            break;
        }
        wr32(st->se7, TB710FU_GENI_TX_FIFO, (uint32_t)data[i]);
        wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, TB710FU_GENI_M_TX_FIFO_WATERMARK);

        for (unsigned spin = 0u; spin < 10000u; ++spin) {
            status = rd32(st->se7, TB710FU_GENI_M_IRQ_STATUS);
            if ((status & (TB710FU_GENI_M_CMD_DONE | TB710FU_GENI_M_TX_ERR_BITS)) != 0u) break;
            IODelay(10);
        }
        wr32(st->se7, TB710FU_GENI_M_IRQ_CLEAR, status);
        if ((status & TB710FU_GENI_M_CMD_DONE) == 0u) {
            pogo_se_abort_tx(st);
            ok = false;
            break;
        }
    }
    IODelay((unsigned)(len * 11u + 500u));
    pogo_txen_set(st, false);
    return ok;
}

static inline size_t pogo_uart_read_bytes(struct tb710fu_pogo_state *st, uint8_t *buf, size_t cap)
{
    if (!st->uartReady || !buf || cap == 0u) return 0u;
    const uint32_t status = rd32(st->se7, TB710FU_GENI_RX_FIFO_STATUS);
    const uint32_t wc = status & TB710FU_GENI_RX_WC_MASK;
    if (wc == 0u) {
        if ((rd32(st->se7, TB710FU_GENI_STATUS) & TB710FU_GENI_S_STATUS_ACTIVE) == 0u) {
            pogo_se_arm_rx(st);
        }
        return 0u;
    }

    uint32_t total = wc * 4u;
    if ((status & TB710FU_GENI_RX_LAST) != 0u) {
        uint32_t lastValid = (status >> TB710FU_GENI_RX_LAST_VALID_SHIFT) & TB710FU_GENI_RX_LAST_VALID_MASK;
        if (lastValid == 0u) lastValid = 4u;
        total = (wc - 1u) * 4u + lastValid;
    }

    size_t got = 0u;
    for (uint32_t w = 0u; w < wc; ++w) {
        const uint32_t word = rd32(st->se7, TB710FU_GENI_RX_FIFO);
        for (uint32_t b = 0u; b < 4u; ++b) {
            if (got >= total) break;
            if (got < cap) buf[got] = (uint8_t)((word >> (8u * b)) & 0xFFu);
            ++got;
        }
    }
    if (got > cap) got = cap;

    /* If a stale/last-byte boundary ended the RX command while bytes were still
     * in FIFO, re-arm immediately after draining instead of waiting for a
     * future poll that happens to see wc==0 (which leaves RX stopped and lets
     * incoming touch frames overrun the FIFO under CPU load). */
    if ((rd32(st->se7, TB710FU_GENI_STATUS) & TB710FU_GENI_S_STATUS_ACTIVE) == 0u) {
        pogo_se_arm_rx(st);
    }
    const uint32_t sIrq = rd32(st->se7, TB710FU_GENI_S_IRQ_STATUS);
    if (sIrq != 0u) wr32(st->se7, TB710FU_GENI_S_IRQ_CLEAR, sIrq);
    if ((sIrq & TB710FU_GENI_S_RX_ERR_BITS) != 0u) {
        ++st->rxErrors;
        pogo_se_abort_rx(st);
        pogo_se_arm_rx(st);
    }
    return got;
}

static inline bool pogo_send_cmd(struct tb710fu_pogo_state *st, const uint8_t *cmd, size_t len)
{
    uint8_t enc[48];
    const size_t encLen = pogo_ppp_encode(cmd, len, (uint8_t)((++st->txSeq) & 0x7Fu), enc, sizeof(enc));
    if (encLen > 0u && pogo_uart_write_raw(st, enc, encLen)) {
        ++st->txFrames;
        return true;
    }
    return false;
}

static inline bool pogo_send_enable_seq(struct tb710fu_pogo_state *st, bool withWake)
{
    static const uint8_t wake[4]         = { 0x7Eu, 0x7Eu, 0x7Eu, 0x7Eu };
    static const uint8_t powerOn[5]      = { 0x6Au, 0x03u, 0x36u, 0x01u, 0x00u };
    static const uint8_t touchOn[5]      = { 0x6Au, 0x03u, 0x21u, 0x01u, 0x01u };
    static const uint8_t autoSleepOff[6] = { 0x6Au, 0x04u, 0x33u, 0x02u, 0x00u, 0x00u };
    bool ok = true;
    if (withWake) {
        if (!pogo_uart_write_raw(st, wake, sizeof(wake))) ok = false;
        IOSleep(20);
    }
    if (!pogo_send_cmd(st, powerOn, sizeof(powerOn))) ok = false;
    IOSleep(5);
    if (!pogo_send_cmd(st, touchOn, sizeof(touchOn))) ok = false;
    IOSleep(5);
    if (!pogo_send_cmd(st, autoSleepOff, sizeof(autoSleepOff))) ok = false;
    return ok;
}

static inline bool pogo_init(struct tb710fu_pogo_state *st)
{
    memset(st, 0, sizeof(*st));
    st->trackId = -1;
    if (!map_region(TB710FU_TLMM_BASE + (uint64_t)TB710FU_GPIO_POGO_TX * TB710FU_TLMM_GPIO_STRIDE,
                    TB710FU_TLMM_GPIO_STRIDE, st->txPin) ||
        !map_region(TB710FU_TLMM_BASE + (uint64_t)TB710FU_GPIO_POGO_RX * TB710FU_TLMM_GPIO_STRIDE,
                    TB710FU_TLMM_GPIO_STRIDE, st->rxPin) ||
        !map_region(TB710FU_TLMM_BASE + (uint64_t)TB710FU_GPIO_POGO_PLUG * TB710FU_TLMM_GPIO_STRIDE,
                    TB710FU_TLMM_GPIO_STRIDE, st->plugPin) ||
        !map_region(TB710FU_TLMM_BASE + (uint64_t)TB710FU_GPIO_POGO_TX_EN * TB710FU_TLMM_GPIO_STRIDE,
                    TB710FU_TLMM_GPIO_STRIDE, st->txEnPin) ||
        !map_region(TB710FU_TLMM_BASE + (uint64_t)TB710FU_GPIO_POGO_WAKE * TB710FU_TLMM_GPIO_STRIDE,
                    TB710FU_TLMM_GPIO_STRIDE, st->wakePin)) {
        TB710FU_LOG("pogo: TLMM GPIOs did not map\n");
        return false;
    }

    auto cfgPin = [](const Region &r, uint32_t bits) {
        uint32_t ctl = rd32(r, 0x0000u);
        ctl &= ~((0xFu << 2) | (0x7u << 6) | 0x3u | (1u << 9));
        wr32(r, 0x0000u, ctl | bits);
    };
    cfgPin(st->txPin, TB710FU_FUNC_QUP1_SE7 << TB710FU_TLMM_MUX_SHIFT);
    cfgPin(st->rxPin, TB710FU_FUNC_QUP1_SE7 << TB710FU_TLMM_MUX_SHIFT);
    cfgPin(st->plugPin, 3u);
    cfgPin(st->wakePin, 0u);
    wr32(st->txEnPin, 0x0004u, rd32(st->txEnPin, 0x0004u) & ~2u);
    cfgPin(st->txEnPin, 1u << 9);

    st->mapped = true;
    st->attached = (rd32(st->plugPin, 0x0004u) & 1u) == 0u;
    (void)pogo_init_rails(st);
    IOSleep(50);
    (void)pogo_uart_init_hw(st);
    TB710FU_LOG("pogo: GPIO81 initial=%s uart=%u rails=%u\n",
                st->attached ? "attached" : "detached",
                st->uartReady ? 1u : 0u, st->railsVoted ? 1u : 0u);
    return true;
}

#endif /* TB710FU_POGO_H */
