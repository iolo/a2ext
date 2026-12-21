/* Renderer frame copies; physical capture is provided by a2ext-lib. */
#include "buffers.h"
uint8_t apple_memory[MAX_ADDRESS], aux_memory[MAX_ADDRESS];
uint8_t character_rom[2*CHARACTER_ROM_SIZE];
volatile uint32_t soft_switches, internal_flags;
volatile uint8_t *text_p1=apple_memory+0x400, *text_p2=apple_memory+0x800;
volatile uint8_t *text_p3=aux_memory+0x400, *text_p4=aux_memory+0x800;
volatile uint8_t *hgr_p1=apple_memory+0x2000, *hgr_p2=apple_memory+0x4000;
volatile uint8_t *hgr_p3=aux_memory+0x2000, *hgr_p4=aux_memory+0x4000;

// A gap invalidates knowledge, but the last observed bytes remain in RAM.
// Keep them on screen until rewritten. Copy only pages used by this frame.
static void copy_page(const a2ext_shadow_t *s, unsigned base, unsigned size, bool aux) {
    for (unsigned i = base; i < base + size; ++i) {
        apple_memory[i] = atomic_load_explicit(&s->ram[0][i], memory_order_relaxed);
        if (aux) aux_memory[i] = atomic_load_explicit(&s->ram[1][i], memory_order_relaxed);
    }
}

void dvi_snapshot(const a2ext_shadow_t *s) {
    uint32_t f = atomic_load(&s->flags);
    soft_switches = f;
    bool page2 = (f & (A2EXT_80STORE | A2EXT_PAGE2)) == A2EXT_PAGE2;
    bool hires = (f & (A2EXT_TEXT | A2EXT_HIRES)) == A2EXT_HIRES;
    if (!hires || (f & A2EXT_MIXED))
        copy_page(s, page2 ? 0x800 : 0x400, 0x400, f & A2EXT_80COL);
    if (hires)
        copy_page(s, page2 ? 0x4000 : 0x2000, 0x2000, (f & A2EXT_80COL) && (f & A2EXT_DHIRES));
}
