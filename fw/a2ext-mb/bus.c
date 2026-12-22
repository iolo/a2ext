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
#ifdef MB_RECOVER_SLOT
volatile bool mb_slot_recovered;
#endif
#ifdef MB_CHECK
volatile bool mb_bus_running, mb_saw_write, mb_missed_ifr;
_Atomic uint8_t mb_levels[16];
atomic_bool mb_swap;
#endif

// a2ext_init preloads the SIO latch low and the reset handler only
// releases it. Toggle OE directly to keep the IRQ edge on the short path.
static __always_inline void mb_irq(bool asserted) {
    gpio_set_dir(A2EXT_GPIO_IRQ_N, asserted ? GPIO_OUT : GPIO_IN);
}

void mb_bus_run(void) {
#ifdef MB_CHECK
    // Like the working ROM responder, wait for a live host out of reset.
    unsigned edges = 0;
    bool phi = gpio_get(A2EXT_GPIO_PHI0);
    while (edges < 32) {
        uint32_t pins = gpio_get_all();
        bool next = pins & (1u << A2EXT_GPIO_PHI0);
        if (!(pins & (1u << A2EXT_GPIO_RES_N))) edges = 0;
        else if (phi != next) ++edges;
        phi = next;
    }
#endif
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
#ifdef MB_RECOVER_SLOT
restart_slot:
    // Reuse the claimed SMs and programs. Initialization clears both
    // FIFOs, including speculative replies from before the stall.
#endif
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
#ifdef MB_CHECK
    mb_bus_running = true;
#endif
    for (;;) {
        uint32_t early = pio_sm_get_blocking(pio0, SM);
        if ((pio0->fdebug | pio2->fdebug) & rxstall) break;
        uint16_t address = early >> A2EXT_GPIO_ADDR_BASE;
        uint8_t offset = address;
        bool mapped = address >= 0xc100 && address < 0xc800 &&
                      (mb_via_window(offset) || mb_speech_window(offset, early & (1u << A2EXT_GPIO_RWB)));
#ifdef MB_CHECK
        bool diagnostic = address >= 0xc100 && address < 0xc800 && (offset & 0xf0) == 0xa0;
        mapped |= diagnostic;
#endif
        if (mapped && (early & (1u << A2EXT_GPIO_RWB)) &&
            (early & (1u << A2EXT_GPIO_RES_N))) {
            uint8_t value =
#ifdef MB_CHECK
                diagnostic ? atomic_load_explicit(&mb_levels[offset & 15], memory_order_relaxed) :
#endif
                mb_via_window(offset)
                ? via6522_peek(&mb_vias[offset >> 7], offset)
                : ssi263_bus_read(offset);
            if (!pio_sm_is_tx_fifo_full(pio2, SM))
                pio2->txf[SM] = ((uint32_t)value << 24) | tag;
        }

        // The current read value is already in the TX FIFO. Spend the
        // high phase on timer events when no read can clear a VIA flag.
        // In particular, T6522_A reads T1CL immediately after underflow.
        int irq_level = -1;
        bool deferred = mb_defer_events(mapped, early & (1u << A2EXT_GPIO_RWB), offset);
        if (early & (1u << A2EXT_GPIO_RES_N)) {
            mb_core_tick_phi0_fast();
            // Prepare IRQ before the falling edge, but drive it only after
            // reset qualification. VIA reads still need the PIO drive report.
            if (!deferred)
                while (mb_core_tick_step(&irq_level)) {}
        }
        uint32_t late = pio_sm_get_blocking(pio2, SM);
        if ((pio0->fdebug | pio2->fdebug) & rxstall) break;
        bool reset = !(late & (1u << 6));
        if (reset) {
            if (!in_reset) {
                mb_core_reset();
#ifdef MB_CHECK
                atomic_store_explicit(&mb_swap, false, memory_order_relaxed);
#endif
            }
            a2ext_irq(false);
        } else {
            bool selected = mapped && mb_slot_selected(early, late);
            bool read = (late & 1u) != 0;
            if (selected && read) {
                if (!(late & (1u << 16))) {
                    ++mb_missed_reads;
#ifdef MB_CHECK
                    if (mb_via_window(offset) && (offset & 15) == REG_IFR)
                        mb_missed_ifr = true;
#endif
                } else if (mb_acknowledges_via(offset)) {
                    via6522_finish_read(&mb_vias[offset >> 7], offset);
                    mb_core_bus_read_post(offset);
                }
            }
            // An IFR write acknowledges previously latched events. A timer
            // expiring on this cycle must still be visible to the handler.
            if (selected && !read && deferred) {
#ifdef MB_CHECK
                mb_saw_write = true;
#endif
                mb_core_bus_write(offset, (uint8_t)(late >> 8));
            }
            if (deferred)
                while (mb_core_tick_step(&irq_level)) {}
            if (irq_level >= 0) mb_irq(irq_level != 0);
            if (selected) {
                if (!read && !deferred) {
#ifdef MB_CHECK
                    mb_saw_write = true;
                    if (diagnostic) {
                        if (offset == 0xa0)
                            atomic_store_explicit(&mb_swap, (uint8_t)(late >> 8) == 1, memory_order_relaxed);
                    } else
#endif
                    if (mb_via_window(offset))
                        mb_core_bus_write(offset, (uint8_t)(late >> 8));
                    else
                        ssi263_bus_write(offset, (uint8_t)(late >> 8));
                }
                if (mb_core_update_irq()) mb_irq(mb_diag.irq_line_asserted);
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
#ifdef MB_RECOVER_SLOT
    mb_bus_running = false;
    mb_reset_gate_t gate = {0};
    for (;;) {
        uint32_t pins = gpio_get_all();
        if (mb_reset_ready(&gate, !(pins & (1u << A2EXT_GPIO_RES_N)),
                           (pins & (1u << A2EXT_GPIO_PHI0)) != 0)) break;
    }
    atomic_store_explicit(&mb_swap, false, memory_order_relaxed);
    mb_missed_reads = 0;
    mb_missed_ifr = false;
    mb_saw_write = false;
    mb_slot_recovered = true;
    mb_bus_fault = false;
    goto restart_slot;
#else
    for (;;) tight_loop_contents();
#endif
}
