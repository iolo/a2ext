#include "runtime.h"
#include "shadow_block.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include <stdio.h>
a2ext_shadow_t video_shadow;
static _Atomic bool ready;
static _Atomic uint32_t overflows, cycles, mismatches;
static char diagnostic_line[192];
static unsigned diagnostic_position;
static uint32_t output_errors;
static void __not_in_flash_func(bus_core)(void) {
    if (!a2ext_capture_start()) panic("capture resources unavailable");
    // Start with empty validity maps. Only subsequent epochs indicate loss.
    video_shadow.epoch = a2ext_capture_stats().epoch;
    atomic_store(&ready, true);
    static a2ext_block_t block;
    uint32_t total = 0;
    while (true) {
        if (a2ext_next_block(&block)) {
            video_apply_block(&video_shadow, &block);
            total += A2EXT_CAPTURE_BLOCK_WORDS;
            atomic_store_explicit(&cycles, total, memory_order_relaxed);
        } else {
            // Recovery is reported by a false return before the next valid block.
            a2ext_capture_stats_t stats = a2ext_capture_stats();
            if (stats.epoch != video_shadow.epoch) {
#ifdef A2EXT_DVI
                dvi_recover_shadow(&video_shadow, stats.epoch);
#else
                a2ext_shadow_epoch(&video_shadow, stats.epoch);
#endif
                atomic_store_explicit(&mismatches, a2ext_block_mismatches(), memory_order_relaxed);
                atomic_store_explicit(&overflows, stats.overflows, memory_order_relaxed);
            }
        }
    }
}
static void diagnostic(uint32_t byte) {
    if (byte != '?' || diagnostic_line[diagnostic_position]) return;
    diagnostic_position=0;
    snprintf(diagnostic_line,sizeof diagnostic_line,"\r\ncycles=%lu overflow=%lu mismatch=%lu flags=%08lx known=%08lx resets=%lu drops=%lu video_errors=%lu\r\n",
        (unsigned long)atomic_load(&cycles), (unsigned long)atomic_load(&overflows),
        (unsigned long)atomic_load(&mismatches), (unsigned long)atomic_load(&video_shadow.flags),
        (unsigned long)atomic_load(&video_shadow.known), (unsigned long)atomic_load(&video_shadow.resets),
        (unsigned long)a2ext_callback_drops(), (unsigned long)output_errors);

}
void video_capture_start(void) {
#ifdef APPLE_MODEL_IIPLUS
    a2ext_shadow_init(&video_shadow, false);
#else
    a2ext_shadow_init(&video_shadow, true);
#endif
    video_bank_defaults(&video_shadow);
    a2ext_init();
    a2ext_on_receive(diagnostic);
    multicore_launch_core1(bus_core);
    while (!atomic_load(&ready)) tight_loop_contents();
}
void video_output_errors(uint32_t errors) { output_errors=errors; }
void video_poll(void) {
    a2ext_poll();
    for (unsigned i=0; i<16 && diagnostic_line[diagnostic_position]; ++i) {
        if (!a2ext_try_send((uint8_t)diagnostic_line[diagnostic_position])) break;
        ++diagnostic_position;
    }
}
