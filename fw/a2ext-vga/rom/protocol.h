#pragma once
#include "bus.h"

// The late PIO comparison still requires the physical select signals.
static inline uint32_t vga_candidate(uint32_t pins, bool owned) {
    uint16_t a = pins >> A2EXT_GPIO_ADDR_BASE;
    if (a >= 0xc100) return demo_candidate(pins, owned);
    const uint32_t required = (1u << A2EXT_GPIO_RES_N) | (1u << A2EXT_GPIO_PHI0) |
                              (1u << A2EXT_GPIO_RWB);
    return a >= 0xc090 && (a & 15) == 5 && (pins & required) == required ? REG_READ : 0;
}

static inline int vga_register(const a2ext_cycle_t *c) {
    if (c->read || c->reset) return -1;
    if (c->devsel && c->address >= 0xc090 && c->address < 0xc100) return c->address & 15;
    if (c->address == 0xc021) return 6;
    if (c->address == 0xc02a) return 7;
    return -1;
}

// Pack the ROM byte and late PIO match bits once. Each response has only
// 33 PIO ticks from the early sample to PULL, including FIFO access.
typedef struct { uint32_t word[4096]; } vga_replies_t;
#define VGA_REQUIRED ((1u << A2EXT_GPIO_RES_N) | (1u << A2EXT_GPIO_PHI0) | (1u << A2EXT_GPIO_RWB))
static inline void vga_prepare_replies(vga_replies_t *r, const uint8_t *rom) {
    for (unsigned i=0; i<4096; ++i) {
        uint32_t pins = VGA_REQUIRED | ((0xc000u + i) << A2EXT_GPIO_ADDR_BASE);
        unsigned type = vga_candidate(pins, true);
        r->word[i] = (type == SLOT_READ || type == EXP_READ) ? (uint32_t)rom[i]<<24 | type : type;
    }
}

static inline uint32_t vga_reply(const vga_replies_t *r, uint32_t pins, bool owned) {
    const uint32_t mask = VGA_REQUIRED | (0xf000u << A2EXT_GPIO_ADDR_BASE);
    if ((pins & mask) != (VGA_REQUIRED | (0xc000u << A2EXT_GPIO_ADDR_BASE))) return 0;
    unsigned i = (pins >> A2EXT_GPIO_ADDR_BASE) & 4095;
    if (i >= 0x800 && !owned) return 0;
    return r->word[i];
}
