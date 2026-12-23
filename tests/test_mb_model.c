#include "mb_core.h"
#include "prototype.h"
#include "audio_check.h"
#include "pad_check.h"
#include <assert.h>
#include <stdio.h>

uint64_t host_time;

#ifdef MB_CHECK
#include "speech_check.h"
mb_speech_check_t mb_speech_check;

static unsigned check_speech_pcm(const int16_t *pcm) {
    unsigned audible = 0;
    for (unsigned i = 0; i < 128; i += 2) {
#ifdef MB_SPEECH_LEFT_ONLY
        assert(pcm[i+1] == 0);
#else
        assert(pcm[i+1] == pcm[i]);
#endif
        audible += pcm[i] != 0;
    }
    return audible;
}

#ifdef MB_SPEECH_REFERENCE
static void pad_test(mb_speech_check_t *c) {
    static int16_t samples[MB_CLIP_FRAMES];
    static uint32_t rx[MB_RX_WORDS];
    int16_t pcm[2];
    for (unsigned i = 0; i < MB_CLIP_FRAMES; ++i) {
        assert(mb_replay_block(c, pcm, 1));
        samples[i] = pcm[0];
    }
    assert(!mb_replay_block(c, pcm, 1));
    assert(!mb_pad_match(samples, rx));
    for (unsigned parity = 0; parity < 2; ++parity) {
        unsigned offset = parity ? MB_RX_WORDS - MB_CLIP_FRAMES / 2 : 137;
        memset(rx, 0, sizeof rx);
        for (unsigned i = 0; i < MB_CLIP_FRAMES / 2; ++i)
            rx[offset+i] = (uint32_t)samples[2*i+parity] << 16;
        assert(mb_pad_match(samples, rx));
        rx[offset+9000] ^= 1u << 22;
        assert(!mb_pad_match(samples, rx));
        rx[offset+9000] ^= (1u << 22) | 1u;
        assert(!mb_pad_match(samples, rx));
    }
}
#endif

static void speech_replay_test(void) {
    mb_speech_check_t *c = &mb_speech_check;
    assert(mb_start_replay(c) == 4);
#ifdef MB_SPEECH_REFERENCE
    int16_t empty[2];
    for (unsigned i = 0; i < 88200; ++i) {
        assert(mb_replay_block(c, empty, 1));
        assert(!empty[0] && !empty[1]);
    }
    pad_test(c);
#endif
    ssi263_process_events(&mb_ssi263, 0); // consume the preceding slot reset
    ssi263_bus_write(0x40, 0xc0);
    ssi263_bus_write(0x43, 0x7b);
    ssi263_bus_write(0x42, 0xb8);
    ssi263_bus_write(0x41, 0x52);
    for (unsigned i = 0; i < 18; ++i) {
        ssi263_bus_write(0x40, 0x60);
        ssi263_process_events(&mb_ssi263, i * 62000);
    }
    int16_t pcm[128];
    unsigned live = 0;
    for (unsigned block = 0; block < 32; ++block) {
        mb_core_produce_pcm(pcm, 64);
        live += check_speech_pcm(pcm);
#ifdef MB_COMPARE_PCM
        mb_record_block(c, pcm, 64);
#endif
    }
    assert(live > 500);
    ssi263_bus_write(0x43, 0x80);
    ssi263_process_events(&mb_ssi263, 1116000);
    mb_core_reset();
    ssi263_process_events(&mb_ssi263, 1200000);
    uint32_t ca1 = mb_ssi263.ca1_word;
#ifdef MB_COMPARE_PCM
    assert(c->saved_frames == 2048);
#ifdef MB_SPEECH_REFERENCE
    assert(mb_start_replay(c) == 3); // 18 snapshots with different data
#else
    assert(mb_start_replay(c) == 2); // deliberately short live recording
#endif
    unsigned original = 0;
    for (unsigned i = 0; i < 88200; ++i) {
        assert(mb_replay_block(c, pcm, 1));
        assert(pcm[1] == 0);
        assert(pcm[0] == (i < 2048 ? c->left[c->saved_bank][i] : 0));
        original += pcm[0] != 0;
    }
    assert(original == live);
#else
    assert(mb_start_replay(c) == 1);
#endif
    unsigned frames = 0, audible = 0;
    while (mb_replay_block(c, pcm, 64)) {
        audible += check_speech_pcm(pcm);
        frames += 64;
        assert(frames < 55000);
    }
    assert(frames > 47000 && audible > 10000);
    assert(mb_ssi263.ca1_word == ca1 && mb_ssi263.power_down);
#ifdef MB_SPEECH_REFERENCE
#ifdef MB_CLOCK_TEST
    mb_clock_trial_t trial = {0};
    uint32_t start = UINT32_MAX - 3000000;
    const uint32_t times[] = {0, 2000000, 3500000, 3700000, 4000000, 6000000};
    static int16_t first[52980];
    for (unsigned step = 0; step < 6; ++step) {
        uint32_t now = start + times[step];
        assert(!mb_clock_step(&trial, c, now - 1, step != 0));
        assert(mb_clock_step(&trial, c, now, step == 0));
        assert(trial.stage == (step + 1) % 6);
        unsigned n = 0;
        while (mb_replay_block(c, pcm, 1)) {
            assert(n < 52980 && !pcm[1]);
            if (!step) first[n] = pcm[0];
            else assert(pcm[0] == first[n]);
            ++n;
        }
        assert(n == ((step == 0 || step == 1 || step == 4) ? 52980u : 0u));
    }
#endif
    assert(frames == 52992);
    c->saved = c->playback;
    assert(mb_start_replay(c) == 1);
    c->saved.regs[17][4] ^= 1;
    assert(mb_start_replay(c) == 3);
    c->saved = c->playback;
    c->saved.mode = 2;
    assert(mb_start_replay(c) == 3);
    c->saved.count--;
    assert(mb_start_replay(c) == 2);
#elif defined(MB_COMPARE_PCM)
    c->saved_frames = 48000;
    assert(mb_start_replay(c) == 1);
    c->saved_frames = 60000;
    assert(mb_start_replay(c) == 3);
#else
    c->saved.elapsed = 10000;
    assert(mb_start_replay(c) == 2);
    c->saved.count = 1;
    assert(mb_start_replay(c) == 3);
#endif
}
#endif

