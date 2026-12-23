#include "../fw/a2ext-vga/rom/video_queue.h"
#include <assert.h>
#include <stdio.h>

static a2ext_shadow_t s;
static video_queue_t queue;

static void sample(uint16_t address, uint8_t data, bool read) {
    if (video_event(address, read)) assert(video_push(&queue, address, data, false));
}

int main(void) {
    a2ext_shadow_init(&s, true);
    sample(0x401, 0xaa, false); // unknown bank
    sample(0xc000, 0, false);
    sample(0xc004, 0, false);
    sample(0x400, 0xc1, false);
    sample(0xc050, 0, true);
    sample(0xc053, 0, true);
    sample(0xc057, 0, true);
    sample(0x2000, 0xff, false);
    sample(0xc005, 0, false);
    sample(0x400, 0xe2, false);
    video_drain(&queue, &s);
    uint8_t v;
    assert(!a2ext_shadow_byte(&s, false, 0x401, &v));
    assert(a2ext_shadow_byte(&s, false, 0x400, &v) && v == 0xc1);
    assert(a2ext_shadow_byte(&s, true, 0x400, &v) && v == 0xe2);
    assert(a2ext_shadow_byte(&s, false, 0x2000, &v) && v == 0xff);
    assert((atomic_load(&s.flags) & 7) == (A2EXT_HIRES | A2EXT_MIXED));
    assert(video_push(&queue, 0, 0, true));
    sample(0x403, 0xcc, false);
    video_drain(&queue, &s);
    assert(!s.reset_held && atomic_load(&s.resets) == 1);
    assert(a2ext_shadow_byte(&s, false, 0x403, &v) && v == 0xcc);
    assert(!atomic_load(&s.known));

    // No MMU writes before the first text and HGR bytes on a cold boot.
    a2ext_shadow_init(&s, true);
    video_bank_defaults(&s);
    sample(0x401, 0xaa, false);
    sample(0x2001, 0x55, false);
    sample(0x401, 0xbb, true); // ordinary reads never enter the event queue
    video_drain(&queue, &s);
    assert(a2ext_shadow_byte(&s, false, 0x401, &v) && v == 0xaa);
    assert(a2ext_shadow_byte(&s, false, 0x2001, &v) && v == 0x55);
    puts("video queue: banking, text/HGR writes, switch reads and reset passed");
}
