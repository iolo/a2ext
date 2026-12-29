#pragma once
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define panic(msg) abort()
static bool open_port[2], debug_request;
static unsigned starts, sent, received, cleared, debug_room = 128;
static char debug[128];
static bool tusb_init(void) { ++starts; return true; }
static void tud_task_ext(unsigned ms, bool irq) { assert(ms == 0 && !irq); }
static bool tud_mounted(void) { return true; }
static bool tud_cdc_n_connected(unsigned i) { return open_port[i]; }
static int tud_cdc_n_read_char(unsigned i) {
    assert(i == 1);
    if (!debug_request) return -1;
    debug_request = false;
    return '?';
}
static unsigned tud_cdc_n_read(unsigned i, uint8_t *buf, unsigned n) {
    assert(!i && n <= 64);
    if (n > 32768 - received) n = 32768 - received;
    for (unsigned j = 0; j < n; ++j) buf[j] = received++;
    return n;
}
static unsigned tud_cdc_n_write_available(unsigned i) { assert(i == 1); return debug_room; }
static unsigned tud_cdc_n_write(unsigned i, const void *data, unsigned n) {
    if (i) {
        assert(n < sizeof debug && n <= debug_room);
        memcpy(debug, data, n);
        debug[n] = 0;
        return n;
    }
    if (n > 11) n = 11;
    for (unsigned j = 0; j < n; ++j) {
        assert(((const uint8_t *)data)[j] == (uint8_t)sent);
        ++sent;
    }
    return n;
}
static void tud_cdc_n_write_flush(unsigned i) { assert(open_port[i]); }
static void tud_cdc_n_read_flush(unsigned i) { assert(i == 0); cleared |= 1; }
static void tud_cdc_n_write_clear(unsigned i) { assert(i == 0); cleared |= 2; }