static void write_ay(unsigned base, uint8_t reg, uint8_t value) {
    mb_core_bus_write(base + REG_ORA, reg);
    mb_core_bus_write(base + REG_ORB, 7);
    mb_core_bus_write(base + REG_ORB, 4);
    mb_core_bus_write(base + REG_ORA, value);
    mb_core_bus_write(base + REG_ORB, 6);
    mb_core_bus_write(base + REG_ORB, 4);
}

static void channel_test(unsigned chip) {
    unsigned base = chip << 7;
    mb_core_bus_write(base + REG_DDRA, 255);
    mb_core_bus_write(base + REG_DDRB, 255);
    // Replay checkout.bas, including the transition from output to input.
    mb_core_bus_write(base + REG_ORB, 0);
    mb_core_bus_write(base + REG_ORB, 4);
    uint8_t period = chip ? 73 : 145;
    write_ay(base, 0, period);
    write_ay(base, 1, 0);
    write_ay(base, 7, 62);
    write_ay(base, 8, 12);
    mb_core_bus_write(base + REG_ORA, 0);
    mb_core_bus_write(base + REG_ORB, 7);
    mb_core_bus_write(base + REG_ORB, 4);
    mb_core_bus_write(base + REG_DDRA, 0);
    mb_core_bus_write(base + REG_ORB, 5);
    assert(via6522_peek(&mb_vias[chip], base + REG_ORA) == period);
    via6522_finish_read(&mb_vias[chip], base + REG_ORA);
    mb_core_bus_write(base + REG_ORB, 4);
    mb_core_bus_write(base + REG_DDRA, 255);
    mb_core_task();
    int16_t frames[512 * 2];
    mb_core_produce_pcm(frames, 512);
    assert(mb_core_get_ay_reg(chip, 0) == period);
    assert(mb_core_get_ay_reg(chip, 1) == 0);
    assert(mb_core_get_ay_reg(chip, 7) == 62);
    assert(mb_core_get_ay_reg(chip, 8) == 12);
    int peak = 0;
    uint8_t level = 0;
    for (unsigned i = 0; i < 512; i++) {
        int sample = frames[2*i + chip];
        level = mb_peak(level, sample);
        for (int swap = 0; swap <= 1; ++swap) {
            uint32_t word = mb_pack(frames[2*i], frames[2*i+1], swap);
            int16_t pair[] = {(int16_t)(word >> 16), (int16_t)word};
            assert(pair[chip ^ swap] == sample);
            assert(pair[chip ^ swap ^ 1] == 0);
        }
        if (sample > peak) peak = sample;
        assert(frames[2*i + 1 - chip] == 0);
    }
    assert(peak > 100 && level > 0);
    write_ay(base, 8, 0);
    mb_core_task();
    // Allow the DC filter and idle optimization to settle between chips.
    for (unsigned i = 0; i < 4; ++i) mb_core_produce_pcm(frames, 512);
    for (unsigned i = 0; i < 1024; ++i) assert(frames[i] == 0);
}

