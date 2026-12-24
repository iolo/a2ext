#include "bus.h"
#include "slot_policy.h"
#include "rom_setup.h"
#include "replies.h"
#include "firmware_rom.h"
#include "pico/stdlib.h"

mailbox_t to_apple, from_apple;
static atomic_bool requested, acknowledged;
static _Atomic(const char *) failure;

const char *rom_fault(void) { return atomic_load(&failure); }
bool rom_enabled(void) { return atomic_load(&requested) && !rom_fault(); }

// Only core 0 changes requested. Acknowledge off after releasing the pins,
// including when the host clock is absent or stopped mid-cycle.
void rom_set_enabled(bool enabled) {
    atomic_store(&requested, enabled);
    while (atomic_load(&acknowledged) != enabled) tight_loop_contents();
    if (!enabled) {
        a2ext_irq(false);
        a2ext_nmi(false);
        // Never send stale commands to the next session. Keep unread output.
        atomic_store(&to_apple.tail, atomic_load(&to_apple.head));
    }
}

static a2ext_slot_policy_t policy;
static atomic_bool started;
bool demo_bus_started(void) { return atomic_load(&started); }
bool demo_slot_selected(void) { return a2ext_slot_owned(&policy); }

static atomic_uint rom_cycles, rom_reads, rom_queued, rom_driven;
static atomic_uint missed, late_diff;
static atomic_uint status_reads, data_reads, data_writes, reg_missed, late_tx;
static diag_replies_t replies;
static atomic_uint slot_cycles, iosel_cycles, last_slot, last_iosel;
static atomic_uint c8_reads, c8_strobes, c8_owned, c8_queued, c8_driven, releases, rx_drops;

demo_rom_stats_t demo_rom_stats(void) {
    return (demo_rom_stats_t){
        atomic_load_explicit(&rom_cycles, memory_order_relaxed),
        atomic_load_explicit(&rom_reads, memory_order_relaxed),
        atomic_load_explicit(&rom_queued, memory_order_relaxed),
        atomic_load_explicit(&rom_driven, memory_order_relaxed),
        atomic_load_explicit(&late_diff, memory_order_relaxed),
        atomic_load_explicit(&missed, memory_order_relaxed),
        atomic_load_explicit(&slot_cycles, memory_order_relaxed),
        atomic_load_explicit(&iosel_cycles, memory_order_relaxed),
        atomic_load_explicit(&last_slot, memory_order_relaxed),
        atomic_load_explicit(&last_iosel, memory_order_relaxed),
        atomic_load_explicit(&c8_reads, memory_order_relaxed),
        atomic_load_explicit(&c8_strobes, memory_order_relaxed),
        atomic_load_explicit(&c8_owned, memory_order_relaxed),
        atomic_load_explicit(&c8_queued, memory_order_relaxed),
        atomic_load_explicit(&c8_driven, memory_order_relaxed),
        atomic_load_explicit(&releases, memory_order_relaxed),
        atomic_load_explicit(&rx_drops, memory_order_relaxed),
        atomic_load_explicit(&status_reads, memory_order_relaxed),
        atomic_load_explicit(&data_reads, memory_order_relaxed),
        atomic_load_explicit(&data_writes, memory_order_relaxed),
        atomic_load_explicit(&reg_missed, memory_order_relaxed),
        atomic_load_explicit(&late_tx, memory_order_relaxed)
    };
}

// Single writer on core 1. Avoid atomic read-modify-write helpers on the bus.
static inline __attribute__((always_inline)) void count(atomic_uint *counter) {
    unsigned value = atomic_load_explicit(counter, memory_order_relaxed);
    atomic_store_explicit(counter, value + 1, memory_order_relaxed);
}

static inline bool stopping(void) {
    return !atomic_load_explicit(&requested, memory_order_relaxed);
}

// Check for a candidate still waiting after PIO reported a missed read.
// The next cycle has not been submitted yet.
static inline void record_miss(atomic_uint *counter) {
    count(counter);
    if (!pio_sm_is_tx_fifo_empty(pio2, SM)) count(&late_tx);
}

