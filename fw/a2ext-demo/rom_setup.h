#pragma once
#include "bus.h"
#include "rom.pio.h"
#include "hardware/clocks.h"

#define SM 0u
#define TAG_START 0x3ffffu

static bool rom_bus_setup(void) {
    if (pio_sm_is_claimed(pio0, SM) || pio_sm_is_claimed(pio2, SM) ||
        pio_set_gpio_base(pio0, 0) != PICO_OK || pio_set_gpio_base(pio2, 16) != PICO_OK ||
        !pio_can_add_program(pio0, &rom_address_program) ||
        !pio_can_add_program(pio2, &rom_data_program)) return false;
    pio_sm_claim(pio0, SM);
    pio_sm_claim(pio2, SM);
    uint a = pio_add_program(pio0, &rom_address_program);
    uint d = pio_add_program(pio2, &rom_data_program);
    const float divider = (float)clock_get_hz(clk_sys) / 126000000u;
    pio_sm_config ac = rom_address_program_get_default_config(a);
    sm_config_set_in_pins(&ac, 0);
    sm_config_set_in_shift(&ac, false, true, 32);
    sm_config_set_fifo_join(&ac, PIO_FIFO_JOIN_RX);
    sm_config_set_clkdiv(&ac, divider);
    pio_sm_config dc = rom_data_program_get_default_config(d);
    sm_config_set_in_pins(&dc, A2EXT_GPIO_RWB);
    sm_config_set_in_shift(&dc, false, false, 32);
    sm_config_set_out_pins(&dc, A2EXT_GPIO_DATA_BASE, 8);
    sm_config_set_out_shift(&dc, true, false, 32);
    sm_config_set_jmp_pin(&dc, A2EXT_GPIO_PHI0);
    sm_config_set_clkdiv(&dc, divider);
    if (pio_sm_init(pio0, SM, a, &ac) != PICO_OK ||
        pio_sm_init(pio2, SM, d + rom_data_wrap_target, &dc) != PICO_OK) return false;
    pio_sm_exec(pio2, SM, pio_encode_mov_not(pio_osr, pio_null));
    pio_sm_exec(pio2, SM, pio_encode_out(pio_y, 18));
    if (pio_sm_set_consecutive_pindirs(pio2, SM, A2EXT_GPIO_DATA_BASE, 8, false) != PICO_OK)
        return false;
    for (uint pin = A2EXT_GPIO_D0; pin <= A2EXT_GPIO_D7; ++pin) pio_gpio_init(pio2, pin);
    return true;
}
