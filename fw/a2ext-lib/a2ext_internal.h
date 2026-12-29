#pragma once
#include "a2ext.h"
void a2ext_latch_cycle(const a2ext_cycle_t *cycle);
void a2ext_serial_init(bool usb_data);
void a2ext_serial_poll(void);
