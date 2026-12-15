#include "bus.h"
#include "slot_policy.h"
#include "rom.pio.h"
#include "hardware/clocks.h"
#include "pico/multicore.h"

#define SM 0u
#define TAG_START 0x3ffffu
static a2ext_slot_policy_t policy;
static atomic_bool started;
bool demo_bus_started(void) { return atomic_load(&started); }
bool demo_slot_selected(void) { return a2ext_slot_owned(&policy); }

static atomic_uint rom_cycles, rom_reads, rom_queued, rom_driven;
static atomic_uint missed, late_diff;
static atomic_uint c7_cycles, iosel_cycles, last_c7, last_iosel;
static atomic_uint c8_reads, c8_strobes, c8_owned, c8_queued, c8_driven, releases;

demo_rom_stats_t demo_rom_stats(void) {
    return (demo_rom_stats_t){
        atomic_load_explicit(&rom_cycles, memory_order_relaxed),
        atomic_load_explicit(&rom_reads, memory_order_relaxed),
        atomic_load_explicit(&rom_queued, memory_order_relaxed),
        atomic_load_explicit(&rom_driven, memory_order_relaxed),
        atomic_load_explicit(&late_diff, memory_order_relaxed),
        atomic_load_explicit(&missed, memory_order_relaxed),
        atomic_load_explicit(&c7_cycles, memory_order_relaxed),
        atomic_load_explicit(&iosel_cycles, memory_order_relaxed),
        atomic_load_explicit(&last_c7, memory_order_relaxed),
        atomic_load_explicit(&last_iosel, memory_order_relaxed),
        atomic_load_explicit(&c8_reads, memory_order_relaxed),
        atomic_load_explicit(&c8_strobes, memory_order_relaxed),
        atomic_load_explicit(&c8_owned, memory_order_relaxed),
        atomic_load_explicit(&c8_queued, memory_order_relaxed),
        atomic_load_explicit(&c8_driven, memory_order_relaxed),
        atomic_load_explicit(&releases, memory_order_relaxed)
    };
}

// Single writer on core 1. Avoid atomic read-modify-write helpers on the bus.
static inline void count(atomic_uint *counter) {
    unsigned value = atomic_load_explicit(counter, memory_order_relaxed);
    atomic_store_explicit(counter, value + 1, memory_order_relaxed);
}

