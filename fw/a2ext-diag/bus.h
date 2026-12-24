#pragma once
#include "a2ext.h"
#include "a2ext_pins.h"

void rom_set_enabled(bool enabled);
bool rom_enabled(void);
const char *rom_fault(void);
bool demo_bus_started(void);
bool demo_slot_selected(void);
void rom_worker(void);
typedef struct {
    uint32_t cycles, rom_reads, queued, driven, late_diff, missed;
    uint32_t slot_cycles, iosel_cycles, last_slot, last_iosel;
    uint32_t c8_reads, c8_strobes, c8_owned, c8_queued, c8_driven, releases, rx_drops;
    uint32_t status_reads, data_reads, data_writes, reg_missed, late_tx;
} demo_rom_stats_t;
demo_rom_stats_t demo_rom_stats(void);

// PIO compares /RES, PHI0, /IOSTRB, /IOSEL, /DEVSEL and R/W in that order.
enum { SLOT_READ = 0x3b, EXP_READ = 0x37, REG_READ = 0x3d };

static inline uint32_t demo_candidate(uint32_t early, bool owned) {
    const uint32_t required = (1u << A2EXT_GPIO_RES_N) | (1u << A2EXT_GPIO_PHI0) |
                              (1u << A2EXT_GPIO_RWB);
    if ((early & required) != required) return 0;
    uint16_t addr = early >> A2EXT_GPIO_ADDR_BASE;
    if (addr >= 0xc100 && addr < 0xc800) return SLOT_READ;
    if (addr >= 0xc800 && addr < 0xcfff && owned) return EXP_READ;
    if (addr >= 0xc090 && addr <= 0xc0ff && (addr & 15) <= 1) return REG_READ;
    return 0;
}

// Compare GPIO18..31 at tick 45. D0..5 matter only for register writes.
static inline uint32_t demo_overlap_mask(uint32_t pins) {
    uint32_t mask = (1u << A2EXT_GPIO_RWB) | (1u << A2EXT_GPIO_PHI0) |
        (1u << A2EXT_GPIO_RES_N) | (1u << A2EXT_GPIO_DEVSEL_N) |
        (1u << A2EXT_GPIO_IOSEL_N) | (1u << A2EXT_GPIO_IOSTRB_N);
    uint16_t addr = pins >> A2EXT_GPIO_ADDR_BASE;
    if (addr >= 0xc090 && addr <= 0xc0ff &&
        !(pins & ((1u << A2EXT_GPIO_RWB) | (1u << A2EXT_GPIO_DEVSEL_N))))
        mask |= 0x3fu << A2EXT_GPIO_D0;
    return mask;
}
