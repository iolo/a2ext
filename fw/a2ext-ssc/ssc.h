#pragma once
// Register behavior adapted from Oliver Schmidt's board.c (see LICENSE).
#include "replies.h"

typedef struct {
    diag_replies_t replies;
    // Publish each queued byte's rate with the mailbox head. This preserves
    // ordering if the Apple changes speed before core 0 drains the queue.
    uint8_t tx_control[MAIL_SIZE];
    atomic_uint control;
    bool owned;
    uint8_t mask;
    volatile uint32_t missed, tx_drops;
} ssc_t;

enum { SSC_RX = 8, SSC_TX = 16 };

// ADTPro bootstrap and client rates. Preserve the original fast link
// for unimplemented selectors, including CHECKOUT's zero control byte.
static inline unsigned ssc_baud(uint8_t control) {
    switch (control & 15) {
        case 10: return 2400;
        case 14: return 9600;
        case 15: return 19200;
        default: return 115200;
    }
}

// Only the transport consumer calls this. Once the queue is empty, a
// control write alone must switch the receiver before any PC input.
static inline unsigned ssc_next_baud(const ssc_t *s, bool *pending) {
    unsigned tail = atomic_load_explicit(&from_apple.tail, memory_order_relaxed);
    *pending = atomic_load_explicit(&from_apple.head, memory_order_acquire) != tail;
    uint8_t control = *pending ? s->tx_control[tail % MAIL_SIZE]
                               : atomic_load_explicit(&s->control, memory_order_acquire);
    return ssc_baud(control);
}

static inline uint32_t reg_reply(uint8_t byte) {
    return ((uint32_t)byte << 24) | REG_READ;
}

static inline void ssc_reset(ssc_t *s) {
    s->owned = false;
    atomic_store_explicit(&s->control, 0, memory_order_release);
    s->mask = 0xff;
    uint32_t *r = s->replies.word;
    r[8] = r[10] = r[11] = reg_reply(0);
    r[9] = reg_reply(SSC_TX);
}

// Initialize once with zeroed storage. Unmapped entries stay zero.
static inline void ssc_init(ssc_t *s, const uint8_t rom[2048]) {
    uint32_t *r = s->replies.word;
    r[1] = reg_reply(0xee);
    r[2] = reg_reply(0x70);
    for (unsigned i = 0x100; i < 0x800; ++i)
        r[i] = ((uint32_t)rom[0x700 | (i & 255)] << 24) | SLOT_READ;
    for (unsigned i = 0x800; i < 0xfff; ++i)
        r[i] = ((uint32_t)rom[i & 0x7ff] << 24) | EXP_READ;
    ssc_reset(s);
}

// Snapshot data and status together for the next speculative read.
static inline void ssc_refresh(ssc_t *s) {
    unsigned t = atomic_load_explicit(&to_apple.tail, memory_order_relaxed);
    bool ready = atomic_load_explicit(&to_apple.head, memory_order_acquire) != t;
    unsigned status = (ready ? SSC_RX : 0) |
                      (mail_count(&from_apple) < MAIL_SIZE ? SSC_TX : 0);
    s->replies.word[8] = reg_reply(ready ? to_apple.data[t % MAIL_SIZE] & s->mask : 0);
    s->replies.word[9] = reg_reply(status);
}

// Called with qualified late controls (GPIO18..33) and drive report (bit 16).
static inline void ssc_finish(ssc_t *s, uint16_t addr, uint32_t sample) {
    bool read = sample & 1;
    bool drove = sample & (1u << 16);
    unsigned select = sample & 14;
    uint32_t *r = s->replies.word;
    if (addr == 0xcfff) {
        s->owned = false;
    } else if (addr >= 0xc100 && addr < 0xc800 && select == (SLOT_READ & 14)) {
        s->owned = true;
        if (read && !drove) ++s->missed;
    } else if (addr >= 0xc800 && addr < 0xcfff && s->owned && select == (EXP_READ & 14)) {
        if (read && !drove) ++s->missed;
    } else if (addr >= 0xc090 && addr < 0xc100 && select == (REG_READ & 14)) {
        unsigned reg = addr & 15;
        uint8_t data = sample >> 8;
        if (read) {
            if (!drove && r[reg]) ++s->missed;
            if (drove && reg == 8 && (r[9] >> 24 & SSC_RX)) {
                unsigned t = atomic_load_explicit(&to_apple.tail, memory_order_relaxed);
                atomic_store_explicit(&to_apple.tail, t + 1, memory_order_release);
            }
        } else switch (reg) {
            case 8: {
                unsigned head = atomic_load_explicit(&from_apple.head, memory_order_relaxed);
                if (head - atomic_load_explicit(&from_apple.tail, memory_order_acquire) >= MAIL_SIZE) {
                    ++s->tx_drops;
                    break;
                }
                s->tx_control[head % MAIL_SIZE] = r[11] >> 24;
                from_apple.data[head % MAIL_SIZE] = data & s->mask;
                atomic_store_explicit(&from_apple.head, head + 1, memory_order_release);
                break;
            }
            case 9: r[10] &= 0xe0ffffffu; break;
            case 10: r[10] = reg_reply(data); break;
            case 11:
                r[11] = reg_reply(data);
                atomic_store_explicit(&s->control, data, memory_order_release);
                s->mask = 0xffu >> ((data >> 5) & 3);
                break;
        }
    }
    ssc_refresh(s);
}

// Core 1 suspends queue access while core 0 discards both directions.
// Odd epochs hold reset. Even epochs resume after the flush is acknowledged.
extern atomic_uint ssc_epoch, ssc_ack;
extern atomic_bool ssc_fault;
extern ssc_t card;
void ssc_bus(void);

static inline void ssc_flush(void) {
    atomic_store(&to_apple.tail, atomic_load(&to_apple.head));
    atomic_store(&from_apple.tail, atomic_load(&from_apple.head));
}

static inline void ssc_echo(void) {
    uint8_t b;
    if (mail_count(&to_apple) < MAIL_SIZE && mail_read(&from_apple, &b, 1))
        mail_write(&to_apple, &b, 1);
}
