#pragma once
#include "pico.h"
static inline uint64_t get_absolute_time(void) { return time_us_64(); }
static inline uint64_t to_us_since_boot(uint64_t timestamp) { return timestamp; }
