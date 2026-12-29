#pragma once
#include <stdbool.h>
#include <stdint.h>

// One group every 2.5 s. Short pulses leave a long gap even at eight.
static inline bool a2ext_blink(unsigned pulses, uint32_t us) {
    unsigned phase = us % 2500000u;
    return phase < pulses * 200000u && phase % 200000u < 100000u;
}
