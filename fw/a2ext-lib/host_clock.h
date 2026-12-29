#pragma once
#include <stdbool.h>
#include <stdint.h>

// Startup only. A floating PHI0 can eventually accumulate any edge count.
// Require four consecutive windows of 16 cycles near 1 MHz with /RES high.
typedef struct {
    uint32_t start;
    unsigned edges, windows;
    bool armed, phi;
} host_clock_t;

static inline bool host_clock_ready(host_clock_t *g, bool reset, bool phi, uint32_t us) {
    bool edge = phi != g->phi;
    g->phi = phi;
    if (reset) {
        g->armed = true;
        g->edges = g->windows = 0;
        return false;
    }
    if (!g->armed) return false;
    uint32_t elapsed = us - g->start;
    if (elapsed > 18) g->edges = g->windows = 0;
    if (!edge) return false;
    if (!g->edges) {
        g->start = us;
        g->edges = 1;
        return false;
    }
    if (++g->edges <= 32) return false;
    g->start = us;
    g->edges = 1; // last edge is the next window's origin
    if (elapsed < 14) g->windows = 0;
    else ++g->windows;
    return g->windows == 4;
}
