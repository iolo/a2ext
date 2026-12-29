#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bus.h"

// A reset boundary is not a valid CPU transfer. Never apply writes, claim
// expansion ROM or count a read unless all three samples show /RES high.
static inline bool video_reset_cycle(uint32_t early, uint32_t late, uint32_t result) {
    return !(early & late & (result << A2EXT_GPIO_RWB) & (1u << A2EXT_GPIO_RES_N));
}

static inline uint32_t video_overlap(uint32_t late, uint32_t result) {
    return (late ^ (result << A2EXT_GPIO_RWB)) & demo_overlap_mask(late);
}


// Retry only a pristine startup. Once a slot access or display change
// has been processed, require physical /RES before resuming the bus.
static inline bool video_startup_retry(uint32_t start, uint32_t now, unsigned retries,
                                   bool active) {
    return !active && retries < 2 && (uint32_t)(now - start) < 2000u;
}
