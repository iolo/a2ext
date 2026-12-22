#pragma once
#include <stdint.h>
#include <stdbool.h>

// Peak in units of 128 PCM counts, including the full negative range.
static inline uint8_t mb_peak(uint8_t old, int16_t sample) {
    unsigned magnitude = sample < 0 ? -(int)sample : sample;
    unsigned peak = magnitude >> 7;
    if (peak > 255) peak = 255;
    return peak > old ? peak : old;
}

static inline uint32_t mb_pack(int16_t left, int16_t right, bool swap) {
    uint32_t l = (uint16_t)left, r = (uint16_t)right;
    return swap ? (r << 16) | l : (l << 16) | r;
}
