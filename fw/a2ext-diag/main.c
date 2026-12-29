#include <string.h>
#include "monitor.h"
#include "bus.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/structs/busctrl.h"

static monitor_t monitor;
static bool capturing;
static console_t console;
static const char banner[] =
    "{\"firmware\":\"a2ext-diag\",\"credit\":\"Copyright (c) 2026 Dongsu Jang (https://github.com/iolo/a2ext)\","
    "\"based_on\":\"a2pico, Copyright (c) 2022 Oliver Schmidt (https://a2retro.de/)\","
    "\"help\":\"Ctrl-T for status, help for commands\"}";

// Core 0 owns both monitor and console. Continue draining DMA even while
// the console sends a long frozen trace. Never recursively dispatch commands.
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

// One response line in flight. A closed or stalled host cannot block DMA service.
static char pending[1152 + 2];
static unsigned offset, length;

void emit(const char *line) {
    length = strlen(line);
    hard_assert(length <= sizeof pending - 2);
    memcpy(pending, line, length);
    pending[length++] = '\r';
    pending[length++] = '\n';
    offset = 0;
}

static void console_poll(void) {
    static bool opened;
    if (!a2ext_debug_connected()) {
        opened = false;
        return;
    }
    if (!opened) {
        console = (console_t){0};
        emit(banner);
        opened = true;
    }
    if (offset < length) {
        offset += a2ext_debug_write(pending + offset, length - offset);
    } else if (!console_next(&console, &monitor)) {
        int ch = a2ext_debug_read();
        if (ch >= 0) console_byte(&console, ch);
    }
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
    for (;;) {
        capture_poll();
        a2ext_poll();
        console_poll();
        a2ext_led(rom_fault() ? (time_us_32() & (1u << 18)) != 0 : demo_slot_selected());
    }
}
