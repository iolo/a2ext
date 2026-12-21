#pragma once
#include "a2ext_shadow.h"
#include "../a2ext-lib/capture_block.h"

// Capture can start after IIe initialization. Allow AN3 double graphics
// until an explicit IOUDIS write. Only startup and reset imply defaults.
static inline void video_bank_defaults(a2ext_shadow_t *shadow) {
    if (!shadow->iie) return;
    shadow->assumed_mask = A2EXT_80STORE | A2EXT_AUXWRITE | A2EXT_IOUDIS;
    uint32_t flags = atomic_load_explicit(&shadow->flags, memory_order_relaxed);
    flags &= ~(A2EXT_80STORE | A2EXT_AUXWRITE | A2EXT_DHIRES);
    atomic_store_explicit(&shadow->flags, flags | A2EXT_IOUDIS, memory_order_relaxed);
}

// DVI keeps displaying the last captured bytes during recovery. Carry the
// last bank selection forward as an assumption until explicit switch accesses.
// The validity maps and known flags still report the discontinuity.
static inline void dvi_recover_shadow(a2ext_shadow_t *shadow, uint32_t epoch) {
    a2ext_shadow_epoch(shadow, epoch);
    if (shadow->iie)
        shadow->assumed_mask = A2EXT_80STORE | A2EXT_AUXWRITE | A2EXT_PAGE2 |
                               A2EXT_HIRES | A2EXT_IOUDIS;
}

// The paired DMA samples have already passed a2ext_next_block's validation.
static inline void video_apply_block(a2ext_shadow_t *shadow, const a2ext_block_t *block) {
    for (unsigned i = 0; i < A2EXT_CAPTURE_BLOCK_WORDS; ++i) {
        a2ext_cycle_t c = a2ext_decode_cycle(block->low[i], block->high[i]);
        // Ordinary reads cannot change RAM. Keep both reset edges and I/O reads.
        if (c.reset && !shadow->reset_held) {
            a2ext_shadow_apply(shadow, &c);
            video_bank_defaults(shadow);
        } else if (!c.read || c.reset || shadow->reset_held || (c.address & 0xff00) == 0xc000)
            a2ext_shadow_apply(shadow, &c);
    }
}
