#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>

// One bus producer on core 1, one frame-boundary consumer on core 0.
extern _Atomic uint8_t save_status;
void config_init(void);
void config_write(uint8_t reg, uint8_t value);
void config_poll(void);
#ifdef DVI_ROM
void config_lock(void);
#else
extern bool preview_active;
#endif
