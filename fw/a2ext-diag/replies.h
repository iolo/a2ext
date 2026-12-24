#pragma once
#include "bus.h"
#include "mailbox.h"

// Core 1 only. Prepack the data byte and the PIO select check before PHI0.
// Entries 0..15 are aliases for the slot-local device registers. Real
// $C000..$C08F accesses must never generate a candidate.
typedef struct {
    uint32_t word[4096];
} diag_replies_t;

enum { RX_READY = 0x40, TX_READY = 0x80 };

static inline void prepare_rom(diag_replies_t *r, const uint8_t rom[4096]) {
    for (unsigned i=0; i<16; ++i) r->word[i] = 0;
    r->word[0xfff] = 0;
    for (unsigned i=0x100; i<0xfff; ++i)
        r->word[i] = ((uint32_t)rom[i] << 24) | (i < 0x800 ? SLOT_READ : EXP_READ);
}

static inline uint32_t early_reply(const diag_replies_t *r, uint32_t pins, bool owned) {
    const uint32_t want = (1u << A2EXT_GPIO_RES_N) | (1u << A2EXT_GPIO_PHI0) |
                          (1u << A2EXT_GPIO_RWB) | (0xc000u << A2EXT_GPIO_ADDR_BASE);
    if ((pins & (want | (0xf000u << A2EXT_GPIO_ADDR_BASE))) != want) return 0;
    unsigned i = (pins >> A2EXT_GPIO_ADDR_BASE) & 4095;
    // Only register accesses need alias decoding. Keep the slot fetch
    // path straight through to the packed table load.
    if (__builtin_expect(i < 0x100, 0)) return i < 0x90 ? 0 : r->word[i & 15];
    if (i >= 0x800 && !owned) return 0;
    return r->word[i];
}

// Snapshot the head byte without consuming it. A byte published while an
// empty read was in flight cannot be retired by that read.
static inline void prepare_mail(diag_replies_t *r, bool consumed) {
    unsigned t = atomic_load_explicit(&to_apple.tail, memory_order_relaxed);
    if (consumed && (r->word[1] & ((uint32_t)RX_READY << 24)))
        atomic_store_explicit(&to_apple.tail, ++t, memory_order_release);
    bool ready = atomic_load_explicit(&to_apple.head, memory_order_acquire) != t;
    unsigned status = (ready ? RX_READY : 0) | (mail_count(&from_apple) < MAIL_SIZE ? TX_READY : 0);
    unsigned data = ready ? to_apple.data[t % MAIL_SIZE] : 0;
    r->word[0] = REG_READ | (data << 24);
    r->word[1] = REG_READ | (status << 24);
}

// The console can only add input or free output space. In the common idle
// case avoid rebuilding both register replies on every instruction fetch.
static inline void refresh_mail(diag_replies_t *r) {
    unsigned status = r->word[1] >> 24;
    if ((!(status & RX_READY) && mail_count(&to_apple)) ||
        (!(status & TX_READY) && mail_count(&from_apple) < MAIL_SIZE))
        prepare_mail(r, false);
}
