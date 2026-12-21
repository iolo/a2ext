#pragma once
#include "a2ext_shadow.h"
extern a2ext_shadow_t video_shadow;
void video_capture_start(void);
void video_poll(void);
void video_output_errors(uint32_t errors);
