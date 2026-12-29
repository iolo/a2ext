#include "prototype.h"
#include "a2ext_blink.h"
#include "hardware/gpio.h"
#include "a2ext.h"
#include "mb_core.h"
#include "hardware/structs/busctrl.h"
#include "pico/multicore.h"
#include <stdio.h>

int main(void) {
    a2ext_init();
    sleep_ms(2); // Let the KEY pull-up settle before selecting standalone mode.
    bool tones = a2ext_key_pressed();
    mb_core_init();
    mb_core_audio_init();
    mb_core_set_time_source(time_us_64);
    mb_audio_init();
    if (!tones) {
        // The slot reply has a fixed deadline. Audio DMA has FIFO slack.
        hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
        multicore_launch_core1(mb_bus_run);
    }

    mb_key_t key = {0};
    for (;;) {
        mb_core_task();
        uint32_t now = time_us_32();
        mb_output_t output = tones ? MB_REFERENCE :
                             mb_output_select(&key, a2ext_key_pressed(), now);
        mb_audio_poll(tones, output);
        bool blink = output == MB_MUTE ? (now & (1u << 19)) :
                     output == MB_REFERENCE && (now & (1u << 17));
        if (!tones && output == MB_LIVE) {
            if (!mb_bus_running) blink = a2ext_blink(1, now);
            else if (mb_missed_reads) blink = a2ext_blink(2, now);
            else if (mb_slot_recovered) blink = a2ext_blink(3, now);
        }
        a2ext_led(tones || mb_bus_fault || blink);
        a2ext_poll();
        if (a2ext_debug_read() == '?') {
            char report[256];
            snprintf(report, sizeof report,
                "mode=%s output=%s vin=%u running=%u bus_fault=%u recovered=%u missed_reads=%lu underruns=%lu tx_stalls=%lu ay_drops=%lu/%lu speech_drops=%lu serial=%s\r\n",
                tones ? "tone" : "slot",
                output == MB_LIVE ? "live" : output == MB_MUTE ? "mute" : "sine",
                gpio_get(MB_VIN_SENSE), mb_bus_running,
                mb_bus_fault, mb_slot_recovered,
                (unsigned long)mb_missed_reads, (unsigned long)mb_audio_underruns,
                (unsigned long)mb_audio_stalls,
                (unsigned long)mb_audio_queues[0].overflow_count,
                (unsigned long)mb_audio_queues[1].overflow_count,
                (unsigned long)mb_ssi263.overflow_count,
                A2EXT_DEBUG_NAME);
            a2ext_debug_report(report);
        }
    }
}