// Exercise both VIA windows in Tune Test order, including Timer 1 IRQ
// acknowledgement. Host tests cannot verify the carrier's physical /IRQ.
static void via_test(unsigned chip) {
    unsigned base = chip << 7;
    via6522_t *via = &mb_vias[chip];
    for (unsigned i = 0; i < 256; ++i) {
        mb_core_bus_write(base + REG_DDRB, i);
        mb_core_bus_write(base + REG_DDRA, i ^ 255);
        assert(via6522_peek(via, REG_DDRB) == i);
        assert(via6522_peek(via, REG_DDRA) == (i ^ 255));
    }
    mb_core_bus_write(base + REG_T1LH, 0x69);
    mb_core_bus_write(base + REG_IFR, 0xe0);
    mb_core_bus_write(base + REG_IER, 0xe0);
    mb_core_bus_write(base + REG_IER, 0x1f);
    assert(via6522_peek(via, REG_T1LH) == 0x69);
    assert(via6522_peek(via, REG_IER) == 0xe0);
    mb_core_bus_write(base + REG_IER, 0x7f);
    mb_core_bus_write(base + REG_T1CL, 1);
    mb_core_bus_write(base + REG_T1CH, 1);
    mb_core_bus_write(base + REG_ACR, 0);
    mb_core_bus_write(base + REG_IER, 0xc0);
    for (unsigned i = 0; i < 0x103; ++i) mb_core_tick_phi0();
    assert(mb_diag.irq_line_asserted);
    assert(via6522_peek(via, REG_IFR) == 0xc0);
    assert(via6522_peek(&mb_vias[chip ^ 1], REG_IFR) == 0);
    mb_core_bus_write(base + REG_IFR, 0xc0);
    assert(mb_core_update_irq());
    assert(!mb_diag.irq_line_asserted);
    mb_core_bus_write(base + REG_IER, 0x7f);
}

static void timer_probe(unsigned chip) {
    via6522_t *via = &mb_vias[chip];
    unsigned base = chip << 7;
    // mb-audit T6522_A reads the counter after six complete cycles.
    static const uint8_t expected[] = {0, 1, 0, 2, 4, 255, 0, 1};
    for (unsigned n = 0; n < 8; ++n) {
        mb_core_bus_write(base + REG_T1CL, n);
        mb_core_bus_write(base + REG_T1CH, 0);
        for (unsigned i = 0; i < 6; ++i) mb_core_tick_phi0();
        assert(via6522_peek(via, REG_T1CL) == expected[n]);
    }
    // MegaAudio detection uses N=6 and checks which instruction takes IRQ.
    mb_core_bus_write(base + REG_IER, 0xc0);
    mb_core_bus_write(base + REG_T1CL, 6);
    mb_core_bus_write(base + REG_T1CH, 0);
    for (unsigned i = 0; i < 6; ++i) mb_core_tick_phi0();
    assert(!mb_core_get_irq() && via->t1_counter == 0);
    assert(mb_core_tick_phi0() && mb_diag.irq_line_asserted);
    assert(via->t1_counter == 0xffff);
    mb_core_tick_phi0();
    assert(via->t1_counter == 6);
    mb_core_bus_write(base + REG_IFR, 0x40);
    assert(mb_core_update_irq() && !mb_core_get_irq());
    for (unsigned i = 0; i < 7; ++i) mb_core_tick_phi0();
    assert(!mb_core_get_irq());
    mb_core_bus_write(base + REG_T1CL, 255);
    mb_core_bus_write(base + REG_T1CH, 255);
    mb_core_tick_phi0();
    assert(via->t1_counter == 0xfffe);
    mb_core_bus_write(base + REG_IER, 0x7f);
}

