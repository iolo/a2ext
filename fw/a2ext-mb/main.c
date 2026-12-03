#include "prototype.h"
#include "hardware/gpio.h"
#include "a2ext.h"
#include "mb_core.h"
#include "hardware/clocks.h"
#include "pico/multicore.h"
#include <stdio.h>

static bool report_requested;
static void receive(uint32_t ch) {
    if (ch == '?') report_requested = true;
}

int main(void) {
    set_sys_clock_khz(150000, true);
    a2ext_init();
    bool tones = a2ext_key_pressed();
    mb_core_init();
    mb_core_audio_init();
    mb_core_set_time_source(time_us_64);
    mb_audio_init();
    a2ext_on_receive(receive);
    if (!tones) multicore_launch_core1(mb_bus_run);

    char report[144] = "";
    unsigned pos = 0;
    for (;;) {
        mb_core_task();
        mb_audio_poll(tones);
        a2ext_poll();
        a2ext_led(tones || mb_bus_fault);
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
