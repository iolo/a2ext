#include "ssc.h"
#include "hardware/structs/busctrl.h"
#include "hardware/uart.h"
#include "hardware/irq.h"
#include "pico/multicore.h"

mailbox_t to_apple, from_apple;
atomic_uint ssc_epoch, ssc_ack;
atomic_bool ssc_fault;
volatile uint32_t ssc_uart_errors, ssc_rx_drops;

int main(void) {
    a2ext_init();
    // Bypass the shared diagnostic callback queue. Preserve every control byte.
    irq_set_enabled(UART0_IRQ, false);
    uart_set_irq_enables(uart0, false, false);
    hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
    multicore_launch_core1(ssc_bus);
    unsigned ack = 0;
#if !SSC_LOOPBACK
    unsigned baud = 115200; // a2ext_init
#endif
    for (;;) {
        a2ext_led(atomic_load_explicit(&ssc_fault, memory_order_relaxed));
        unsigned epoch = atomic_load_explicit(&ssc_epoch, memory_order_acquire);
        if (epoch != ack) {
            ssc_flush();
#if !SSC_LOOPBACK
            while (uart_is_readable(uart0)) (void)uart_get_hw(uart0)->dr;
#endif
            ack = epoch;
            atomic_store_explicit(&ssc_ack, ack, memory_order_release);
        }
        if (epoch & 1) continue;
#if SSC_LOOPBACK
        ssc_echo();
#else
        bool pending;
        unsigned next = ssc_next_baud(&card, &pending);
        if (next != baud) {
            // Let the last old-rate stop bit leave the hardware FIFO.
            // Only core 0 touches the UART. Core 1 keeps serving the slot.
            if (!(uart_get_hw(uart0)->fr & UART_UARTFR_BUSY_BITS)) {
                uart_set_baudrate(uart0, next);
                baud = next;
            }
        }
        if (uart_is_readable(uart0)) {
            uint32_t raw = uart_get_hw(uart0)->dr;
            uint8_t byte = raw;
            if (raw & 0xf00) ++ssc_uart_errors;
            else if (!mail_write(&to_apple, &byte, 1)) ++ssc_rx_drops;
        }
        uint8_t byte;
        if (pending && next == baud && uart_is_writable(uart0) && mail_read(&from_apple, &byte, 1))
            uart_putc_raw(uart0, byte);
#endif
    }
}
