#include "rom_setup.h"
#include "protocol.h"
#include VIDEO_ROM_HEADER
#include "config.h"
#ifdef DVI_ROM
#include "applebus/buffers.h"
#include "render/render.h"
void dvi_rom_start(void);
#define VERSION_LABEL "DVI ROM v1"
#else
#define VERSION_LABEL "VGA ROM v3"
#include "render.h"
#include "vga.h"
#include "buffers.h"
#endif
#include <string.h>
#include "video_queue.h"
#include <stdio.h>
#include "pico/multicore.h"
#include "pico/stdlib.h"

static a2ext_shadow_t shadow;
static video_queue_t video;
static vga_replies_t replies;
enum fault { WAITING, RUNNING, SETUP, RX, TX, TAG, ADDRESS, OVERLAP, QUEUE };
static atomic_uint state, missed, first_miss, slot_reads, expansion_reads;
static char report[160];
static unsigned position;

static void status(uint32_t ch) {
    static const char *const names[] = {"waiting","running","setup","rx","tx","tag","address","overlap","queue"};
    if (ch != '?' || report[position]) return;
    position = 0;
    snprintf(report, sizeof report,
        VERSION_LABEL " bus=%s slot=%u expansion=%u missed=%u first=$%04X save=%u\r\n",
        names[atomic_load(&state)], atomic_load(&slot_reads), atomic_load(&expansion_reads),
        atomic_load(&missed), atomic_load(&first_miss), (unsigned)atomic_load(&save_status));
}

static inline void count(atomic_uint *n) {
    atomic_store_explicit(n, atomic_load_explicit(n, memory_order_relaxed)+1, memory_order_relaxed);
}

// Same tagged, late-qualified PIO responder as the slot demo. No per-cycle
// DMA or second capture consumer. Tick 45 supplies the entire write byte.
static void bus_core(void) {
    unsigned edges = 0;
    bool phi = gpio_get(A2EXT_GPIO_PHI0);
    while (edges < 32) {
        uint32_t pins = gpio_get_all();
        bool next = pins & (1u << A2EXT_GPIO_PHI0);
        if (!(pins & (1u << A2EXT_GPIO_RES_N))) edges = 0;
        else if (phi != next) ++edges;
        phi = next;
    }
    enum fault reason = SETUP;
    if (!rom_bus_setup()) goto fault;
    const uint32_t stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + SM);
    pio0->fdebug = pio2->fdebug = stall;
    uint32_t tag = TAG_START;
    bool owned = false, reset_held = false;
    atomic_store(&state, RUNNING);
    pio_enable_sm_multi_mask_in_sync(pio2, 0, 1u << SM, 1u << SM);
    for (;;) {
        uint32_t early = pio_sm_get_blocking(pio0, SM);
        if ((pio0->fdebug | pio2->fdebug) & stall) { reason = RX; break; }
        uint16_t a = early >> A2EXT_GPIO_ADDR_BASE;
        uint32_t request = vga_reply(&replies, early, owned);
        if (request) {
            if (request == REG_READ)
                request |= (uint32_t)atomic_load_explicit(&save_status, memory_order_relaxed) << 24;
            if (pio_sm_is_tx_fifo_full(pio2, SM)) { reason = TX; break; }
            pio_sm_put(pio2, SM, request | (tag << 6));
        }
        uint32_t low = pio_sm_get_blocking(pio0, SM);
        uint32_t result = pio_sm_get_blocking(pio2, SM);
        if ((pio0->fdebug | pio2->fdebug) & stall) { reason = RX; break; }
        if ((result >> 23) != (tag & 0x1ff)) { reason = TAG; break; }
        if ((early ^ low) & (0x1ffffu << A2EXT_GPIO_ADDR_BASE)) { reason = ADDRESS; break; }
        if ((low ^ (result << A2EXT_GPIO_RWB)) & demo_overlap_mask(low)) { reason = OVERLAP; break; }
        if (--tag == 0) tag = TAG_START;
        if (!(early & low & (1u << A2EXT_GPIO_RES_N))) {
            owned = false;
#ifdef DVI_ROM
            config_lock();
#endif
            if (!reset_held && !video_push(&video, 0, 0, true)) { reason = QUEUE; break; }
            reset_held = true;
            continue;
        }
        reset_held = false;
        bool read = low & (1u << A2EXT_GPIO_RWB);
        if (a >= 0xc100 && a <= 0xcfff) {
            if (a == 0xcfff) { owned = false; continue; }
            bool slot = a < 0xc800;
            if (slot) {
                if (low & (1u << A2EXT_GPIO_IOSEL_N)) continue;
                owned = true;
            } else if (!owned || (low & (1u << A2EXT_GPIO_IOSTRB_N))) continue;
            if (!read) continue;
            count(slot ? &slot_reads : &expansion_reads);
        } else if (a >= 0xc090 && a < 0xc100 && !(low & (1u << A2EXT_GPIO_DEVSEL_N))) {
            if (!read) { config_write(a & 15, result >> 8); continue; }
            if ((a & 15) != 5) continue;
        } else {
            if (video_event(a, read)) {
                if (!video_push(&video, a, result >> 8, false)) { reason = QUEUE; break; }
#ifndef DVI_ROM
            } else if (!read && (a == 0xc021 || a == 0xc02a)) {
                config_write(a == 0xc021 ? 6 : 7, result >> 8);
#endif
            }
            continue;
        }
        if (!(result & (1u << 16))) {
            if (!atomic_load_explicit(&missed, memory_order_relaxed))
                atomic_store_explicit(&first_miss, a, memory_order_relaxed);
            count(&missed);
        }
    }
    for (uint pin=A2EXT_GPIO_D0; pin<=A2EXT_GPIO_D7; ++pin) {
        gpio_set_dir(pin, GPIO_IN);
        gpio_set_function(pin, GPIO_FUNC_SIO);
    }
    pio_sm_set_enabled(pio2, SM, false);
    pio_sm_set_enabled(pio0, SM, false);
