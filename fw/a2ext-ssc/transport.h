#pragma once
#include "ssc.h"
#include <stdio.h>

static inline void ssc_debug(void) {
    if (a2ext_debug_read() != '?') return;
    char line[128];
    const char *name = SSC_LOOPBACK ? "loopback" :
        a2ext_data_transport() == A2EXT_DATA_CDC ? "CDC0" : "UART0";
    snprintf(line, sizeof line,
        "SSC transport=%s baud=%u fault=%u epoch=%u errors=%lu serial=%s\r\n",
        name, ssc_baud(atomic_load(&card.control)), (unsigned)atomic_load(&ssc_fault),
        atomic_load(&ssc_epoch), (unsigned long)a2ext_data_errors(), A2EXT_DEBUG_NAME);
    a2ext_debug_report(line);
}

// Core 0 owns these mailbox ends. Only retire bytes accepted by the transport.
// UART accepts one byte per call so the next byte can select a different rate.
static inline void ssc_transfer(void) {
    bool pending;
    unsigned baud = ssc_next_baud(&card, &pending);
    bool ready = a2ext_data_set_baud(baud);
    unsigned room = MAIL_SIZE - mail_count(&to_apple);
    if (room) {
        uint8_t bytes[64];
        unsigned n = a2ext_data_receive(bytes, room < sizeof bytes ? room : sizeof bytes);
        if (n) mail_write(&to_apple, bytes, n);
    }
    if (!pending || !ready) return;
    unsigned tail = atomic_load_explicit(&from_apple.tail, memory_order_relaxed);
    unsigned n = atomic_load_explicit(&from_apple.head, memory_order_acquire) - tail;
    unsigned contiguous = MAIL_SIZE - tail % MAIL_SIZE;
    if (n > contiguous) n = contiguous;
    unsigned sent = a2ext_data_send(&from_apple.data[tail % MAIL_SIZE], n);
    if (sent) atomic_store_explicit(&from_apple.tail, tail + sent, memory_order_release);
}
