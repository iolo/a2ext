#pragma once

#include <stdbool.h>
#include "a2ext_shadow.h"

extern void render_init();
extern void render_frame(const a2ext_shadow_t *shadow);

extern void update_text_flasher();
extern void render_text();
extern void render_text_line(unsigned int line, bool force_monocolor);

extern void render_lores();
extern void render_mixed_lores();

extern void generate_hires_tables();
extern void render_hires(bool mixed);