static bool setup(void) {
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

const char *__not_in_flash_func(demo_bus_run)(const uint8_t rom[4096]) {
    unsigned edges = 0;
    bool phi = gpio_get(A2EXT_GPIO_PHI0);
    while (edges < 32) {
        uint32_t pins = gpio_get_all();
        bool next = (pins & (1u << A2EXT_GPIO_PHI0)) != 0;
        if (!(pins & (1u << A2EXT_GPIO_RES_N))) edges = 0;
        else if (next != phi) ++edges;
        phi = next;
    }
    if (!setup()) return "PIO setup";
    const uint32_t stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + SM);
    uint32_t tag = TAG_START, cycles = 0;
    bool owned = false, buffered = false;
    uint8_t input = 0;
    const char *fault;
    pio0->fdebug = stall;
    pio2->fdebug = stall;
    atomic_store(&started, true);
    pio_enable_sm_multi_mask_in_sync(pio2, 0, 1u << SM, 1u << SM);
    for (;;) {
        uint32_t early = pio_sm_get_blocking(pio0, SM);
        if ((pio0->fdebug | pio2->fdebug) & stall) { fault = "RX overflow"; break; }
        uint16_t addr = early >> A2EXT_GPIO_ADDR_BASE;
        uint32_t request = demo_candidate(early, owned);
        if (request) {
            uint8_t byte;
            if (request == REG_READ) {
                uint8_t status = (buffered ? 0x40 : 0) | (multicore_fifo_wready() ? 0x80 : 0);
                byte = (addr & 1) ? status : (buffered ? input : 0);
            } else {
                byte = rom[addr & 0xfff];
            }
            if (pio_sm_is_tx_fifo_full(pio2, SM)) { fault = "TX backlog"; break; }
            pio_sm_put(pio2, SM, ((uint32_t)byte << 24) | request | (tag << 6));
        }

        // No input is consumed by a speculative register read.
        uint32_t low = pio_sm_get_blocking(pio0, SM);
        uint32_t result = pio_sm_get_blocking(pio2, SM);
        if ((pio0->fdebug | pio2->fdebug) & stall) { fault = "RX overflow"; break; }
        if ((result >> 23) != (tag & 0x1ff)) { fault = "tag mismatch"; break; }
        if (--tag == 0) tag = TAG_START;
        if (((early ^ low) & (0x1ffffu << A2EXT_GPIO_ADDR_BASE)) != 0) {
            fault = "address or R/W changed"; break;
        }
        uint32_t diff = (low ^ (result << A2EXT_GPIO_RWB)) & 0xfffc0000u;
        if (diff) {
            atomic_store_explicit(&late_diff, diff, memory_order_relaxed);
            if (diff & demo_overlap_mask(low)) { fault = "late overlap"; break; }
        }
        atomic_store_explicit(&rom_cycles, ++cycles, memory_order_relaxed);
        if (!buffered && multicore_fifo_rvalid()) {
            input = (uint8_t)multicore_fifo_pop_blocking();
            buffered = true;
        }
        if (!(low & (1u << A2EXT_GPIO_RES_N)) || !(early & (1u << A2EXT_GPIO_RES_N))) {
            owned = false;
            a2ext_slot_set_owned(&policy, false);
            continue;
        }
        if (addr < 0xc090 || addr > 0xcfff) continue;
        const bool drove = result & (1u << 16);
        const bool read = low & (1u << A2EXT_GPIO_RWB);
        const bool iosel = !(low & (1u << A2EXT_GPIO_IOSEL_N));
        const bool strobe = !(low & (1u << A2EXT_GPIO_IOSTRB_N));
        if (addr == 0xcfff) {
            owned = false;
            a2ext_slot_set_owned(&policy, false);
            count(&releases);
            continue;
        }
        if (addr < 0xc100) {
            if (!(low & (1u << A2EXT_GPIO_DEVSEL_N))) {
                if (read && drove && !(addr & 15)) buffered = false;
                if (!read && !(addr & 15) && multicore_fifo_wready())
                    multicore_fifo_push_blocking((result >> 8) & 255);
                if (!read && (addr & 15) == 1) { a2ext_irq(false); a2ext_nmi(false); }
            }
            continue;
        }
        if (addr < 0xc800 && iosel) {
            owned = true;
            a2ext_slot_set_owned(&policy, true);
            atomic_store_explicit(&last_iosel, addr, memory_order_relaxed);
            count(&iosel_cycles);
        }
        if ((addr >> 8) == 0xc7) {
            atomic_store_explicit(&last_c7, low, memory_order_relaxed);
            count(&c7_cycles);
        }
        if (!read) continue;
        bool selected = addr < 0xc800 ? iosel : (owned && strobe);
        if ((addr >> 8) == 0xc8) {
            count(&c8_reads);
            if (strobe) count(&c8_strobes);
            if (owned) count(&c8_owned);
            if (request && selected) count(&c8_queued);
            if (drove) count(&c8_driven);
        }
        if (selected) {
            count(&rom_reads);
            if (request) count(&rom_queued);
            if (!drove) count(&missed);
        }
        if (drove) count(&rom_driven);
    }
    for (uint pin = A2EXT_GPIO_D0; pin <= A2EXT_GPIO_D7; ++pin) {
        gpio_set_dir(pin, GPIO_IN);
        gpio_set_function(pin, GPIO_FUNC_SIO);
    }
    pio_sm_set_enabled(pio2, SM, false);
    pio_sm_set_enabled(pio0, SM, false);
    a2ext_slot_set_owned(&policy, false);
    return fault;
}
