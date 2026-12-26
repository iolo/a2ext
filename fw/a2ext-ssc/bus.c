#include "ssc.h"
#include "rom_setup.h"
#include "ssc_rom.h"
#include "pico/stdlib.h"

ssc_t card;
volatile uint32_t ssc_restarts;

// Share the diagnostic responder's tick-34 deadline and tag format.
static void run_bus(void) {
    const uint32_t stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + SM);
    const uint32_t over = 1u << (PIO_FDEBUG_TXOVER_LSB + SM);
    uint32_t tag = TAG_START;
    unsigned epoch = atomic_load(&ssc_epoch);
    bool ready = atomic_load(&ssc_ack) == epoch;
    pio0->fdebug = stall;
    pio2->fdebug = stall | over;
    pio_enable_sm_multi_mask_in_sync(pio2, 0, 1u << SM, 1u << SM);
    for (;;) {
        uint32_t early = pio_sm_get_blocking(pio0, SM);
        if ((pio0->fdebug | pio2->fdebug) & stall) return;
        uint32_t request = early_reply(&card.replies, early, card.owned);
        if (request && ready) pio_sm_put(pio2, SM, request | (tag << 6));

        uint32_t late = pio_sm_get_blocking(pio0, SM);
        uint32_t result = pio_sm_get_blocking(pio2, SM);
        if ((pio0->fdebug & stall) || (pio2->fdebug & (stall | over)) ||
            (result >> 23) != (tag & 511)) return;
        if (--tag == 0) tag = TAG_START;
        bool reset = !((early & late) & (1u << A2EXT_GPIO_RES_N)) || !(result & 64);
        if (reset != (epoch & 1)) {
            ssc_reset(&card);
            atomic_store_explicit(&ssc_epoch, ++epoch, memory_order_release);
            ready = false;
        }
        if (reset) continue;
        if (((early ^ late) & (0x1ffffu << A2EXT_GPIO_ADDR_BASE)) ||
            ((late ^ (result << A2EXT_GPIO_RWB)) & demo_overlap_mask(late)) ||
            !(result & 16)) return;
        if (!ready) {
            ready = atomic_load_explicit(&ssc_ack, memory_order_acquire) == epoch;
            continue;
        }
        ssc_finish(&card, late >> A2EXT_GPIO_ADDR_BASE, result);
    }
}

void ssc_bus(void) {
    ssc_init(&card, ssc_rom);
    bool armed = true;
    for (;;) {
        unsigned edges = 0;
        bool phi = gpio_get(A2EXT_GPIO_PHI0);
        while (edges < 32) {
            uint32_t pins = gpio_get_all();
            bool next = pins & (1u << A2EXT_GPIO_PHI0);
            if (!(pins & (1u << A2EXT_GPIO_RES_N))) {
                armed = true;
                edges = 0;
            } else if (armed && next != phi) ++edges;
            phi = next;
        }
        if (!rom_bus_setup()) {
            atomic_store(&ssc_fault, true);
            for (;;) tight_loop_contents();
        }
        if (atomic_load(&ssc_fault)) {
            ++ssc_restarts;
            atomic_store(&ssc_epoch, atomic_load(&ssc_epoch) + 1);
            atomic_store(&ssc_fault, false);
        }
        run_bus();
        for (uint pin = A2EXT_GPIO_D0; pin <= A2EXT_GPIO_D7; ++pin)
            gpio_set_function(pin, GPIO_FUNC_SIO); // SIO stays input
        rom_bus_release();
        a2ext_irq(false);
        ssc_reset(&card);
        atomic_store(&ssc_epoch, atomic_load(&ssc_epoch) | 1u);
        atomic_store(&ssc_fault, true);
        armed = false;
    }
}