// mb-audit v1.60 T6522_4. The bus samples before ticking the read cycle.
static void timer2_probe(unsigned chip) {
    via6522_t *via = &mb_vias[chip];
    unsigned base = chip << 7;
    mb_core_bus_write(base + REG_T2CL, 0xff);
    mb_core_bus_write(base + REG_T2CH, 0xff);
    mb_core_tick_phi0();
    assert(via->t2_counter == 0xfffe);
    mb_core_bus_write(base + REG_T2CH, 0);
    // JSR (6), LDY zp (3), DEY (2), first three cycles of LDA abs,Y.
    for (unsigned i = 0; i < 14; ++i) mb_core_tick_phi0();
    unsigned value = via6522_peek(via, REG_T2CL);
    if (value != 0xf1) fprintf(stderr, "T2 expected F1, actual %02X\n", value);
    assert(value == 0xf1);
    mb_core_bus_write(base + REG_IER, 0xa0);
    for (unsigned i = 0; i < 0xf1; ++i) mb_core_tick_phi0();
    assert(via->t2_counter == 0 && !mb_core_get_irq());
    assert(mb_core_tick_phi0() && mb_diag.irq_line_asserted);
    assert(via->t2_counter == 0xffff);
    via6522_finish_read(via, REG_T2CL);
    assert(mb_core_update_irq() && !mb_core_get_irq());
    mb_core_bus_write(base + REG_IER, 0x7f);
}

static void underflow_read_test(void) {
    // Stress v1.60 11:0A:02 with both timers expiring on the same cycle.
    for (unsigned repeat = 0; repeat < 256; ++repeat) {
        for (unsigned base = 0; base <= 128; base += 128) {
            mb_core_bus_write(base + REG_T1CL, 5);
            mb_core_bus_write(base + REG_T1CH, 0);
        }
        for (unsigned i = 0; i < 6; ++i) {
            mb_core_tick_phi0_fast();
            mb_core_apply_underflows();
            int irq = -1;
            while (mb_core_tick_step(&irq)) {}
        }
        for (unsigned chip = 0; chip < 2; ++chip) {
            assert(via6522_peek(&mb_vias[chip], REG_T1CL) == 0xff);
            assert(mb_vias[chip].ifr & 0x40);
        }
    }
    // An acknowledged read on the underflow cycle clears only the old flag.
    mb_core_bus_write(REG_T1CL, 0);
    mb_core_bus_write(REG_T1CH, 0);
    mb_core_tick_phi0_fast();
    via6522_finish_read(&mb_vias[0], REG_T1CL);
    int irq = -1;
    while (mb_core_tick_step(&irq)) {}
    assert(mb_vias[0].ifr & 0x40);
    mb_core_reset();
}

// mb-audit v1.60 T6522_F reads IFR on cycle 17 after writing T1CH.
// The IER write completes at cycle 10. Peek precedes the cycle 17 tick.
static void ifr_boundary_test(unsigned chip) {
    unsigned base = chip << 7;
    via6522_t *via = &mb_vias[chip];
    for (int n = 16; n >= 15; --n) {
        mb_core_bus_write(base + REG_T1CL, n);
        mb_core_bus_write(base + REG_T1CH, 0);
        mb_core_update_irq();
        for (unsigned cycle = 1; cycle <= 16; ++cycle) {
            int irq = -1;
            mb_core_tick_phi0_fast();
            while (mb_core_tick_step(&irq)) {}
            if (cycle == 10) {
                mb_core_bus_write(base + REG_IER, 0xc0);
                mb_core_update_irq();
            }
            assert((irq == 1) == (cycle == 16 && n == 15));
        }
        assert(via6522_peek(via, REG_IFR) == (n == 15 ? 0xc0 : 0));
        mb_core_tick_phi0_fast();
        via6522_finish_read(via, REG_IFR);
        int irq = -1;
        while (mb_core_tick_step(&irq)) {}
        assert(via6522_peek(via, REG_IFR) == 0xc0);
    }
    mb_core_reset();
}

