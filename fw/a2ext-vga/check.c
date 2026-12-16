#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "a2ext_pins.h"
#include "render.h"
#include "vga.h"

// Exercise the real VGA pipeline without starting bus capture or core 1.
int main(void) {
    gpio_init(A2EXT_GPIO_LED);
    gpio_put(A2EXT_GPIO_LED, true);
    gpio_set_dir(A2EXT_GPIO_LED, GPIO_OUT);
    set_sys_clock_khz(126000, true);
    vga_init();

    unsigned frames = 0;
    for (;;) {
        render_vga_testpattern();
        // A stalled DMA queue also stops this heartbeat.
        if (++frames == 30) {
            gpio_xor_mask(1u << A2EXT_GPIO_LED);
            frames = 0;
        }
    }
}
