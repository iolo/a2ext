#include <assert.h>
#include "a2ext_clock.h"

static uint32_t system_hz;

bool set_sys_clock_khz(uint32_t khz, bool required) {
    assert(required);
    system_hz = khz * 1000u;
    return true;
}

uint32_t clock_get_hz(unsigned clock) {
    assert(clock == clk_sys);
    return system_hz;
}

int main(void) {
    a2ext_clock_init();
    assert(system_hz == 252000000u);
    assert(a2ext_pio_divider(A2EXT_BUS_HZ) == 2);
    assert(a2ext_pio_divider(50400000u) == 5);
    assert(a2ext_pio_divider(3150000u) == 80);
    assert(a2ext_pio_divider(44100u * 32 * 8) == 5714.0f / 256);
    // Exercise rounding up as well as down (16.8 * 256 = 4300.8).
    assert(a2ext_pio_divider(15000000u) == 4301.0f / 256);
}