// mb-audit v1.60 T6522_14 subtest 2. T1 runs every other cycle.
// IER and IFR writes land 10 and 18 cycles after loading T2.
static void four_timer_test(unsigned count) {
    mb_core_reset();
    for (unsigned base = 0; base <= 128; base += 128) {
        mb_core_bus_write(base + REG_ACR, 0x40);
        mb_core_bus_write(base + REG_T1CL, 0);
        mb_core_bus_write(base + REG_T1CH, 0);
        mb_core_bus_write(base + REG_T2CL, count);
        mb_core_bus_write(base + REG_T2CH, 0);
        for (unsigned cycle = 1; cycle <= 18; ++cycle) {
            int irq = -1;
            unsigned reg = base + (cycle == 10 ? REG_IER : REG_IFR);
            bool write = cycle == 10 || cycle == 18;
            bool defer = mb_defer_events(write, false, reg);
            mb_core_tick_phi0_fast();
            if (!defer) while (mb_core_tick_step(&irq)) {}
            if (write) mb_core_bus_write(reg, 0xe0);
            if (defer) while (mb_core_tick_step(&irq)) {}
            if (write) mb_core_update_irq();
        }
    }
    mb_core_tick_phi0();
    for (unsigned chip = 0; chip < 2; ++chip) {
        unsigned flags = via6522_peek(&mb_vias[chip], REG_IFR);
        assert(flags == (count == 0x11 ? 0xe0 : 0xc0));
        mb_core_bus_write((chip << 7) + REG_IER, 0x60);
        mb_core_update_irq();
        assert(mb_diag.irq_line_asserted == (chip == 0));
    }
    mb_core_reset();
}

// mb-audit T6522_15: a latch-only write acknowledges a fired one-shot
// without starting a second one, even when the latch now holds zero.
static void timer1_latch_test(unsigned chip) {
    unsigned base = chip << 7;
    via6522_t *via = &mb_vias[chip];
    mb_core_reset();
    mb_core_bus_write(base + REG_ACR, 0);
    mb_core_bus_write(base + REG_T1CL, 1);
    mb_core_bus_write(base + REG_T1CH, 0);
    for (unsigned i = 0; i < 12; ++i) mb_core_tick_phi0();
    mb_core_bus_write(base + REG_T1CL, 0);
    assert(via6522_peek(via, REG_IFR) == 0x40);
    mb_core_bus_write(base + REG_T1LL, 0);
    assert(via6522_peek(via, REG_IFR) == 0x40);
    mb_core_bus_write(base + REG_T1LH, 0);
    assert(via6522_peek(via, REG_IFR) == 0);
    for (unsigned i = 0; i < 16; ++i) mb_core_tick_phi0();
    assert(via6522_peek(via, REG_IFR) == 0);
    // A counter-high write rearms. A subsequent latch write must leave it armed.
    mb_core_bus_write(base + REG_T1CH, 0);
    mb_core_bus_write(base + REG_T1LH, 0);
    mb_core_tick_phi0();
    assert(via6522_peek(via, REG_IFR) == 0x40);
    mb_core_reset();
}

// mb-audit TestAYLatchAddress: an AY reset invalidates the selected
// register. A write before the next latch must not reach the synthesizer.
static void ay_reset_test(unsigned chip) {
    unsigned base = chip << 7;
    via6522_t *via = &mb_vias[chip];
    mb_core_bus_write(base + REG_DDRB, 7);
    mb_core_bus_write(base + REG_DDRA, 255);
    write_ay(base, 2, 0x11);
    mb_core_bus_write(base + REG_ORB, 0);
    mb_core_bus_write(base + REG_ORB, 4);
    uint32_t head = mb_audio_queues[chip].head;
    mb_core_bus_write(base + REG_ORA, 0x42);
    mb_core_bus_write(base + REG_ORB, 6);
    mb_core_bus_write(base + REG_ORB, 4);
    mb_core_bus_write(base + REG_DDRA, 0);
    mb_core_bus_write(base + REG_ORB, 5);
    uint8_t unselected = via6522_peek(via, REG_ORA);
    mb_core_bus_write(base + REG_ORB, 4);
    for (unsigned reg = 0; reg < 14; ++reg) {
        mb_core_bus_write(base + REG_DDRA, 255);
        mb_core_bus_write(base + REG_ORA, reg);
        mb_core_bus_write(base + REG_ORB, 7);
        mb_core_bus_write(base + REG_ORB, 4);
        mb_core_bus_write(base + REG_DDRA, 0);
        mb_core_bus_write(base + REG_ORB, 5);
        uint8_t value = via6522_peek(via, REG_ORA);
        if (value) fprintf(stderr, "AY %u R%u expected 00, actual %02X\n", chip, reg, value);
        assert(value == 0);
        mb_core_bus_write(base + REG_ORB, 4);
    }
    assert(unselected == 0xff && mb_audio_queues[chip].head == head);
    mb_core_bus_write(base + REG_DDRA, 255);
    write_ay(base, 2, 0x42);
    assert(mb_audio_queues[chip].head == head + 1);
    mb_core_reset();
}

