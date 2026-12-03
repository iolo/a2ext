#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "a2ext_pins.h"

enum {
    MB_BCK = A2EXT_GPIO_MB_BCK, MB_LCK = A2EXT_GPIO_MB_LCK,
    MB_DIN = A2EXT_GPIO_MB_DIN, MB_VIN_SENSE = A2EXT_GPIO_MB_VIN_SENSE,
    MB_AUDIO_FRAMES = 64
};

// PIO2 packs controls relative to R/W. Ignore KEY, LED and the data byte.
static inline bool mb_slot_selected(uint32_t early, uint32_t late) {
    const uint32_t control = early >> A2EXT_GPIO_RWB;
    // Late /RES, PHI0, /IOSTRB and /DEVSEL high, /IOSEL low.
    return (late & 0x5eu) == 0x5au && (control & 0x40u) &&
           !((control ^ late) & 1u);
}

void mb_bus_run(void);
extern volatile uint32_t mb_missed_reads;
extern volatile bool mb_bus_fault;
void mb_audio_init(void);
void mb_audio_poll(bool tones);
extern volatile uint32_t mb_audio_underruns;
