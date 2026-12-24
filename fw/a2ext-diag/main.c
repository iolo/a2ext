#include "monitor.h"
#include "bus.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/structs/busctrl.h"
#include "pico/stdio_usb.h"
#include <string.h>

static monitor_t monitor;
static bool capturing, usb_reply;
static console_t uart_console, usb_console;
static const char banner[] =
    "{\"firmware\":\"a2ext-diag\",\"credit\":\"Copyright (c) 2026 Dongsu Jang (https://github.com/iolo/a2ext)\","
    "\"based_on\":\"a2pico, Copyright (c) 2022 Oliver Schmidt (https://a2retro.de/)\","
    "\"help\":\"Ctrl-T for status, help for commands\"}";

// Core 0 owns both monitor and console. Continue draining DMA even while
// the UART sends a long frozen trace. Never recursively dispatch commands.
static void capture_poll(void) {
    static a2ext_block_t block;
    if (!capturing) return;
    if (a2ext_next_block(&block)) monitor_block(&monitor, &block);
    monitor_sync(&monitor, a2ext_capture_stats());
}

void submit(const request_t *req, reply_t *reply) {
    capture_poll();
    reply->pins = gpio_get_all64();
    reply->running = capturing;
    monitor_request(&monitor, req, reply);
}

void emit(const char *line) {
    capture_poll();
    if (usb_reply) {
        stdio_put_string(line, strlen(line), false, false);
        stdio_put_string("\r\n", 2, false, false);
        return;
    }
    while (*line) {
        if (a2ext_try_send(*line)) ++line;
        else capture_poll();
    }
    while (!a2ext_try_send('\r')) capture_poll();
    while (!a2ext_try_send('\n')) capture_poll();
}

static void receive(uint32_t byte) {
    console_byte(&uart_console, &monitor, byte);
}

int main(void) {
    a2ext_init();
    monitor_init(&monitor, a2ext_capture_stats());
    capturing = a2ext_capture_start();
    monitor.info.capture = a2ext_capture_stats();
    monitor.shadow.epoch = monitor.info.capture.epoch;
    // The ROM worker has only 33 PIO ticks to submit a tagged response.
    // Give it priority over the observer when both need the same bus slave.
    busctrl_hw->priority |= BUSCTRL_BUS_PRIORITY_PROC1_BITS;
    multicore_launch_core1(rom_worker);
    a2ext_on_receive(receive);
    bool usb_ready = stdio_usb_init(), opened = false;
    emit(banner);
    for (;;) {
        capture_poll();
        a2ext_poll();
        if (usb_ready && stdio_usb_connected()) {
            usb_reply = true;
            if (!opened) {
                usb_console = (console_t){0};
                emit(banner);
                opened = true;
            }
            int byte = stdio_getchar_timeout_us(0);
            if (byte >= 0) console_byte(&usb_console, &monitor, byte);
            usb_reply = false;
        } else opened = false;
        a2ext_led(rom_fault() ? (time_us_32() & (1u << 18)) != 0 : demo_slot_selected());
    }
}
