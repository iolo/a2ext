// AppleII-VGA device_regs.c command protocol (MIT, see ../LICENSE).
#include "config.h"
#ifdef DVI_ROM
#include "rom/settings.h"
#else
#include "buffers.h"
#include "colors.h"
#include "textfont/textfont.h"
#endif
#include <string.h>
#include <stddef.h>
#ifndef CONFIG_HOST_TEST
#include "hardware/flash.h"
#include "hardware/sync.h"
#endif

// Prefer the original v2 pair, then two spare sectors below it.
// Never erase the current record or an unrecognized nonempty sector.
enum { SECTORS = 4, SAVED = 1, NO_SPACE, VERIFY_FAILED, COMMAND_LOSS };
#ifdef APPLE_MODEL_IIPLUS
#define MODEL 2
#else
#define MODEL 3
#endif
typedef struct {
    uint32_t magic, version, sequence;
#ifdef DVI_ROM
    uint8_t scan, mono, phosphor, palette;
#else
    uint8_t scan, mono, tint, smooth, fg, bg;
#endif
    uint8_t font[CHARACTER_ROM_SIZE];
    uint32_t checksum;
} settings_t;
#ifndef DVI_ROM
#define MAGIC 0x41475631u
#endif
#define VERSION (0x100u + MODEL)
static union { settings_t s; uint8_t bytes[2304]; } image;
_Static_assert(sizeof image == 2304, "flash page alignment");
#ifndef DVI_ROM
bool preview_active;
#endif
static unsigned offset;
static int current;
static uint32_t sequence;
_Atomic uint8_t save_status;

#ifdef CONFIG_HOST_TEST
static uint8_t storage[SECTORS][4096];
static const uint8_t *sector(unsigned n) { return storage[n]; }
static bool fail_program;
static void commit(unsigned n) {
    memset(storage[n], 0xff, sizeof storage[n]);
    if (!fail_program) memcpy(storage[n], image.bytes, sizeof image);
}
#else
static uint32_t sector_offset(unsigned n) {
    // Keep logical slots 0 and 1 at $FFE000 and $FFF000.
#ifdef DVI_ROM
    // Separate four sectors immediately below the VGA records.
    return PICO_FLASH_SIZE_BYTES - (5u + n) * FLASH_SECTOR_SIZE;
#else
    return PICO_FLASH_SIZE_BYTES - (n < 2 ? 2u - n : n + 1u) * FLASH_SECTOR_SIZE;
#endif
}
static const uint8_t *sector(unsigned n) {
    return (const uint8_t *)(XIP_BASE + sector_offset(n));
}
static void commit(unsigned n) {
    // This target is copy_to_ram. The other core services the bus exclusively
    // from SRAM (including its ROM bytes) and must never be locked out.
    uint32_t addr = sector_offset(n);
#ifndef DVI_ROM
    uint32_t irq = save_and_disable_interrupts();
#endif
    // DVI must service the DMA block lists every line. Its IRQ, vectors,
    // constants and scanline buffers all reside in SRAM during flash I/O.
    flash_range_erase(addr, FLASH_SECTOR_SIZE);
    flash_range_program(addr, image.bytes, sizeof image);
#ifndef DVI_ROM
    restore_interrupts(irq);
#endif
}
#endif

