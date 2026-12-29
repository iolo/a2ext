#include "a2ext_internal.h"
#include "a2ext_pins.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "tusb.h"
#include <string.h>

// Only this module knows the interface numbers or touches the UART.
enum { DATA = 0, DEBUG = 1 };
static a2ext_transport_t selected, active;
static unsigned uart_baud;
static uint32_t errors;

void a2ext_serial_init(bool usb_data) {
    selected = usb_data ? A2EXT_DATA_CDC : A2EXT_DATA_UART;
    active = A2EXT_DATA_IDLE;
    if (!tusb_init()) panic("USB init failed");
}

void a2ext_serial_poll(void) {
    tud_task_ext(0, false);
    if (active == A2EXT_DATA_CDC && tud_cdc_n_connected(DATA))
        tud_cdc_n_write_flush(DATA);
    if (tud_cdc_n_connected(DEBUG)) tud_cdc_n_write_flush(DEBUG);
}

bool a2ext_debug_connected(void) { return tud_cdc_n_connected(DEBUG); }

int a2ext_debug_read(void) {
    return a2ext_debug_connected() ? tud_cdc_n_read_char(DEBUG) : -1;
}

unsigned a2ext_debug_write(const char *data, unsigned size) {
    return a2ext_debug_connected() ? tud_cdc_n_write(DEBUG, data, size) : 0;
}

bool a2ext_debug_report(const char *line) {
    unsigned n = strlen(line);
    return a2ext_debug_connected() && tud_cdc_n_write_available(DEBUG) >= n &&
           a2ext_debug_write(line, n) == n;
}

void a2ext_data_enable(void) {
    if (active != A2EXT_DATA_IDLE) return;
    active = selected;
    if (active == A2EXT_DATA_UART) {
        uart_baud = 115200;
        uart_init(uart0, uart_baud);
        uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
        uart_set_hw_flow(uart0, false, false);
        gpio_set_function(A2EXT_GPIO_UART_TX, GPIO_FUNC_UART);
        gpio_set_function(A2EXT_GPIO_UART_RX, GPIO_FUNC_UART);
        gpio_pull_up(A2EXT_GPIO_UART_RX);
    }
}

a2ext_transport_t a2ext_data_transport(void) { return active; }
uint32_t a2ext_data_errors(void) { return errors; }

bool a2ext_data_set_baud(unsigned baud) {
    if (active == A2EXT_DATA_CDC) return true;
    if (active != A2EXT_DATA_UART || !baud) return false;
    if (baud == uart_baud) return true;
    // Preserve the last stop bit at the previous speed.
    if (uart_get_hw(uart0)->fr & UART_UARTFR_BUSY_BITS) return false;
    uart_set_baudrate(uart0, baud);
    uart_baud = baud;
    return true;
}

unsigned a2ext_data_receive(uint8_t *buf, unsigned size) {
    if (!size) return 0;
    if (active == A2EXT_DATA_CDC)
        return tud_cdc_n_connected(DATA) ? tud_cdc_n_read(DATA, buf, size) : 0;
    if (active != A2EXT_DATA_UART || !uart_is_readable(uart0)) return 0;
    uint32_t raw = uart_get_hw(uart0)->dr;
    if (raw & 0xf00) { ++errors; return 0; }
    *buf = (uint8_t)raw;
    return 1;
}

unsigned a2ext_data_send(const uint8_t *buf, unsigned size) {
    if (!size) return 0;
    if (active == A2EXT_DATA_CDC)
        return tud_cdc_n_connected(DATA) ? tud_cdc_n_write(DATA, buf, size) : 0;
    if (active != A2EXT_DATA_UART || !uart_is_writable(uart0)) return 0;
    uart_putc_raw(uart0, *buf);
    return 1;
}

void a2ext_data_reset(void) {
    if (active == A2EXT_DATA_CDC && tud_mounted()) {
        tud_cdc_n_read_flush(DATA);
        tud_cdc_n_write_clear(DATA);
    } else if (active == A2EXT_DATA_UART) {
        while (uart_is_readable(uart0)) (void)uart_get_hw(uart0)->dr;
    }
}
