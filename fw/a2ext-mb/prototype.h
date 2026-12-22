#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "a2ext_pins.h"
#include "via6522.h"

enum {
    MB_BCK = A2EXT_GPIO_MB_BCK, MB_LCK = A2EXT_GPIO_MB_LCK,
    MB_DIN = A2EXT_GPIO_MB_DIN, MB_VIN_SENSE = A2EXT_GPIO_MB_VIN_SENSE,
    MB_AUDIO_FRAMES = 64
};

// A4 is ignored by the VIA decoder. A7 selects the chip.
static inline bool mb_via_window(uint8_t offset) {
    return (offset & 0x60u) == 0;
}

// T263_A probes the slot page in steps of $10.
// Writes select speech by A6 alone. Keep the existing read window.
static inline bool mb_speech_window(uint8_t offset, bool read) {
    if (!read) return (offset & 0x40u) != 0;
    return (offset & 0xc0u) == 0x40u;
}

static inline bool mb_acknowledges_via(uint8_t offset) {
    // SSI263 supplies the data, but reads of the mirrored low counters
    // also acknowledge VIA A. Only apply this on a completed read cycle.
    unsigned reg = offset & 15;
    return mb_via_window(offset) ||
           (mb_speech_window(offset, true) && (reg == REG_T1CL || reg == REG_T2CL));
}

static inline bool mb_defer_events(bool mapped, bool read, uint8_t offset) {
    // Clear old IFR bits before publishing underflows from this cycle.
    return mapped && (read || (mb_via_window(offset) && (offset & 15) == REG_IFR));
}

// PIO2 packs controls relative to R/W. Ignore KEY, LED and the data byte.
static inline bool mb_slot_selected(uint32_t early, uint32_t late) {
    const uint32_t control = early >> A2EXT_GPIO_RWB;
    // Late /RES, PHI0, /IOSTRB and /DEVSEL high, /IOSEL low.
    return (late & 0x5eu) == 0x5au && (control & 0x40u) &&
           !((control ^ late) & 1u);
}

#ifdef MB_RECOVER_SLOT
extern volatile bool mb_slot_recovered;

// After a stall, require physical reset followed by 32 PHI0 transitions
// with /RES high. Never resume on clocks alone or a software reboot.
typedef struct {
    bool reset_seen, phi;
    unsigned edges;
} mb_reset_gate_t;

static inline bool mb_reset_ready(mb_reset_gate_t *gate, bool reset, bool phi) {
    if (reset) {
        gate->reset_seen = true;
        gate->edges = 0;
    } else if (gate->reset_seen && phi != gate->phi) {
        ++gate->edges;
    }
    gate->phi = phi;
    return gate->edges >= 32;
}
#endif
void mb_bus_run(void);
extern volatile uint32_t mb_missed_reads;
extern volatile bool mb_bus_fault;
#ifdef MB_CLOCK_TEST
void mb_audio_pause_clock(bool pause);
#endif
#ifdef MB_PAD_TEST
void mb_pad_start(void);
unsigned mb_pad_result(void);
#endif
void mb_audio_init(void);
void mb_audio_poll(unsigned tone_channels);
#ifdef MB_CHECK
#include <stdatomic.h>
extern volatile bool mb_bus_running, mb_saw_write, mb_missed_ifr;
extern _Atomic uint8_t mb_levels[16];
extern atomic_bool mb_swap;
bool mb_audio_enabled(void);
unsigned mb_audio_check(bool continuous);
uint32_t mb_audio_blocks(void);
#endif
extern volatile uint32_t mb_audio_underruns;
