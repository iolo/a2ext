#pragma once
#include "a2ext.h"
#include "capture_queue.h"

typedef struct {
    uint32_t low[A2EXT_CAPTURE_BLOCK_WORDS], high[A2EXT_CAPTURE_BLOCK_WORDS];
} a2ext_block_t;

static inline bool a2ext_block_valid(const a2ext_block_t *block) {
    for (unsigned i=0; i<A2EXT_CAPTURE_BLOCK_WORDS; ++i)
        if (!a2ext_samples_match(block->low[i], block->high[i])) return false;
    return true;
}

// Alternative to next_cycle for a dedicated consumer. Do not mix the two.
// The caller owns the copy. Check capture_stats after false for a new epoch.
bool a2ext_next_block(a2ext_block_t *block);
// Capture core only. Subset of overflows caused by unequal GPIO samples.
uint32_t a2ext_block_mismatches(void);