fault:
    atomic_store(&state, reason);
    while (true) tight_loop_contents();
}

#ifndef DVI_ROM
// Recreate the disk utility's HGR comparison on the VGA snapshot only.
// Drawing into the Apple II's $2000 page could overwrite a resident program.
static void dot(unsigned x, unsigned y, unsigned color) {
    unsigned pos = (y & 7)*1024 + ((y >> 3) & 7)*128 + (y >> 6)*40 + x/7;
    if (color & 4) hires_mainmem_page1[pos] |= 0x80;
    if (color & (1u << (x & 1))) hires_mainmem_page1[pos] |= 1u << (x % 7);
}
static void preview(void) {
    static const unsigned triangles[][3] = {
        {40,20,1}, {100,60,2}, {190,40,5}, {240,100,6}, {70,120,3}
    };
    soft_switches = SOFTSW_HIRES_MODE;
    soft_80col = soft_80store = soft_dhires = false;
    vga_prepare_frame();
    vga_skip_lines(48);
    memset(hires_mainmem_page1, 0, 8192);
    for (unsigned x=4; x<=275; ++x) { dot(x,4,3); dot(x,155,3); }
    for (unsigned y=4; y<=155; ++y) { dot(4,y,3); dot(275,y,3); }
    for (unsigned i=0; i<5; ++i) {
        unsigned x=triangles[i][0], y=triangles[i][1], c=triangles[i][2];
        for (unsigned j=0; j<=20; ++j) {
            dot(x-j/2,y+j,c);
            dot(x+j/2,y+j,c);
            dot(x-10+j,y+20,c);
        }
    }
    render_hires(false);
}
#endif

int main(void) {
    set_sys_clock_khz(252000, true);
    a2ext_init();
    a2ext_on_receive(status);
#ifdef APPLE_MODEL_IIPLUS
    a2ext_shadow_init(&shadow, false);
#else
    a2ext_shadow_init(&shadow, true);
#endif
    video_bank_defaults(&shadow);
    vga_prepare_replies(&replies, firmware_rom);
    multicore_launch_core1(bus_core);
#ifdef DVI_ROM
    dvi_rom_start();
    config_init();
#else
    config_init();
    render_init();
    vga_init();
    unsigned resets = 0;
#endif
    for (;;) {
        video_drain(&video, &shadow);
        config_poll();
#ifdef DVI_ROM
        dvi_snapshot(&shadow);
        render_frame();
#else
        unsigned now = atomic_load(&shadow.resets);
        if (now != resets) preview_active = false;
        resets = now;
        if (preview_active) preview();
        else render_frame(&shadow);
#endif
        a2ext_poll();
        for (unsigned i=0; i<16 && report[position]; ++i) {
            if (!a2ext_try_send(report[position])) break;
            ++position;
        }
        a2ext_led(atomic_load(&state) > RUNNING ? (time_us_32() & (1u << 18)) != 0 : atomic_load(&missed) != 0);
    }
}
