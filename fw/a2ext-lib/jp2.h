#pragma once

// GPIO25 starts as an input. R6 pulls low with JP2 open. Only a stable
// low selects USB. A closed shunt or mixed samples select UART0.
static inline bool jp2_select_usb(void) {
    gpio_init(A2EXT_GPIO_LED);
    bool usb = false;
#ifdef A2EXT_JP2
    gpio_disable_pulls(A2EXT_GPIO_LED);
    busy_wait_us_32(100);
    usb = true;
    for (unsigned i = 0; i < 64; ++i) {
        if (gpio_get(A2EXT_GPIO_LED)) usb = false;
        busy_wait_us_32(2);
    }
    gpio_set_drive_strength(A2EXT_GPIO_LED, GPIO_DRIVE_STRENGTH_4MA);
#endif
    gpio_put(A2EXT_GPIO_LED, false);
    gpio_set_dir(A2EXT_GPIO_LED, GPIO_OUT);
    return usb;
}