static uint32_t checksum(const settings_t *s) {
    uint32_t hash = 2166136261u;
    const uint8_t *p = (const uint8_t *)s;
    for (unsigned i=0; i<offsetof(settings_t, checksum); ++i)
        hash = (hash ^ p[i]) * 16777619u;
    return hash;
}
static bool valid(const settings_t *s) {
    return s->magic == MAGIC && s->version == VERSION &&
#ifdef DVI_ROM
           s->phosphor < 3 && s->palette < 3 && s->scan < 2 && s->mono < 2 &&
#else
           s->fg < 4 && s->bg < 4 &&
#endif
           s->checksum == checksum(s);
}
static void apply(void) {
    const settings_t *s = &image.s;
#ifdef DVI_ROM
    dvi0.scanline_emulation = s->scan;
    mono_rendering = s->mono;
    color_mode = s->phosphor;
    tmds_color_load_lores(s->palette);
    tmds_color_load_dhgr(s->palette);
#else
    soft_scanline_emulation = s->scan;
    soft_monochrom = s->mono;
    soft_force_alt_textcolor = s->tint;
    soft_smooth_hires = s->smooth;
    mono_fg_color = mono_fg_colors[s->fg];
    mono_bg_color = mono_bg_colors[s->bg];
#endif
    memcpy(character_rom, s->font, sizeof s->font);
}
static void defaults(void) {
    memset(&image, 0, sizeof image);
    image.s.magic = MAGIC;
    image.s.version = VERSION;
#ifndef DVI_ROM
    image.s.fg = image.s.bg = 1;
#endif
    memcpy(image.s.font, default_character_rom, CHARACTER_ROM_SIZE);
    apply();
}
static void load(void) {
    if (current < 0) { defaults(); return; }
    memcpy(image.bytes, sector(current), sizeof image);
    if (valid(&image.s)) apply();
    else defaults();
}
void config_init(void) {
    current = -1;
    sequence = 0;
    for (int i=0; i<SECTORS; ++i) {
        memcpy(image.bytes, sector(i), sizeof image);
        if (valid(&image.s) && (current < 0 || (int32_t)(image.s.sequence - sequence) > 0)) {
            current = i;
            sequence = image.s.sequence;
        }
    }
    load();
}
static bool available(unsigned n) {
    const uint8_t *p = sector(n);
    uint32_t header[2];
    memcpy(header, p, sizeof header);
    if (header[0] == MAGIC && header[1] == VERSION) return true;
    for (unsigned i=0; i<4096; ++i) if (p[i] != 0xff) return false;
    return true;
}
static uint8_t save(void) {
    unsigned n;
    for (n=0; n<SECTORS; ++n)
        if ((int)n != current && available(n)) break;
    if (n == SECTORS) return NO_SPACE;
    image.s.sequence = sequence + 1;
    image.s.checksum = checksum(&image.s);
    commit(n);
    if (memcmp(sector(n), image.bytes, sizeof image)) return VERIFY_FAILED;
    current = n;
    sequence = image.s.sequence;
    return SAVED;
}

typedef struct { uint8_t reg, value; } command_t;
#define COUNT 4096u
static command_t queue[COUNT];
static atomic_uint head, tail;
static atomic_bool dropped;
void config_write(uint8_t reg, uint8_t value) {
#ifdef DVI_ROM
    if (!accept_command(reg, value)) return;
#endif
    unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
    unsigned next = (h+1) % COUNT;
    if (next == atomic_load_explicit(&tail, memory_order_acquire)) {
        atomic_store(&dropped, true);
        atomic_store(&save_status, COMMAND_LOSS);
        return;
    }
    if (reg == 4 && value == 2) atomic_store(&save_status, 0x80);
    queue[h] = (command_t){reg, value};
    atomic_store_explicit(&head, next, memory_order_release);
}
void config_poll(void) {
    unsigned t = atomic_load_explicit(&tail, memory_order_relaxed);
    unsigned end = atomic_load_explicit(&head, memory_order_acquire);
    if (t == end) return;
    settings_t *s = &image.s;
    while (t != end) {
        command_t cmd = queue[t];
        uint8_t v = cmd.value;
        switch (cmd.reg) {
        case 0:
            if (v & 1) s->scan = true;
            if (v & 2) s->scan = false;
            break;
#ifdef DVI_ROM
        case 1: if (v < 3) s->phosphor = v; break;
        case 7: if (v < 3) s->palette = v; break;
#else
        case 1:
            if (v & 3) s->fg = v & 3;
            if (v & 0x30) s->bg = (v >> 4) & 3;
            if (v & 0x40) s->tint = true;
            if (v & 0x80) s->tint = false;
            break;
#endif
        case 2: offset = v * 8u; break;
        case 3:
            s->font[offset] = v;
            offset = (offset + 1) % CHARACTER_ROM_SIZE;
            break;
        case 4:
            if (v == 0 || v == 1) {
                if (v) load(); else defaults();
                atomic_store(&dropped, false);
            } else if (v == 2) {
                atomic_store(&save_status, atomic_load(&dropped) ? COMMAND_LOSS : save());
            } else if (v >= 16 && v < 32) {
#ifdef DVI_ROM
                unsigned index = v & 15;
                memcpy(s->font, index < sizeof fonts / sizeof *fonts ? fonts[index] : fonts[0], CHARACTER_ROM_SIZE);
#else
                memcpy(s->font, character_roms[v & 15], CHARACTER_ROM_SIZE);
#endif
            }
            break;
        case 6: s->mono = v >> 7; break;
#ifndef DVI_ROM
        case 7: s->smooth = v >> 7; break;
        case 8: preview_active = v != 0; break;
#endif
        }
        t = (t+1) % COUNT;
        atomic_store_explicit(&tail, t, memory_order_release);
    }
    apply();
}
