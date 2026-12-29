#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Initialize the stock module with all Apple II lines released. */
void a2ext_init(void);

/* Blocking startup gate for the bus core. Never call from the USB loop. */
void a2ext_wait_host_clock(bool require_reset);

/* Core 0 only. Poll regularly. All I/O returns immediately. */
#define A2EXT_DEBUG_NAME "cdc1"
bool a2ext_debug_connected(void);
int a2ext_debug_read(void); /* -1 if empty */
unsigned a2ext_debug_write(const char *data, unsigned size); /* accepted prefix */
bool a2ext_debug_report(const char *line); /* short, all or nothing */

/* Data stays idle unless the application opts in after initialization. */
typedef enum { A2EXT_DATA_IDLE, A2EXT_DATA_CDC, A2EXT_DATA_UART } a2ext_transport_t;
void a2ext_data_enable(void);
a2ext_transport_t a2ext_data_transport(void);
bool a2ext_data_set_baud(unsigned baud); /* retry after current transmission */
unsigned a2ext_data_receive(uint8_t *buf, unsigned size);
unsigned a2ext_data_send(const uint8_t *buf, unsigned size);
void a2ext_data_reset(void);
uint32_t a2ext_data_errors(void);

bool a2ext_key_pressed(void);
void a2ext_led(bool on);

typedef struct {
    uint16_t address;
    uint8_t data;
    bool read;
    bool reset; /* sampled /RES asserted; ordered with passive capture */
    bool devsel, iosel, iostrb; /* true when asserted */
} a2ext_cycle_t;

typedef struct {
    uint32_t blocks;
    uint32_t overflows;
    uint32_t epoch; /* changes whenever the capture stream loses continuity */
} a2ext_capture_stats_t;

/* Simultaneous GPIO0-31 / GPIO16-47 PIO samples. No legacy packed format. */
static inline bool a2ext_samples_match(uint32_t low, uint32_t high) {
    return (low >> 16) == (high & 0xffffu);
}

static inline a2ext_cycle_t a2ext_decode_cycle(uint32_t low, uint32_t high) {
    a2ext_cycle_t cycle = {
        .address = (uint16_t)(low >> 2), .data = (uint8_t)(high >> 10),
        .read = (low & (1u << 18)) != 0,
        .reset = (low & (1u << 24)) == 0,
        .devsel = (low & (1u << 19)) == 0,
        .iosel = (low & (1u << 20)) == 0,
        .iostrb = (low & (1u << 21)) == 0,
    };
    return cycle;
}

/* Start, poll, and stop on one core. DMA IRQ1 is owned on that core. */
bool a2ext_capture_start(void);
void a2ext_capture_stop(void);
bool a2ext_next_cycle(a2ext_cycle_t *cycle);
a2ext_capture_stats_t a2ext_capture_stats(void);

/* Getters refer to the last cycle returned by a2ext_next_cycle on its core. */
bool a2ext_has_cycle(void);
uint16_t a2ext_getaddr(void);
uint8_t a2ext_getdata(void);
void a2ext_putdata(uint8_t data);
bool a2ext_try_putdata(uint8_t data);
void a2ext_irq(bool on);
void a2ext_nmi(bool on);

/* Register and poll callbacks on the core which called init (normally core 0).
 * Handlers run from poll, not IRQ context. NULL unregisters. SYNC counter=0
 * disables counting; otherwise one callback per counter falling edges.
 */
void a2ext_on_reset(void (*handler)(bool on));
void a2ext_on_sync(void (*handler)(void), uint32_t counter);
void a2ext_poll(void);
uint32_t a2ext_callback_drops(void);

/* Experimental responder, explicit opt-in and same-core ownership. Handler
 * must be bounded/nonblocking. Return true with *reply set for a read reply;
 * write callbacks receive the delayed write-data sample (timing unqualified).
 */
typedef bool (*a2ext_slot_handler_t)(const a2ext_cycle_t *cycle, uint8_t *reply);
bool a2ext_slot_enable(a2ext_slot_handler_t handler);
void a2ext_slot_disable(void);
void a2ext_slot_poll(void);
bool a2ext_slot_faulted(void);
/* Cross-core status for the active responder. Selection does not prove delivery. */
bool a2ext_slot_c800_owned(void);
