#include "a2ext.h"
#include "a2ext_clock.h"
#include "a2ext_pins.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "a2ext_internal.h"
#include "host_clock.h"
#include "jp2.h"

enum { EVENT_RESET, EVENT_SYNC, EVENT_COUNT = 128 };
typedef struct { uint8_t kind, data; } event_t;
static event_t events[EVENT_COUNT];
static volatile unsigned event_head, event_tail;
static volatile uint32_t drops;
static void (*reset_handler)(bool);
static void (*sync_handler)(void);
static uint32_t sync_period, sync_edges;
static a2ext_cycle_t latched_cycle;
static bool has_cycle;

static void enqueue(unsigned kind, unsigned data) {
    unsigned next = (event_head + 1u) % EVENT_COUNT;
    if (next == event_tail) { ++drops; return; }
    events[event_head] = (event_t){(uint8_t)kind, (uint8_t)data};
    __dmb();
    event_head = next;
}

static void gpio_handler(unsigned gpio, uint32_t flags) {
    if (gpio == A2EXT_GPIO_RES_N) {
        if (flags & GPIO_IRQ_EDGE_FALL) {
            a2ext_irq(false);
            a2ext_nmi(false);
            if (reset_handler) enqueue(EVENT_RESET, true);
        }
        if (flags & GPIO_IRQ_EDGE_RISE) enqueue(EVENT_RESET, false);
    } else if (gpio == A2EXT_GPIO_SYNC && sync_period &&
               (flags & GPIO_IRQ_EDGE_FALL) && ++sync_edges == sync_period) {
        sync_edges = 0;
        enqueue(EVENT_SYNC, 0);
    }
}

void a2ext_init(void) {
    a2ext_clock_init();
    for (unsigned pin = A2EXT_GPIO_A0; pin <= A2EXT_GPIO_SYNC; ++pin) {
        if (!(A2EXT_BUS_GPIO_MASK & (1ull << pin))) continue;
        gpio_init(pin);
        gpio_disable_pulls(pin);
        gpio_put(pin, false);
        gpio_set_dir(pin, GPIO_IN);
    }
    gpio_init(A2EXT_GPIO_KEY_N);
    gpio_set_dir(A2EXT_GPIO_KEY_N, GPIO_IN);
    gpio_pull_up(A2EXT_GPIO_KEY_N);
    a2ext_serial_init(jp2_select_usb());
    gpio_set_irq_enabled_with_callback(A2EXT_GPIO_RES_N,
        GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true, gpio_handler);
}

void a2ext_wait_host_clock(bool require_reset) {
    host_clock_t gate = {.armed = !require_reset, .phi = gpio_get(A2EXT_GPIO_PHI0)};
    for (;;) {
        uint32_t pins = gpio_get_all();
        if (host_clock_ready(&gate, !(pins & (1u << A2EXT_GPIO_RES_N)),
                             (pins & (1u << A2EXT_GPIO_PHI0)) != 0, time_us_32()))
            return;
    }
}

bool a2ext_key_pressed(void) { return !gpio_get(A2EXT_GPIO_KEY_N); }
void a2ext_led(bool on) { gpio_put(A2EXT_GPIO_LED, on); }

void a2ext_latch_cycle(const a2ext_cycle_t *cycle) { latched_cycle = *cycle; has_cycle = true; }
bool a2ext_has_cycle(void) { return has_cycle; }
uint16_t a2ext_getaddr(void) { return latched_cycle.address; }
uint8_t a2ext_getdata(void) { return latched_cycle.data; }

void a2ext_putdata(uint8_t data) { (void)a2ext_try_putdata(data); }

static void open_drain(unsigned pin, bool asserted) {
    gpio_put(pin, false);
    gpio_set_dir(pin, asserted ? GPIO_OUT : GPIO_IN);
}
void a2ext_irq(bool on) { open_drain(A2EXT_GPIO_IRQ_N, on); }
void a2ext_nmi(bool on) { open_drain(A2EXT_GPIO_NMI_N, on); }
void a2ext_on_reset(void (*handler)(bool)) { reset_handler = handler; }

void a2ext_on_sync(void (*handler)(void), uint32_t counter) {
    uint32_t saved = save_and_disable_interrupts();
    gpio_set_irq_enabled(A2EXT_GPIO_SYNC, GPIO_IRQ_EDGE_FALL, false);
    gpio_acknowledge_irq(A2EXT_GPIO_SYNC, GPIO_IRQ_EDGE_FALL);
    sync_handler = handler;
    sync_period = handler ? counter : 0;
    sync_edges = 0;
    if (sync_period) gpio_set_irq_enabled(A2EXT_GPIO_SYNC, GPIO_IRQ_EDGE_FALL, true);
    restore_interrupts(saved);
}

void a2ext_poll(void) {
    a2ext_serial_poll();
    /* Bound callback work so callers can schedule video rendering. */
    for (unsigned count = 0; count < 32; ++count) {
        uint32_t saved = save_and_disable_interrupts();
        if (event_tail == event_head) { restore_interrupts(saved); break; }
        __dmb();
        event_t event = events[event_tail];
        event_tail = (event_tail + 1u) % EVENT_COUNT;
        restore_interrupts(saved);
        if (event.kind == EVENT_RESET && reset_handler) reset_handler(event.data != 0);
        if (event.kind == EVENT_SYNC && sync_handler) sync_handler();
    }
}

uint32_t a2ext_callback_drops(void) { return drops; }
