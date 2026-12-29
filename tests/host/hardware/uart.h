#pragma once
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
enum { uart0, UART_PARITY_NONE, UART_UARTFR_BUSY_BITS = 8 };
typedef struct { unsigned dr, fr; } mock_uart_t;
static mock_uart_t hw;
static bool readable;
static unsigned rate, uart_bytes;
static uint8_t last;
static inline void uart_init(int id, unsigned baud) {
    assert(id == uart0 && baud == 115200);
    rate = baud;
}
static inline void uart_set_format(int id, int bits, int stop, int parity) {
    assert(id == uart0 && bits == 8 && stop == 1 && parity == UART_PARITY_NONE);
}
static inline void uart_set_hw_flow(int id, bool cts, bool rts) {
    assert(id == uart0 && !cts && !rts);
}
static inline mock_uart_t *uart_get_hw(int id) { assert(id == uart0); return &hw; }
static inline bool uart_is_readable(int id) { assert(id == uart0); return readable; }
static inline bool uart_is_writable(int id) { assert(id == uart0); return true; }
static inline void uart_putc_raw(int id, uint8_t b) { assert(id == uart0); last = b; ++uart_bytes; }
static inline void uart_set_baudrate(int id, unsigned baud) { assert(id == uart0); rate = baud; }
