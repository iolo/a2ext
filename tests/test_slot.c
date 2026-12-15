#include <assert.h>
#include <stdio.h>
#include "slot_policy.h"
#include "../fw/a2ext-demo/bus.h"

static void test_rom_read(void) {
    const uint32_t read = 1u << A2EXT_GPIO_RWB;
    const uint32_t run = 1u << A2EXT_GPIO_RES_N;
    const uint32_t phi = 1u << A2EXT_GPIO_PHI0;
    const uint32_t slot = 1u << A2EXT_GPIO_IOSEL_N;
    const uint32_t expansion = 1u << A2EXT_GPIO_IOSTRB_N;
    for (unsigned addr = 0; addr <= 0xffff; ++addr) {
        uint32_t early = (addr << A2EXT_GPIO_ADDR_BASE) | read | run | phi |
                         slot | expansion | (1u << A2EXT_GPIO_DEVSEL_N);
        unsigned expected = 0;
        if (addr >= 0xc100 && addr <= 0xc7ff) expected = SLOT_READ;
        if (addr >= 0xc090 && addr <= 0xc0ff && (addr & 15) < 2) expected = REG_READ;
        assert(demo_candidate(early, false) == expected);
        if (addr >= 0xc800 && addr <= 0xcffe) expected = EXP_READ;
        assert(demo_candidate(early, true) == expected);
        assert(!demo_candidate(early & ~phi, true));
        assert(!demo_candidate(early & ~read, true));
        assert(!demo_candidate(early & ~run, true));
    }
}

static void test_overlap(void) {
    uint32_t rom = (0xc700u << 2) | (1u << 18);
    uint32_t reg = 0xc0f0u << 2;
    for (unsigned gpio = 16; gpio < 32; gpio++) {
        uint32_t bit = 1u << gpio;
        bool control = (gpio >= 18 && gpio <= 22) || gpio == 24;
        assert(!!(demo_overlap_mask(rom) & bit) == control);
        assert(!!(demo_overlap_mask(reg) & bit) == (control || gpio >= 26));
        assert(!!(demo_overlap_mask(reg | (1u << 19)) & bit) == control);
        assert(!!(demo_overlap_mask(reg | (1u << 18)) & bit) == control);
    }
}

int main(void) {
    test_overlap();
    test_rom_read();
    a2ext_slot_policy_t s = {0};
    a2ext_cycle_t c = {.address=0xc800, .read=true, .iostrb=true};
    assert(!a2ext_slot_selected(&s,&c));
    c=(a2ext_cycle_t){.address=0xc700,.read=true,.iosel=true};
    assert(a2ext_slot_selected(&s,&c) && s.c800_owned);
    c=(a2ext_cycle_t){.address=0x2000,.read=true};
    assert(!a2ext_slot_selected(&s,&c) && a2ext_slot_owned(&s));
    c=(a2ext_cycle_t){.address=0xc800,.read=true,.iostrb=true};
    assert(a2ext_slot_selected(&s,&c));
    c.address=0xcfff;
    assert(!a2ext_slot_selected(&s,&c) && !s.c800_owned);
    c.address=0xc800;
    assert(!a2ext_slot_selected(&s,&c));
    c=(a2ext_cycle_t){.address=0xc700,.read=true,.iosel=true};
    assert(a2ext_slot_selected(&s,&c) && a2ext_slot_owned(&s));
    c.reset=true;
    assert(!a2ext_slot_selected(&s,&c) && !a2ext_slot_owned(&s));
    c=(a2ext_cycle_t){.address=0xc800,.read=true,.iostrb=true};
    assert(!a2ext_slot_selected(&s,&c));
    c=(a2ext_cycle_t){.address=0xc300,.read=true,.iosel=true};
    assert(a2ext_slot_selected(&s,&c));
    c=(a2ext_cycle_t){.address=0xc600,.read=true};
    assert(!a2ext_slot_selected(&s,&c) && a2ext_slot_owned(&s));
    c=(a2ext_cycle_t){.address=0xc800,.read=true};
    assert(!a2ext_slot_selected(&s,&c) && a2ext_slot_owned(&s));
    c.iostrb=true;
    assert(a2ext_slot_selected(&s,&c));
    c=(a2ext_cycle_t){.address=0xcfff,.read=false};
    assert(!a2ext_slot_selected(&s,&c) && !a2ext_slot_owned(&s));
    c=(a2ext_cycle_t){.address=0xc0f0,.read=false,.devsel=true};
    assert(a2ext_slot_selected(&s,&c));
    c.address=0x2000; /* Even a bogus select must not authorize ordinary RAM. */
    assert(!a2ext_slot_selected(&s,&c));
    puts("slot policy: selection, C800 ownership, CFFF release, and unrelated accesses passed");
}
