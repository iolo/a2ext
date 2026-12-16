#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include "runtime.h"
#include "buffers.h"
#include "render.h"
#include "vga.h"
#include "textfont/textfont.h"
#include <string.h>
int main(void) {
    set_sys_clock_khz(126000,true);
    video_capture_start();
#ifdef APPLE_MODEL_IIPLUS
    memcpy(character_rom,textfont_iiplus_us,sizeof character_rom);
#else
    memcpy(character_rom,textfont_iie_us_enhanced,sizeof character_rom);
#endif
    render_init(); vga_init();
    uint32_t last_losses = 0, last_loss_time = 0;
    for (;;) {
        render_frame(&video_shadow);
        video_poll();
        uint32_t losses = atomic_load_explicit(&video_shadow.losses, memory_order_relaxed);
        uint32_t now = time_us_32();
        if (losses != last_losses) {
            last_losses = losses;
            last_loss_time = now;
            a2ext_led(true);
        } else if (now - last_loss_time >= 500000u) {
            a2ext_led(false);
        }
    }
}