// mb-audit T263_1. Absolute indexed stores include a read cycle,
// whereas a 65C02 STA (zp),Y writes the target without reading it.
static void speech_timer_test(void) {
    mb_core_reset();
    for (unsigned off = 0x40; off < 0x80; ++off) {
        mb_vias[0].ifr = mb_vias[1].ifr = 0x7f;
        (void)ssi263_bus_read(off);
        if (mb_acknowledges_via(off))
            via6522_finish_read(&mb_vias[off >> 7], off);
        unsigned reg = off & 15;
        assert(mb_vias[0].ifr == (reg == 4 ? 0x3f : reg == 8 ? 0x5f : 0x7f));
        assert(mb_vias[1].ifr == 0x7f);
    }
    for (unsigned off = 0x44; off <= 0x48; off += 4) {
        mb_vias[0].ifr = 0x60;
        assert(!mb_defer_events(true, false, off));
        ssi263_bus_write(off, 0);
        assert(mb_vias[0].ifr == 0x60);
        assert(!mb_acknowledges_via(off + 0x60)); // check build diagnostics
    }
    mb_core_reset();
}

// A final fricative must release even when the host leaves amplitude high.
static void speech_release_test(void) {
    int16_t pcm[128];
    for (unsigned mode = 0; mode < 4; ++mode) {
        mb_core_reset();
        ssi263_process_events(&mb_ssi263, 0);
        ssi263_bus_write(0x40, mode << 6);
        ssi263_bus_write(0x43, 0x7b);
        ssi263_bus_write(0x42, 0xb8);
        ssi263_bus_write(0x41, 0x52);
        ssi263_bus_write(0x40, 0x70); // S
        ssi263_process_events(&mb_ssi263, 0);
        for (unsigned block = 0; block < 64; ++block) {
            if (block == 10) ssi263_tick(&mb_ssi263, 200000);
            mb_core_produce_pcm(pcm, 64);
            unsigned audible = 0;
            for (unsigned i = 0; i < 128; i += 2) {
                audible += pcm[i] != 0;
#ifdef MB_SPEECH_LEFT_ONLY
                assert(pcm[i+1] == 0);
#endif
            }
            if (block == 9 || block == 10 || !mode) assert(audible);
            if (block == 63 && mode) assert(!audible);
        }
        assert(ssi263_is_silent(&mb_ssi263) == (mode != 0));
        assert(mb_ssi263.ar_state == (mode != 0));
    }
    mb_core_reset();
    ssi263_process_events(&mb_ssi263, 0);
}

// T263_6: clearing VIA B CA1 alone must not repeat the interrupt.
// A register 1 acknowledgement lets the same phoneme complete again.
static void speech_irq_test(void) {
    mb_core_reset();
    ssi263_process_events(&mb_ssi263, 0);
    mb_core_ssi263_sync_ca1();
    mb_core_bus_write(0x80 + REG_PCR, 0x0c);
    mb_core_bus_write(0x80 + REG_IER, 0x82);
    ssi263_bus_write(0x43, 0x80);
    ssi263_bus_write(0x40, 0xc0);
    ssi263_bus_write(0x43, 0);
    ssi263_process_events(&mb_ssi263, 0);
    uint64_t period = ssi263_phoneme_duration_us(0xc0, 0, 3);
    uint64_t now = 0;
    for (unsigned i = 0; i < 4; ++i) {
        assert(ssi263_bus_read(0x40) == 0);
        ssi263_tick(&mb_ssi263, now + period - 1);
        assert(!mb_core_ssi263_sync_ca1());
        now += period;
        ssi263_tick(&mb_ssi263, now);
        assert(mb_core_ssi263_sync_ca1());
        assert(via6522_peek(&mb_vias[1], REG_IFR) == 0x82);
        mb_core_bus_write(0x80 + REG_IFR, 2);
        now += 300000;
        ssi263_tick(&mb_ssi263, now);
        assert(!mb_core_ssi263_sync_ca1());
        assert(ssi263_bus_read(0x40) == 0x80);
        ssi263_bus_write(0x41, 0);
        ssi263_process_events(&mb_ssi263, now);
        assert(!mb_core_ssi263_sync_ca1());
    }
    ssi263_bus_write(0x43, 0x80);
    ssi263_bus_write(0x41, 0);
    ssi263_process_events(&mb_ssi263, now);
    ssi263_tick(&mb_ssi263, now + period);
    assert(!mb_core_ssi263_sync_ca1());
    mb_core_reset();
}

