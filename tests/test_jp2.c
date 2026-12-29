#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
enum { A2EXT_GPIO_LED = 25, GPIO_OUT = 1, GPIO_DRIVE_STRENGTH_4MA = 4 };
static bool output, latch, pulls;
static unsigned reads;
static uint64_t samples;
static void gpio_init(unsigned pin) {
    assert(pin == 25);
    output = false;
    latch = pulls = true;
    reads = 0;
}
#ifdef A2EXT_JP2
static void gpio_disable_pulls(unsigned pin) { assert(pin == 25); pulls = false; }
static void busy_wait_us_32(unsigned us) { assert(us && !output); }
static bool gpio_get(unsigned pin) {
    assert(pin == 25 && !pulls && !output && reads < 64);
    return (samples >> reads++) & 1;
}
static void gpio_set_drive_strength(unsigned pin, unsigned strength) {
    assert(pin == 25 && strength == 4);
}
#endif
static void gpio_put(unsigned pin, bool value) { assert(pin == 25); latch = value; }
static void gpio_set_dir(unsigned pin, unsigned dir) {
    assert(pin == 25 && !latch);
    output = dir == GPIO_OUT;
}
#include "jp2.h"

int main(void) {
    uint64_t patterns[] = {0, UINT64_MAX, 1, UINT64_C(1) << 63};
    for (unsigned i = 0; i < 4; ++i) {
        samples = patterns[i];
        bool usb = jp2_select_usb();
#ifdef A2EXT_JP2
        assert(usb == (i == 0) && reads == 64);
#else
        assert(!usb && !reads);
#endif
        assert(output && !latch);
    }
    puts("JP2 selection and LED handoff passed");
}
