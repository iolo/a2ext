#include "transport.h"
#include "hardware/structs/busctrl.h"
#include "pico/multicore.h"

mailbox_t to_apple, from_apple;
atomic_uint ssc_epoch, ssc_ack;
atomic_bool ssc_fault;

int main(void) {
    a2ext_init();
    if (!SSC_LOOPBACK) a2ext_data_enable();
    hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
    multicore_launch_core1(ssc_bus);
    unsigned ack = 0;
    for (;;) {
        a2ext_led(atomic_load_explicit(&ssc_fault, memory_order_relaxed));
        a2ext_poll();
        unsigned epoch = atomic_load_explicit(&ssc_epoch, memory_order_acquire);
        if (epoch != ack) {
            ssc_flush();
            a2ext_data_reset();
            ack = epoch;
            atomic_store_explicit(&ssc_ack, ack, memory_order_release);
        }
        if (!(epoch & 1)) {
            if (SSC_LOOPBACK) ssc_echo();
            else ssc_transfer();
        }
        ssc_debug();
    }
}