// mb-audit 13:F1. Exercise independent latches with both timers pending.
static void via_reset_test(void) {
    for (unsigned chip = 0; chip < 2; ++chip) {
        unsigned base = chip << 7;
        assert(mb_vias[chip].t1_latch == 0xffff);
        mb_core_bus_write(base + REG_DDRB, 0xff);
        mb_core_bus_write(base + REG_DDRA, 0xff);
        mb_core_bus_write(base + REG_ACR, 0x40);
        mb_core_bus_write(base + REG_PCR, 0x0c);
        mb_core_bus_write(base + REG_IER, 0xe0);
        mb_core_bus_write(base + REG_T1CL, 0x34 + chip);
        mb_core_bus_write(base + REG_T1CH, 2 + chip);
        mb_core_bus_write(base + REG_T2CL, 0);
        mb_core_bus_write(base + REG_T2CH, 0);
    }
    for (unsigned cycle = 0; cycle < 900; ++cycle) mb_core_tick_phi0();
    assert(mb_diag.irq_line_asserted);
    for (unsigned chip = 0; chip < 2; ++chip)
        assert(via6522_peek(&mb_vias[chip], REG_IFR) == 0xe0);
    mb_core_reset();
    assert(!mb_diag.irq_line_asserted);
    for (unsigned chip = 0; chip < 2; ++chip) {
        via6522_t *via = &mb_vias[chip];
        assert(via6522_peek(via, REG_ACR) == 0);
        assert(via6522_peek(via, REG_PCR) == 0);
        assert(via6522_peek(via, REG_T1LL) == 0x34 + chip);
        assert(via6522_peek(via, REG_T1LH) == 2 + chip);
        assert(via6522_peek(via, REG_IER) == 0x80);
        assert(via6522_peek(via, REG_IFR) == 0);
        assert(via6522_peek(via, REG_DDRB) == 0);
        assert(via6522_peek(via, REG_ORB) == 0xff);
        assert(via6522_peek(via, REG_DDRA) == 0);
        assert(via6522_peek(via, REG_ORA) == 0xff);
    }
}

static void startup_audio_test(void) {
    mb_key_t key = {0};
    int16_t wave[MB_TONE_FRAMES], pcm[2 * MB_AUDIO_FRAMES];
    mb_init_tone(wave);
    unsigned live = 0, tone = 0;
    // With KEY released the idle synth must stay silent over a full tone period.
    for (unsigned i = 0; i < MB_TONE_FRAMES; ++i) {
        if (i % MB_AUDIO_FRAMES == 0) mb_core_produce_pcm(pcm, MB_AUDIO_FRAMES);
        unsigned pos = 2 * (i % MB_AUDIO_FRAMES);
        mb_output_t mode = mb_output_select(&key, false, i * 1000000u / MB_SAMPLE_RATE);
        assert(mode == MB_LIVE);
        live = mb_gain_step(live, mode == MB_LIVE);
        tone = mb_gain_step(tone, mode == MB_REFERENCE);
        assert(mb_output_sample(pcm[pos], wave[i], live, tone) == 0);
        assert(mb_output_sample(pcm[pos+1], wave[2*i % MB_TONE_FRAMES], live, tone) == 0);
    }
    assert(mb_output_sample(12000, 1024, live, tone) == 12000);
}

