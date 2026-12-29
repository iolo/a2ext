// Simulate partial USB writes, backpressure and independent CDC sessions.
#include "ssc.h"
#include <assert.h>
#include <string.h>
#define SSC_LOOPBACK 0

mailbox_t to_apple, from_apple;
ssc_t card;
atomic_bool ssc_fault;
atomic_uint ssc_epoch;
#include "serial.c"
#include "transport.h"

int main(void) {
    for (unsigned jp = 0; jp < 2; ++jp) {
        a2ext_serial_init(jp);
        assert(starts == jp + 1 && a2ext_data_transport() == A2EXT_DATA_IDLE);
        open_port[0] = open_port[1] = true;
        uint8_t b = 0;
        assert(!a2ext_data_send(&b, 1) && !a2ext_data_receive(&b, 1));
        assert(a2ext_debug_report("debug") && !strcmp(debug, "debug"));
        assert(!sent && !received && !rate);
    }
    open_port[0] = open_port[1] = false;
    a2ext_data_enable();
    assert(a2ext_data_transport() == A2EXT_DATA_CDC && !rate);
    ssc_transfer();
    assert(!received);
    open_port[0] = true;
    for (unsigned i = 0; i < 8; ++i) ssc_transfer();
    assert(received == MAIL_SIZE);
    for (unsigned i = 0; i < 4000 && sent < 32768; ++i) {
        if (i == 50) {
            open_port[1] = debug_request = true;
            ssc_debug();
            assert(strstr(debug, "transport=CDC0"));
            open_port[1] = false;
        }
        // Simulate the Apple reading and returning each received byte.
        for (unsigned j = 0; j < 19 && mail_count(&from_apple) < MAIL_SIZE; ++j) {
            uint8_t byte;
            if (!mail_read(&to_apple, &byte, 1)) break;
            assert(mail_write(&from_apple, &byte, 1));
        }
        ssc_transfer();
    }
    assert(sent == 32768 && received == sent);
    a2ext_data_reset();
    assert(cleared == 3);
    // Closed JP2 must still serve CDC1 while leaving CDC0 untouched.
    a2ext_serial_init(false);
    a2ext_data_enable();
    assert(rate == 115200 && a2ext_data_transport() == A2EXT_DATA_UART);
    open_port[1] = debug_request = true;
    a2ext_serial_poll();
    ssc_debug();
    assert(strstr(debug, "transport=UART0") && !uart_bytes);
    hw.fr = UART_UARTFR_BUSY_BITS;
    assert(!a2ext_data_set_baud(9600) && rate == 115200);
    hw.fr = 0;
    assert(a2ext_data_set_baud(9600) && rate == 9600);
    debug_room = 0;
    assert(!a2ext_debug_report("busy"));
    readable = true;
    for (unsigned i = 0; i < 256; ++i) {
        uint8_t b = 0;
        hw.dr = i;
        assert(a2ext_data_receive(&b, 1) == 1 && b == i);
        assert(a2ext_data_send(&b, 1) == 1 && last == i);
    }
    readable = false;
    cleared = 0;
    a2ext_data_reset();
    assert(!cleared && sent == 32768 && uart_bytes == 256);
    puts("JP2 idle, CDC1 isolation, UART rate and 256 binary values passed");
    puts("SSC CDC: 32 KiB, partial writes, full RX, independent debug and reset passed");
}
