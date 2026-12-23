#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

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

typedef enum { MB_LIVE, MB_MUTE, MB_REFERENCE } mb_output_t;

typedef struct {
    bool raw, pressed;
    uint32_t changed;
    mb_output_t output;
} mb_key_t;

// One change per debounced press, even across the 32-bit timer wrap.
static inline mb_output_t mb_output_select(mb_key_t *key, bool down, uint32_t now) {
    if (down != key->raw) {
        key->raw = down;
        key->changed = now;
    }
    if (down != key->pressed && now - key->changed >= 20000u) {
        key->pressed = down;
        if (down)
            key->output = key->output == MB_LIVE ? MB_MUTE :
                          key->output == MB_MUTE ? MB_REFERENCE : MB_LIVE;
    }
    return key->output;
}

// Mix after synthesis so KEY never stops the AY or speech timeline.
// Ramp between sources over 256 samples (5.8 ms) to avoid a step.
static inline unsigned mb_gain_step(unsigned gain, bool on) {
    return on ? (gain < 256 ? gain + 1 : 256) : (gain ? gain - 1 : 0);
}

static inline int16_t mb_output_sample(int16_t live, int16_t tone,
                                       unsigned live_gain, unsigned tone_gain) {
    return (live * (int)live_gain + tone * (int)tone_gain) / 256;
}

enum {
    MB_SAMPLE_RATE = 44100,
    MB_TONE_FRAMES = MB_SAMPLE_RATE / 20
};

// The 50 ms table contains 22 complete cycles. Double the phase for 880 Hz.
static inline void mb_init_tone(int16_t *wave) {
    for (unsigned i = 0; i < MB_TONE_FRAMES; ++i)
        wave[i] = (int16_t)lroundf(1024.0f * sinf(6.28318530718f * 440.0f * i / MB_SAMPLE_RATE));
}
