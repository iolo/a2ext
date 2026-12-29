#pragma once
#include <assert.h>
enum { GPIO_FUNC_UART = 2 };
static inline void gpio_set_function(unsigned pin, unsigned fn) {
    assert(pin <= 1 && fn == GPIO_FUNC_UART);
}
static inline void gpio_pull_up(unsigned pin) { assert(pin == 1); }
