#pragma once
#include "a2ext_shadow.h"

// Capture can start after IIe initialization. Allow AN3 double graphics
// until an explicit IOUDIS write. Only startup and reset imply defaults.
static inline void video_bank_defaults(a2ext_shadow_t *shadow) {
    if (!shadow->iie) return;
    shadow->assumed_mask = A2EXT_80STORE | A2EXT_AUXWRITE | A2EXT_IOUDIS;
    uint32_t flags = atomic_load_explicit(&shadow->flags, memory_order_relaxed);
    flags &= ~(A2EXT_80STORE | A2EXT_AUXWRITE | A2EXT_DHIRES);
    atomic_store_explicit(&shadow->flags, flags | A2EXT_IOUDIS, memory_order_relaxed);
}
