#pragma once
#include "a2ext_shadow.h"
#include "../../video/bank_defaults.h"

// Only video RAM writes, switches and reset transitions cross the cores.
// One writer per cursor. A full queue halts the responder rather than
// silently allowing stale bank state to affect later writes.
#define VIDEO_EVENTS 16384u
typedef struct {
    struct { uint16_t address; uint8_t data, reset; } events[VIDEO_EVENTS];
    atomic_uint head, tail;
} video_queue_t;

static inline bool video_event(uint16_t a, bool read) {
    if (a >= 0xc050 && a <= 0xc057) return true;
    if (a == 0xc05e || a == 0xc05f) return true;
    return !read && ((a >= 0x400 && a < 0xc00) || (a >= 0x2000 && a < 0x6000) ||
                     (a >= 0xc000 && a <= 0xc00f) || a == 0xc07e || a == 0xc07f);
}

static inline bool video_push(video_queue_t *q, uint16_t a, uint8_t data, bool reset) {
    unsigned h = atomic_load_explicit(&q->head, memory_order_relaxed);
    unsigned next = (h+1) % VIDEO_EVENTS;
    if (next == atomic_load_explicit(&q->tail, memory_order_acquire)) return false;
    q->events[h].address = a;
    q->events[h].data = data;
    q->events[h].reset = reset;
    atomic_store_explicit(&q->head, next, memory_order_release);
    return true;
}

static inline void video_drain(video_queue_t *q, a2ext_shadow_t *s) {
    unsigned t = atomic_load_explicit(&q->tail, memory_order_relaxed);
    unsigned end = atomic_load_explicit(&q->head, memory_order_acquire);
    while (t != end) {
        // Read-triggered switches have identical read/write effects.
        a2ext_cycle_t c = {.address=q->events[t].address, .data=q->events[t].data,
                           .reset=q->events[t].reset};
        a2ext_shadow_apply(s, &c);
        if (c.reset) {
            video_bank_defaults(s);
            s->reset_held = false; // producer emits one marker per assertion
        }
        t = (t+1) % VIDEO_EVENTS;
    }
    atomic_store_explicit(&q->tail, t, memory_order_release);
}
