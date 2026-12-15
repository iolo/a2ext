#include "monitor.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"

static monitor_t monitor;
static request_t request;
static reply_t result;
static atomic_bool pending;

// The console publishes one request at a time. Release/acquire also publishes
// frozen entries. Only a later ARM/WATCH request can resume ring writes.
void submit(const request_t *req, reply_t *reply) {
    request = *req;
    atomic_store_explicit(&pending, true, memory_order_release);
    while (atomic_load_explicit(&pending, memory_order_acquire)) tight_loop_contents();
    *reply = result;
}

static void capture_core(void) {
    static a2ext_block_t block;
#ifdef APPLE_MODEL_IIE
    bool iie = true;
#else
    bool iie = false;
#endif
    monitor_init(&monitor, iie, a2ext_capture_stats());
    bool running = a2ext_capture_start();
    monitor.info.capture = a2ext_capture_stats();
    monitor.shadow.epoch = monitor.info.capture.epoch;
    for (;;) {
        if (a2ext_next_block(&block)) monitor_block(&monitor, &block);
        monitor_sync(&monitor, a2ext_capture_stats());
        if (atomic_load_explicit(&pending, memory_order_acquire)) {
            result.pins = gpio_get_all64();
            result.running = running;
            monitor_request(&monitor, &request, &result);
            atomic_store_explicit(&pending, false, memory_order_release);
        }
    }
}

void emit(const char *line) {
    while (*line) a2ext_send(*line++);
    a2ext_send('\r');
    a2ext_send('\n');
}

static void receive(uint32_t byte) { console_byte(&monitor, byte); }

int main(void) {
    a2ext_init();
    multicore_launch_core1(capture_core);
    a2ext_on_receive(receive);
    for (;;) a2ext_poll();
}
