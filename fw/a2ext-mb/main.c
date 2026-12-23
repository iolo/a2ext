#include "prototype.h"
#include "hardware/gpio.h"
#include "a2ext.h"
#include "mb_core.h"
#include "hardware/clocks.h"
#include "hardware/structs/busctrl.h"
#include "pico/multicore.h"
#include <stdio.h>

static bool report_requested;
static void receive(uint32_t ch) {
    if (ch == '?') report_requested = true;
}

int main(void) {
    // Two CPU cycles per bus PIO tick, as in the v18 audit runs.
    set_sys_clock_khz(252000, true);
    a2ext_init();
    sleep_ms(2); // Let the KEY pull-up settle before selecting standalone mode.
    bool tones = a2ext_key_pressed();
    mb_core_init();
    mb_core_audio_init();
    mb_core_set_time_source(time_us_64);
    mb_audio_init();
    a2ext_on_receive(receive);
    if (!tones) {
        // The slot reply has a fixed deadline. Audio DMA has FIFO slack.
        hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
        multicore_launch_core1(mb_bus_run);
    }

    mb_key_t key = {0};
    char report[240] = "";
    unsigned pos = 0;
    for (;;) {
        mb_core_task();
        uint32_t now = time_us_32();
        mb_output_t output = tones ? MB_REFERENCE :
                             mb_output_select(&key, a2ext_key_pressed(), now);
        mb_audio_poll(tones, output);
        bool blink = output == MB_MUTE ? (now & (1u << 19)) :
                     output == MB_REFERENCE && (now & (1u << 17));
        a2ext_led(tones || mb_bus_fault || blink);
        a2ext_poll();
        if (!report[pos] && report_requested) {
            report_requested = false;
            snprintf(report, sizeof report,
                "mode=%s output=%s vin=%u running=%u bus_fault=%u recovered=%u missed_reads=%lu underruns=%lu tx_stalls=%lu ay_drops=%lu/%lu speech_drops=%lu\r\n",
                tones ? "tone" : "slot",
                output == MB_LIVE ? "live" : output == MB_MUTE ? "mute" : "sine",
                gpio_get(MB_VIN_SENSE), mb_bus_running,
                mb_bus_fault, mb_slot_recovered,
                (unsigned long)mb_missed_reads, (unsigned long)mb_audio_underruns,
                (unsigned long)mb_audio_stalls,
                (unsigned long)mb_audio_queues[0].overflow_count,
                (unsigned long)mb_audio_queues[1].overflow_count,
                (unsigned long)mb_ssi263.overflow_count);
            pos = 0;
        }
        if (report[pos] && a2ext_try_send(report[pos])) ++pos;
    }
}
