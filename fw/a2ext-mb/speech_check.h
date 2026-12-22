#pragma once
#include "ssi263.h"
#include <string.h>

// Core 0 only. Keep the longest powered phrase across Apple II resets.
enum { MB_SPEECH_LIMIT = 64 };
typedef struct {
    uint8_t regs[MB_SPEECH_LIMIT][SSI263_NUM_REGS];
    unsigned count;
    uint8_t mode;
    uint64_t start, elapsed;
} mb_phrase_t;

typedef struct {
    mb_phrase_t current, saved, playback;
    ssi263_t synth;
    unsigned next, remaining;
#ifdef MB_COMPARE_PCM
    // Swap buffers on phrase completion without copying audio in the event loop.
    int16_t left[2][70560]; // 1.6 seconds per buffer at 44.1 kHz
    unsigned saved_bank, saved_frames, current_frames, lead_frames;
#endif
} mb_speech_check_t;

extern mb_speech_check_t mb_speech_check;

static inline void mb_capture_speech(mb_speech_check_t *check, const ssi263_t *ssi,
                                     unsigned reg, uint64_t now) {
    mb_phrase_t *p = &check->current;
    if (ssi->power_down) {
        if (p->count && p->count >= check->saved.count) {
            p->elapsed = now - p->start;
#ifdef MB_COMPARE_PCM
            if (!check->lead_frames) {
                check->saved_bank ^= 1;
                check->saved_frames = check->current_frames;
                check->saved = *p;
            }
#else
            check->saved = *p;
#endif
        }
        p->count = 0;
    } else if (reg == SSI263_REG_DURPHON && ssi->mode && p->count < MB_SPEECH_LIMIT) {
        if (!p->count) {
#ifdef MB_COMPARE_PCM
            check->current_frames = 0;
#endif
            p->mode = ssi->mode;
            p->start = now;
        }
        memcpy(p->regs[p->count++], ssi->regs, SSI263_NUM_REGS);
    }
}

#ifdef MB_COMPARE_PCM
static inline void mb_record_block(mb_speech_check_t *check, const int16_t *pcm, unsigned frames) {
    if (!check->current.count) return;
    int16_t *dest = check->left[check->saved_bank ^ 1];
    unsigned capacity = sizeof check->left[0] / sizeof *dest;
    for (unsigned i = 0; i < frames && check->current_frames < capacity; ++i)
        dest[check->current_frames++] = pcm[2*i];
}
#endif

// Return the LED code for the 18-phoneme Quick Audit phrase.
static inline unsigned mb_start_replay(mb_speech_check_t *check) {
#ifdef MB_SPEECH_REFERENCE
    // ClassicAdv, mb-audit v1.60 chip-ssi263.a (MIT).
    // Copyright (c) 2021-2025 Tom Charlesworth. See upstream/LICENSE for MIT terms.
    static const uint8_t phonemes[] = {
        0x29, 0x2d, 0x60, 0x0c, 0x30, 0x47, 0x29, 0x4c, 0x0c,
        0x25, 0x33, 0xec, 0x47, 0x47, 0x78, 0x68, 0x72, 0x5c
    };
    mb_phrase_t *ref = &check->playback;
    ref->mode = 3;
    ref->count = sizeof phonemes;
    for (unsigned i = 0; i < ref->count; ++i) {
        const uint8_t row[] = {phonemes[i], 0x52, 0xb8, 0x7b, 0xe6};
        memcpy(ref->regs[i], row, sizeof row);
    }
#else
    check->playback = check->saved;
#endif
    check->next = check->remaining = 0;
    mb_phrase_t *p = &check->playback;
    if (!p->count) return 4;
    ssi263_init(&check->synth);
    ssi263_inject_reg(&check->synth, 0, p->mode << 6, 0);
    ssi263_inject_reg(&check->synth, 3, 0, 0);
#ifdef MB_COMPARE_PCM
    check->lead_frames = 2 * 44100;
#ifdef MB_SPEECH_REFERENCE
    const mb_phrase_t *saved = &check->saved;
    if (!saved->count) return 4;
    if (saved->count != p->count) return 2;
    if (saved->mode != p->mode ||
        memcmp(saved->regs, p->regs, p->count * sizeof p->regs[0])) return 3;
    return 1;
#else
    // Compare rendered duration to the register stream, regardless of count.
    unsigned expected = 0;
    for (unsigned i = 0; i < p->count; ++i) {
        uint32_t us = ssi263_phoneme_duration_us(p->regs[i][0], p->regs[i][2], p->mode);
        expected += (uint64_t)us * 44100 / 1000000;
    }
    if (check->saved_frames * 10 < expected * 9) return 2;
    if (check->saved_frames * 10 > expected * 11) return 3;
    return 1;
#endif
#else
    if (p->count != 18) return 3;
    return p->elapsed >= 1100000 && p->elapsed <= 1350000 ? 1 : 2;
#endif
}

// Use nominal phoneme lengths independent of slot IRQ timing.
static inline bool mb_replay_block(mb_speech_check_t *check, int16_t *pcm, unsigned frames) {
    if (!check->remaining && check->next == check->playback.count) return false;
    ssi263_t *s = &check->synth;
    for (unsigned i = 0; i < frames; ++i) {
#ifdef MB_COMPARE_PCM
        if (check->lead_frames) {
            unsigned pos = 2 * 44100 - check->lead_frames--;
            pcm[2*i] = pos < check->saved_frames ? check->left[check->saved_bank][pos] : 0;
            pcm[2*i+1] = 0;
            continue;
        }
#endif
        if (!check->remaining && check->next < check->playback.count) {
            const uint8_t *regs = check->playback.regs[check->next++];
            for (int reg = SSI263_NUM_REGS - 1; reg >= 0; --reg)
                ssi263_inject_reg(s, reg, regs[reg], 0);
            check->remaining = s->phoneme_dur_samples;
        }
        int16_t sample = 0;
        if (check->remaining) {
            sample = (int16_t)(ssi263_render_sample(s) * 30000.0f);
            --check->remaining;
        }
        pcm[2*i] = sample;
#ifdef MB_SPEECH_LEFT_ONLY
        pcm[2*i+1] = 0;
#else
        pcm[2*i+1] = sample;
#endif
    }
    return true;
}

#ifdef MB_CLOCK_TEST
enum mb_clock_stage { MB_IDLE, MB_FIRST, MB_SECOND, MB_PAUSE, MB_SETTLE, MB_THIRD };
typedef struct {
    enum mb_clock_stage stage;
    uint32_t since;
} mb_clock_trial_t;

// Each clip lasts about 1.2 seconds. Leave silence on both sides of the
// clock halt. Measure each interval from the actual transition, even if
// the foreground loop was delayed or the microsecond timer wrapped.
static inline bool mb_clock_step(mb_clock_trial_t *trial, mb_speech_check_t *check,
                                 uint32_t now, bool tap) {
    static const uint32_t intervals[] = {0, 2000000, 1500000, 200000, 300000, 2000000};
    if (trial->stage == MB_IDLE ? !tap : now - trial->since < intervals[trial->stage])
        return false;
    trial->since = now;
    trial->stage = trial->stage == MB_THIRD ? MB_IDLE : trial->stage + 1;
    if (trial->stage == MB_FIRST || trial->stage == MB_SECOND || trial->stage == MB_THIRD) {
        mb_start_replay(check);
        check->lead_frames = 0; // fixed reference only, independent of live capture
    }
    return true;
}
#endif
