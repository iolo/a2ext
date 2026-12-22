#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { MB_CLIP_FRAMES = 52980, MB_RX_WORDS = 30000 };

// mb_listen waits for another LCK falling edge after the right LSB,
// so it reads alternate frames. DMA starts before the queued silence
// drains. Find both the frame offset and parity using a voiced passage.
static inline bool mb_pad_match(const int16_t *samples, const uint32_t *rx) {
    enum { anchor = 6000 };
    for (unsigned parity = 0; parity < 2; ++parity) {
        for (unsigned start = 0; start <= MB_RX_WORDS - MB_CLIP_FRAMES / 2; ++start) {
            if (rx[start + anchor] != ((uint32_t)samples[2 * anchor + parity] << 16))
                continue;
            unsigned i = 0;
            while (i < MB_CLIP_FRAMES / 2 &&
                   rx[start+i] == ((uint32_t)samples[2*i + parity] << 16)) ++i;
            if (i == MB_CLIP_FRAMES / 2) return true;
        }
    }
    return false;
}
