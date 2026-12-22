#include "prototype.h"
#include "hardware/gpio.h"
#include "a2ext.h"
#include "mb_core.h"
#include "hardware/clocks.h"
#ifdef MB_CHECK
#include "hardware/structs/busctrl.h"
#include "speech_check.h"
#endif
#include "pico/multicore.h"
#include <stdio.h>

static bool report_requested;
static void receive(uint32_t ch) {
    if (ch == '?') report_requested = true;
}

int main(void) {
#ifdef MB_CHECK
    // Experimental ROM clock. 2 CPU clocks per bus PIO tick instead of 1.19.
    set_sys_clock_khz(252000, true);
#else
    set_sys_clock_khz(150000, true);
#endif
    a2ext_init();
#ifdef MB_CHECK
    a2ext_led(true);
    sleep_ms(2); // Allow the KEY pull-up to settle before sampling.
#endif
    bool tones = a2ext_key_pressed();
    mb_core_init();
    mb_core_audio_init();
    mb_core_set_time_source(time_us_64);
    mb_audio_init();
    a2ext_on_receive(receive);
    if (!tones) {
#ifdef MB_CHECK
        // The slot reply has a fixed deadline. Audio DMA has FIFO slack.
        hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
#endif
        multicore_launch_core1(mb_bus_run);
    }

#ifdef MB_CHECK
    uint32_t start = time_us_32(), last_dma = start, blocks = 0;
    bool startup = true, key_down = false;
#ifdef MB_CLOCK_TEST
    mb_clock_trial_t trial = {0};
#else
    uint32_t replay_start = 0;
    unsigned replay_code = 0;
#endif
#ifdef MB_QUIET_START
    const bool check_tones = tones; // Only KEY mode generates the test pattern.
#else
    const bool check_tones = true;
#endif
    unsigned audio_check = check_tones ? 6 : 0;
#endif
    char report[144] = "";
    unsigned pos = 0;
    for (;;) {
        mb_core_task();
#ifdef MB_CHECK
        uint32_t now = time_us_32();
        uint32_t elapsed = now - start;
        if (startup) {
            if (check_tones) audio_check = mb_audio_check(tones);
            if (elapsed >= 4000000u) startup = false;
        }
        unsigned mask = tones ? 3u : (startup && check_tones) ? (elapsed < 2000000u ? 1u : 2u) : 0u;
        mb_audio_poll(mask);
        if (blocks != mb_audio_blocks()) {
            blocks = mb_audio_blocks();
            last_dma = now;
        }
        unsigned code = !mb_audio_enabled() ? 2 :
                        now - last_dma > 50000u ? 5 :
                        audio_check ? audio_check :
                        tones ? 0 :
                        mb_bus_fault || !mb_bus_running ? 3 :
                        mb_missed_reads ? 4 : mb_saw_write ? 0 : 1;
        // One group per 2 seconds. Keep the LED lit during the startup interval.
        unsigned phase = (elapsed % 2000000u) / 125000u;
        bool pulse = code ? phase < 2 * code && !(phase & 1) : phase < 8;
        // Stretch the fourth flash if a VIA interrupt flag read missed.
        if (code == 4 && mb_missed_ifr && phase >= 6 && phase < 10) pulse = true;
#ifdef MB_RECOVER_SLOT
        // Keep evidence until power-off, even after subsequent host resets.
        // KEY playback status below still takes priority.
        if (mb_slot_recovered && mb_bus_running && !mb_bus_fault)
            pulse = phase < 4 || (phase >= 6 && phase < 10);
#endif
        bool key = a2ext_key_pressed();
#ifdef MB_CLOCK_TEST
        bool tap = !startup && !tones && key && !key_down;
        key_down = key;
        if (mb_clock_step(&trial, &mb_speech_check, now, tap)) {
            if (trial.stage == MB_PAUSE) mb_audio_pause_clock(true);
            if (trial.stage == MB_SETTLE) mb_audio_pause_clock(false);
        }
        if (trial.stage != MB_IDLE) pulse = trial.stage == MB_THIRD;
#else
        if (!startup && !tones && key && !key_down && !replay_code) {
            replay_start = now;
#ifdef MB_PAD_TEST
            mb_pad_start();
            replay_code = 5; // pending
#else
            replay_code = mb_start_replay(&mb_speech_check);
#endif
        }
        key_down = key;
        if (replay_code) {
            uint32_t age = now - replay_start;
#ifdef MB_PAD_TEST
            if (age >= 2000000u && replay_code == 5) replay_code = mb_pad_result();
            if (age < 2000000u) pulse = false;
            else if (age >= 8000000u) replay_code = 0;
#else
            if (age >= 4000000u) replay_code = 0;
#endif
            else {
                unsigned step = (age % 2000000u) / 200000u;
                pulse = step < 2 * replay_code && !(step & 1);
            }
        }
#endif
        a2ext_led(startup || pulse);
#else
        mb_audio_poll(tones ? 3u : 0u);
        a2ext_led(tones || mb_bus_fault);
#endif
        a2ext_poll();
        if (!report[pos] && report_requested) {
            report_requested = false;
            snprintf(report, sizeof report,
                "mode=%s vin=%u bus_fault=%u missed_reads=%lu underruns=%lu ay_drops=%lu/%lu speech_drops=%lu\r\n",
                tones ? "tone" : "slot", gpio_get(MB_VIN_SENSE), mb_bus_fault,
                (unsigned long)mb_missed_reads, (unsigned long)mb_audio_underruns,
                (unsigned long)mb_audio_queues[0].overflow_count,
                (unsigned long)mb_audio_queues[1].overflow_count,
                (unsigned long)mb_ssi263.overflow_count);
            pos = 0;
        }
        if (report[pos] && a2ext_try_send(report[pos])) ++pos;
    }
}
