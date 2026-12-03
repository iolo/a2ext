#include "mb_core.h"
#include "prototype.h"
#include <assert.h>
#include <stdio.h>

uint64_t host_time;

static void write_ay(unsigned base, uint8_t reg, uint8_t value) {
    mb_core_bus_write(base + REG_ORA, reg);
    mb_core_bus_write(base + REG_ORB, 7);
    mb_core_bus_write(base + REG_ORB, 4);
    mb_core_bus_write(base + REG_ORA, value);
    mb_core_bus_write(base + REG_ORB, 6);
    mb_core_bus_write(base + REG_ORB, 4);
}

static void channel_test(unsigned chip) {
    mb_core_init();
    mb_core_audio_init();
    unsigned base = chip << 7;
    mb_core_bus_write(base + REG_DDRA, 255);
    mb_core_bus_write(base + REG_DDRB, 255);
    write_ay(base, 0, 145);
    write_ay(base, 7, 62);
    write_ay(base, 8, 12);
    mb_core_task();
    int16_t frames[512 * 2];
    mb_core_produce_pcm(frames, 512);
    int peak = 0;
    for (unsigned i = 0; i < 512; i++) {
        int sample = frames[2*i + chip];
        if (sample > peak) peak = sample;
        assert(frames[2*i + 1 - chip] == 0);
    }
    assert(peak > 100);
}

int main(void) {
    // Every combination of late selects, phase, reset, direction and KEY.
    for (unsigned read = 0; read <= 1; ++read) {
        uint32_t early = (1u << A2EXT_GPIO_RES_N) | (read << A2EXT_GPIO_RWB);
        for (unsigned late = 0; late < 128; ++late) {
            bool expected = (late & ~0x20u) == (0x5au | read);
            assert(mb_slot_selected(early, late) == expected);
            assert(!mb_slot_selected(early & ~(1u << A2EXT_GPIO_RES_N), late));
        }
    }
    channel_test(0);
    channel_test(1);
    via6522_t *via = &mb_vias[1];
    mb_core_bus_write(0x80 + REG_IER, 0xc0);
    mb_core_bus_write(0x80 + REG_T1CL, 2);
    mb_core_bus_write(0x80 + REG_T1CH, 0);
    for (unsigned i = 0; i < 8; ++i) mb_core_tick_phi0();
    assert(mb_core_get_irq());
    uint8_t value = via6522_peek(via, REG_T1CL);
    assert(value == (uint8_t)via->t1_counter);
    assert(mb_core_get_irq()); // a speculative or expired reply has no effect
    via6522_finish_read(via, REG_T1CL);
    assert(!mb_core_get_irq());
    puts("Mockingboard: two independent PCM channels, PHI0 timer IRQ and deferred read-clear passed");
}
