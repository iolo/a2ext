#include "a2ext.h"
#include "a2ext_pins.h"
#include "bus.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "pico/multicore.h"
#include "pico/stdio_usb.h"
#include "firmware_rom.h"
#include <stdatomic.h>
#include <stdio.h>

static bool usb_connected;
static _Atomic(const char *) responder_fault;

static void bus_core(void) {
    atomic_store(&responder_fault, demo_bus_run(firmware_rom));
    while (true) tight_loop_contents();
}

static void send_byte(uint8_t byte) {
    // IDC UART remains accessible while slot power precludes a USB cable.
    a2ext_send(byte);
    if (usb_connected) stdio_putchar_raw(byte);
}

static void message(const char *s) { while (*s) send_byte((uint8_t)*s++); }
static void report_status(void) {
    demo_rom_stats_t stats = demo_rom_stats();
    const char *fault = atomic_load(&responder_fault);
    char line[200];
    snprintf(line, sizeof line, "cycles=%lu rom_reads=%lu queued=%lu driven=%lu selected=%d missed=%lu late_xor=%08lX fault=%s\r\n",
             (unsigned long)stats.cycles, (unsigned long)stats.rom_reads,
             (unsigned long)stats.queued, (unsigned long)stats.driven, demo_slot_selected(),
             (unsigned long)stats.missed, (unsigned long)stats.late_diff, fault ? fault : "none");
    message(line);
    a2ext_cycle_t last = a2ext_decode_cycle(stats.last_c7, 0);
    snprintf(line, sizeof line, "c7=%lu iosel=%lu last_iosel=%04X last_c7=%04X read=%d reset=%d slot_select=%d\r\n",
             (unsigned long)stats.c7_cycles, (unsigned long)stats.iosel_cycles,
             (unsigned)stats.last_iosel, (unsigned)last.address, last.read,
             stats.c7_cycles && last.reset, stats.c7_cycles && last.iosel);
    message(line);
    snprintf(line, sizeof line, "bus=%s res_n=%d c8=%lu iostrb=%lu owned8=%lu queued8=%lu driven8=%lu cfff=%lu\r\n",
             fault ? "fault" : demo_bus_started() ? "running" : "waiting",
             gpio_get(A2EXT_GPIO_RES_N), (unsigned long)stats.c8_reads,
             (unsigned long)stats.c8_strobes, (unsigned long)stats.c8_owned,
             (unsigned long)stats.c8_queued, (unsigned long)stats.c8_driven,
             (unsigned long)stats.releases);
    message(line);
}

static void reset_event(bool asserted) { message(asserted ? "\r\nRESET asserted\r\n" : "\r\nRESET released\r\n"); }
static void receive(uint32_t value) {
    if (value == 0x14) report_status(); // Ctrl-T is local to the console.
    else if (value == 0x1b) a2ext_irq(true);
    else if (value == 0x0e) a2ext_nmi(true);
    else if (multicore_fifo_wready()) multicore_fifo_push_blocking(value);
}

int main(void) {
    set_sys_clock_khz(252000, true);
    a2ext_init();
    bool usb_ready = stdio_usb_init();
    if (!usb_ready) message("USB stdio init failed\r\n");
    multicore_launch_core1(bus_core);
    a2ext_on_receive(receive);
    a2ext_on_reset(reset_event);
    const char *banner = "a2ext demo (slot ROM v2, Ctrl-T for status)\r\n";
    bool reported_fault = false;
    message(banner);
    while (true) {
        a2ext_poll();
        bool open = usb_ready && stdio_usb_connected();
        bool opened = open && !usb_connected;
        usb_connected = open;
        if (opened) {
            stdio_put_string(banner, -1, false, false);
            report_status();
        }
        if (open) {
            int byte = stdio_getchar_timeout_us(0);
            if (byte >= 0) receive((uint8_t)byte);
        }
        if (!reported_fault && atomic_load(&responder_fault)) {
            report_status();
            reported_fault = true;
        }
        bool indicator = reported_fault ? (time_us_32() & (1u << 18)) != 0 : demo_slot_selected();
        a2ext_led(indicator);
        if (multicore_fifo_rvalid()) send_byte((uint8_t)multicore_fifo_pop_blocking());
        tight_loop_contents();
    }
}
