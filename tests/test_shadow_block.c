#include "../fw/video/shadow_block.h"
#include <assert.h>
#include <stdio.h>

static a2ext_shadow_t s;
static a2ext_block_t block;

static void sample(unsigned i, uint16_t address, uint8_t data, bool read, bool reset) {
    uint64_t pins = ((uint64_t)data << 26) | ((unsigned)!reset << 24) |
                    ((unsigned)read << 18) | ((unsigned)address << 2);
    block.low[i] = (uint32_t)pins;
    block.high[i] = (uint32_t)(pins >> 16);
}

int main(void) {
    a2ext_shadow_init(&s, true);
    for (unsigned i = 0; i < A2EXT_CAPTURE_BLOCK_WORDS; ++i)
        sample(i, 0x400, 0, true, false);
    sample(0, 0x401, 0xaa, false, false); // unknown bank
    sample(1, 0xc000, 0, false, false);
    sample(2, 0xc004, 0, false, false);
    sample(3, 0x400, 0xc1, false, false);
    sample(4, 0xc050, 0, true, false);
    sample(5, 0xc053, 0, true, false);
    sample(6, 0xc057, 0, true, false);
    sample(7, 0x2000, 0xff, false, false);
    sample(8, 0xc005, 0, false, false);
    sample(9, 0x400, 0xe2, false, false);
    assert(a2ext_block_valid(&block));
    video_apply_block(&s, &block);
    uint8_t v;
    assert(!a2ext_shadow_byte(&s, false, 0x401, &v));
    assert(a2ext_shadow_byte(&s, false, 0x400, &v) && v == 0xc1);
    assert(a2ext_shadow_byte(&s, true, 0x400, &v) && v == 0xe2);
    assert(a2ext_shadow_byte(&s, false, 0x2000, &v) && v == 0xff);
    assert((atomic_load(&s.flags) & 7) == (A2EXT_HIRES | A2EXT_MIXED));
    sample(10, 0, 0, true, true);
    video_apply_block(&s, &block);
    assert(!s.reset_held && atomic_load(&s.resets) == 1);
    a2ext_shadow_epoch(&s, 1);
    assert(!a2ext_shadow_byte(&s, false, 0x400, &v));
    // No MMU writes before the first text and HGR bytes on a cold boot.
    a2ext_shadow_init(&s, true);
    video_bank_defaults(&s);
    sample(1, 0x2001, 0x55, false, false);
    sample(2, 0x402, 0xbb, false, false);
    sample(11, 0x403, 0xcc, false, false); // after reset from auxiliary writes
    video_apply_block(&s, &block);
    assert(a2ext_shadow_byte(&s, false, 0x401, &v) && v == 0xaa);
    assert(a2ext_shadow_byte(&s, false, 0x2001, &v) && v == 0x55);
    assert(a2ext_shadow_byte(&s, true, 0x400, &v) && v == 0xe2);
    assert(a2ext_shadow_byte(&s, false, 0x403, &v) && v == 0xcc);
    assert(!atomic_load(&s.known));
    a2ext_shadow_epoch(&s, 2);
    sample(10, 0, 0, true, false);
    video_apply_block(&s, &block);
    assert(!a2ext_shadow_byte(&s, false, 0x401, &v));
    assert(!a2ext_shadow_byte(&s, true, 0x400, &v));
    puts("video block: banking, text/HGR writes, switch reads, reset and loss passed");
}
