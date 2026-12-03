#include "prototype.h"
#include "a2ext.h"
#include "a2ext_pins.h"
#include "mb_core.h"
#include "bus.pio.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"

#define TAG_START 0xffffffu
#define SM 0u

volatile uint32_t mb_missed_reads;
volatile bool mb_bus_fault;

static inline bool via_window(uint8_t offset) {
    return (offset & 0x70u) == 0;
}

static inline bool speech_window(uint8_t offset) {
    return (offset & 0xc0u) == 0x40u;
}

void mb_bus_run(void) {
    const float divider = (float)clock_get_hz(clk_sys) / 126000000u;
    pio_sm_claim(pio0, SM);
    pio_sm_claim(pio2, SM);
    if (pio_set_gpio_base(pio2, 16) != PICO_OK) panic("PIO2 GPIO base");
    uint addr_prog = pio_add_program(pio0, &mb_address_program);
    uint data_prog = pio_add_program(pio2, &mb_data_program);
    pio_sm_config ac = mb_address_program_get_default_config(addr_prog);
    sm_config_set_in_pins(&ac, 0);
    sm_config_set_in_shift(&ac, false, true, 32);
    sm_config_set_fifo_join(&ac, PIO_FIFO_JOIN_RX);
    sm_config_set_clkdiv(&ac, divider);
    pio_sm_init(pio0, SM, addr_prog, &ac);

    pio_sm_config dc = mb_data_program_get_default_config(data_prog);
    sm_config_set_in_pins(&dc, A2EXT_GPIO_RWB);
    sm_config_set_in_shift(&dc, false, false, 32);
    sm_config_set_out_pins(&dc, A2EXT_GPIO_DATA_BASE, 8);
    sm_config_set_out_shift(&dc, true, false, 32);
    sm_config_set_jmp_pin(&dc, A2EXT_GPIO_PHI0);
    sm_config_set_clkdiv(&dc, divider);
    // Seed before the synchronized start, so both SMs first wait for low.
    pio_sm_init(pio2, SM, data_prog + mb_data_wrap_target, &dc);
    pio_sm_exec(pio2, SM, pio_encode_mov_not(pio_osr, pio_null));
    pio_sm_exec(pio2, SM, pio_encode_out(pio_y, 24));
    pio_sm_set_consecutive_pindirs(pio2, SM, A2EXT_GPIO_DATA_BASE, 8, false);
    for (uint pin = A2EXT_GPIO_D0; pin <= A2EXT_GPIO_D7; ++pin) pio_gpio_init(pio2, pin);
    uint32_t tag = TAG_START;
    bool in_reset = false;
    const uint32_t rxstall = 1u << (PIO_FDEBUG_RXSTALL_LSB + SM);
    pio0->fdebug = rxstall;
    pio2->fdebug = rxstall;
    pio_enable_sm_multi_mask_in_sync(pio2, 0, 1u << SM, 1u << SM);
    for (;;) {
        uint32_t early = pio_sm_get_blocking(pio0, SM);
        if ((pio0->fdebug | pio2->fdebug) & rxstall) break;
        uint16_t address = early >> A2EXT_GPIO_ADDR_BASE;
        uint8_t offset = address;
        bool mapped = address >= 0xc100 && address < 0xc800 &&
                      (via_window(offset) || speech_window(offset));
        if (mapped && (early & (1u << A2EXT_GPIO_RWB)) &&
            (early & (1u << A2EXT_GPIO_RES_N))) {
            uint8_t value = via_window(offset)
                ? via6522_peek(&mb_vias[offset >> 7], offset)
                : ssi263_bus_read(offset);
            if (!pio_sm_is_tx_fifo_full(pio2, SM))
                pio2->txf[SM] = ((uint32_t)value << 24) | tag;
        }

        // The current read value is already in the TX FIFO. Spend the
        // remaining high phase decrementing counters rather than delaying
        // the next read. Flag changes and register writes are ordered below.
        if (early & (1u << A2EXT_GPIO_RES_N)) mb_core_tick_phi0_fast();
        uint32_t late = pio_sm_get_blocking(pio2, SM);
        if ((pio0->fdebug | pio2->fdebug) & rxstall) break;
        bool reset = !(late & (1u << 6));
        if (reset) {
            if (!in_reset) mb_core_reset();
            a2ext_irq(false);
        } else {
            bool selected = mapped && mb_slot_selected(early, late);
            bool read = (late & 1u) != 0;
            if (selected && read) {
                if (!(late & (1u << 16))) {
                    ++mb_missed_reads;
                } else if (via_window(offset)) {
                    via6522_finish_read(&mb_vias[offset >> 7], offset);
                    mb_core_bus_read_post(offset);
                }
            }
            // Complete an acknowledged read before the next timer event.
            // Apply writes after ticking so a newly loaded count is preserved.
            int irq_level = -1;
            while (mb_core_tick_step(&irq_level)) {}
            if (irq_level >= 0) a2ext_irq(irq_level != 0);
            if (selected) {
                if (!read) {
                    if (via_window(offset))
                        mb_core_bus_write(offset, (uint8_t)(late >> 8));
                    else
                        ssi263_bus_write(offset, (uint8_t)(late >> 8));
                }
                if (mb_core_update_irq()) a2ext_irq(mb_diag.irq_line_asserted);
            }
        }
        in_reset = reset;
        if (--tag == 0) tag = TAG_START;
    }
    for (uint pin = A2EXT_GPIO_D0; pin <= A2EXT_GPIO_D7; ++pin)
        gpio_set_function(pin, GPIO_FUNC_SIO); // SIO remains input
    pio_sm_set_enabled(pio2, SM, false);
    pio_sm_set_enabled(pio0, SM, false);
    a2ext_irq(false);
    mb_core_reset();
    mb_bus_fault = true;
    for (;;) tight_loop_contents();
}