static void output_test(void) {
    mb_key_t key = {0};
    uint32_t t = UINT32_MAX - 12000u;
    assert(mb_output_select(&key, true, t) == MB_LIVE);
    assert(mb_output_select(&key, false, t + 5000) == MB_LIVE);
    assert(mb_output_select(&key, true, t + 6000) == MB_LIVE);
    assert(mb_output_select(&key, true, t + 25999) == MB_LIVE);
    assert(mb_output_select(&key, true, t + 26000) == MB_MUTE);
    assert(mb_output_select(&key, true, t + 1000000) == MB_MUTE);
    mb_output_t next[] = {MB_REFERENCE, MB_LIVE};
    unsigned live = 256, tone = 0;
    for (unsigned stage = 0; stage < 3; ++stage) {
        if (stage) {
            t += 1100000;
            mb_output_select(&key, false, t);
            mb_output_select(&key, false, t + 20000);
            mb_output_select(&key, true, t + 30000);
            assert(mb_output_select(&key, true, t + 50000) == next[stage-1]);
        }
        for (unsigned i = 0; i < 512; ++i) {
            live = mb_gain_step(live, key.output == MB_LIVE);
            tone = mb_gain_step(tone, key.output == MB_REFERENCE);
            assert(live + tone <= 256);
            if (i >= 255) {
                int sample = mb_output_sample(INT16_MIN, 1024, live, tone);
                assert(sample == (stage == 0 ? 0 : stage == 1 ? 1024 : INT16_MIN));
            }
        }
    }
}

int main(void) {
    output_test();
    // Every combination of late selects, phase, reset, direction and KEY.
    for (unsigned read = 0; read <= 1; ++read) {
        uint32_t early = (1u << A2EXT_GPIO_RES_N) | (read << A2EXT_GPIO_RWB);
        for (unsigned late = 0; late < 128; ++late) {
            bool expected = (late & ~0x20u) == (0x5au | read);
            assert(mb_slot_selected(early, late) == expected);
            assert(!mb_slot_selected(early & ~(1u << A2EXT_GPIO_RES_N), late));
        }
    }
    assert(mb_peak(0, INT16_MIN) == 255);
    mb_core_init();
    mb_core_audio_init();
    startup_audio_test();
    via_reset_test();
    // Powering up with /RES already high must work without a reset keypress.
    mb_reset_gate_t boot = {.reset_seen = true};
    for (unsigned i = 0; i < 32; ++i)
        assert(!mb_reset_ready(&boot, false, i & 1));
    assert(mb_reset_ready(&boot, false, false));

    mb_reset_gate_t gate = {0};
    for (unsigned i = 0; i < 100; ++i)
        assert(!mb_reset_ready(&gate, false, i & 1));
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        for (unsigned i = 0; i < 33; ++i)
            assert(!mb_reset_ready(&gate, true, i & 1));
        for (unsigned i = 0; i < 32; ++i) {
            assert(!mb_reset_ready(&gate, false, i & 1));
            assert(!mb_reset_ready(&gate, false, i & 1));
        }
    }
    assert(mb_reset_ready(&gate, false, false));
#ifdef MB_CHECK
    speech_replay_test();
#endif
    for (unsigned off = 0; off < 256; ++off) {
        bool lower = off >= 0x40 && off < 0x80;
        assert(mb_speech_window(off, true) == lower);
        assert(mb_speech_window(off, false) == (lower || off >= 0xc0));
    }
    speech_release_test();
    speech_irq_test();
    speech_timer_test();
    ay_reset_test(0);
    ay_reset_test(1);
    timer1_latch_test(0);
    timer1_latch_test(1);
    four_timer_test(0x10);
    four_timer_test(0x11);
    ifr_boundary_test(0);
    ifr_boundary_test(1);
    underflow_read_test();
    timer2_probe(0);
    timer2_probe(1);
    timer_probe(0);
    timer_probe(1);
    // mb-audit T6522_12 exercises both VIA windows with A4 high.
    for (unsigned off = 0; off < 256; ++off)
        assert(mb_via_window(off) == (off < 0x20 || (off >= 0x80 && off < 0xa0)));
    mb_core_bus_write(0x12, 0x55);
    mb_core_bus_write(0x92, 0xaa);
    assert(via6522_peek(&mb_vias[0], REG_DDRB) == 0x55);
    assert(via6522_peek(&mb_vias[1], REG_DDRB) == 0xaa);
    mb_core_bus_write(0x03, 0x69);
    mb_core_bus_write(0x83, 0x96);
    assert(via6522_peek(&mb_vias[0], 0x13) == 0x69);
    assert(via6522_peek(&mb_vias[1], 0x93) == 0x96);
    via_test(1);
    via_test(0);
    channel_test(0);
    channel_test(1);
    channel_test(1);
    channel_test(0);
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
