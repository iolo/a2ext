/* Adapted from AppleII-VGA (Mark Aikens / David Kuder), MIT; see LICENSE. */
#include "render.h"
#include "buffers.h"
#include "vga.h"

#ifndef A2EXT_VIDEO_TEST_PATTERN
// Display pages are aligned to whole groups of eight validity bits.
static void copy_page(const a2ext_shadow_t *s, bool aux, unsigned base, unsigned size) {
    uint8_t *dst = aux ? aux_memory : main_memory;
    for (unsigned i = base; i < base + size; i += 8) {
        uint8_t mask = atomic_load_explicit(&s->valid[aux][i >> 3], memory_order_acquire);
        for (unsigned j = 0; j < 8; ++j)
            dst[i+j] = (mask & (1u << j)) ?
                atomic_load_explicit(&s->ram[aux][i+j], memory_order_relaxed) : 0;
    }
}

static void snapshot(const a2ext_shadow_t *s) {
    uint32_t f = atomic_load(&s->flags);
    soft_switches = f & 15;
    soft_80col = f & A2EXT_80COL;
    soft_80store = f & A2EXT_80STORE;
    soft_altcharset = f & A2EXT_ALTCHAR;
    soft_dhires = f & A2EXT_DHIRES;
    soft_video7_mode = VIDEO7_MODE_140x192;

    bool page2 = is_page2_display_enabled();
    bool hires = (f & (A2EXT_TEXT | A2EXT_HIRES)) == A2EXT_HIRES;
    if (!hires || (f & A2EXT_MIXED)) {
        unsigned base = page2 ? 0x800 : 0x400;
        copy_page(s, false, base, 0x400);
        if (soft_80col) copy_page(s, true, base, 0x400);
    }
    if (hires) {
        unsigned base = page2 ? 0x4000 : 0x2000;
        copy_page(s, false, base, 0x2000);
        if (soft_dhires && (soft_80col || soft_80store))
            copy_page(s, true, base, 0x2000);
    }
}
#endif

void render_init(void) { generate_hires_tables(); }
void render_frame(const a2ext_shadow_t *shadow) {
    update_text_flasher();
#ifdef A2EXT_VIDEO_TEST_PATTERN
    (void)shadow;
    render_vga_testpattern();
#else
    // Queue the VSYNC wait before spending frame time on the snapshot.
    vga_prepare_frame();
    vga_skip_lines(48);
    snapshot(shadow);
    switch (soft_switches & SOFTSW_MODE_MASK) {
    case 0: render_lores(); break;
    case SOFTSW_MIX_MODE: render_mixed_lores(); break;
    case SOFTSW_HIRES_MODE: render_hires(false); break;
    case SOFTSW_HIRES_MODE|SOFTSW_MIX_MODE: render_hires(true); break;
    default: render_text(); break;
    }
#endif
}
