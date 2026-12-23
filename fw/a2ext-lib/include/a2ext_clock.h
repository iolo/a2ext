#pragma once
#include "hardware/clocks.h"

// All images use the same experimental clock at default voltage (docs/clock-policy.md).
#define A2EXT_SYS_KHZ 252000u
#define A2EXT_BUS_HZ 126000000u

static inline void a2ext_clock_init(void) {
    set_sys_clock_khz(A2EXT_SYS_KHZ, true);
}

// Round once to the nearest hardware divider step, independent of SDK defaults.
static inline float a2ext_pio_divider(uint32_t target_hz) {
    uint32_t steps = ((uint64_t)clock_get_hz(clk_sys) * 256u + target_hz / 2u) / target_hz;
    return steps / 256.0f;
}