static const char *__not_in_flash_func(demo_bus_run)(void) {
    unsigned edges = 0;
    bool phi = gpio_get(A2EXT_GPIO_PHI0);
    while (edges < 32) {
        if (stopping()) return NULL;
        uint32_t pins = gpio_get_all();
        bool next = (pins & (1u << A2EXT_GPIO_PHI0)) != 0;
        if (!(pins & (1u << A2EXT_GPIO_RES_N))) edges = 0;
        else if (next != phi) ++edges;
        phi = next;
    }
    if (!rom_bus_setup()) return "PIO setup";
    const uint32_t stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + SM);
    uint32_t tag = TAG_START, cycles = atomic_load(&rom_cycles);
    bool owned = false;
    prepare_mail(&replies, false);
    const char *fault = NULL;
    pio0->fdebug = stall;
    const uint32_t over = 1u << (PIO_FDEBUG_TXOVER_LSB + SM);
    pio2->fdebug = stall | over;
    atomic_store(&started, true);
    pio_enable_sm_multi_mask_in_sync(pio2, 0, 1u << SM, 1u << SM);
    for (;;) {
        if (stopping()) break;
        // Poll in pairs to reduce stop-flag traffic and bound the delay
        // between FIFO checks, even when the host stops its clock.
        while (pio_sm_is_rx_fifo_empty(pio0, SM)) {
            if (!pio_sm_is_rx_fifo_empty(pio0, SM)) break;
            if (stopping()) goto stop;
        }
        uint32_t early = pio_sm_get(pio0, SM);
        if ((pio0->fdebug | pio2->fdebug) & stall) { fault = "RX overflow"; break; }
        uint32_t request = early_reply(&replies, early, owned);
        // A full FIFO discards the write and latches TXOVER. Check it with
        // the late sample, keeping the extra peripheral read out of tick 1..34.
        if (request) pio_sm_put(pio2, SM, request | (tag << 6));

        // No input is consumed by a speculative register read.
        while (pio_sm_is_rx_fifo_empty(pio0, SM)) if (stopping()) goto stop;
        uint32_t low = pio_sm_get(pio0, SM);
        while (pio_sm_is_rx_fifo_empty(pio2, SM)) if (stopping()) goto stop;
        uint32_t result = pio_sm_get(pio2, SM);
        uint32_t flags = pio2->fdebug;
        if (flags & over) { fault = "TX backlog"; break; }
        if ((pio0->fdebug | flags) & stall) { fault = "RX overflow"; break; }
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
        uint16_t addr = low >> A2EXT_GPIO_ADDR_BASE;
        if (!(low & (1u << A2EXT_GPIO_RES_N)) || !(early & (1u << A2EXT_GPIO_RES_N))) {
            owned = false;
            a2ext_slot_set_owned(&policy, false);
            continue;
        }
        // Keep unrelated queue loads out of consecutive ROM fetches.
        // The terminal also reads $C000 before polling the status register.
        if (addr < 0xc090 || addr > 0xcfff) {
            refresh_mail(&replies);
            continue;
        }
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
            if (!(low & (1u << A2EXT_GPIO_DEVSEL_N)) && (addr & 15) <= 1) {
                bool status = addr & 1;
                if (read) {
                    count(status ? &status_reads : &data_reads);
                    if (!drove) record_miss(&reg_missed);
                } else if (!status) {
                    count(&data_writes);
                    uint8_t byte = result >> 8;
                    if (!mail_write(&from_apple, &byte, 1)) count(&rx_drops);
                } else {
                    a2ext_irq(false);
                    a2ext_nmi(false);
                }
                prepare_mail(&replies, read && drove && !status);
            }
            continue;
        }
        bool selected;
        if (addr < 0xc800) {
            atomic_store_explicit(&last_slot, low, memory_order_relaxed);
            count(&slot_cycles);
            if (iosel && !owned) {
                owned = true;
                a2ext_slot_set_owned(&policy, true);
            }
            if (iosel) {
                atomic_store_explicit(&last_iosel, addr, memory_order_relaxed);
                count(&iosel_cycles);
            }
            selected = iosel;
        } else {
            selected = owned && strobe;
        }
        if (!read) continue;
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
            if (!drove) record_miss(&missed);
        }
        if (drove) count(&rom_driven);
    }
stop:
    for (uint pin = A2EXT_GPIO_D0; pin <= A2EXT_GPIO_D7; ++pin) {
        gpio_set_dir(pin, GPIO_IN);
        gpio_set_function(pin, GPIO_FUNC_SIO);
    }
    rom_bus_release();
    a2ext_slot_set_owned(&policy, false);
    atomic_store(&started, false);
    return fault;
}

void rom_worker(void) {
    prepare_rom(&replies, firmware_rom);
    for (;;) {
        while (!atomic_load(&requested)) tight_loop_contents();
        atomic_store(&acknowledged, true);
        const char *fault = demo_bus_run();
        if (fault) {
            a2ext_irq(false);
            a2ext_nmi(false);
            atomic_store(&failure, fault);
        }
        while (atomic_load(&requested)) tight_loop_contents();
        atomic_store(&failure, NULL);
        atomic_store(&acknowledged, false);
    }
}
