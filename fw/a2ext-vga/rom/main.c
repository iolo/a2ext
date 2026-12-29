#include "rom_setup.h"
#include "bus_recovery.h"
#include "a2ext_blink.h"
#include "hardware/structs/busctrl.h"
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

static atomic_uint tag_faults, retries, reset_restarts, expected_tag, observed_tag, fault_us;

static atomic_uint overlaps, late_xor, fault_address, reset_edges;

static void status(void) {
    static const char *const names[] = {"waiting","running","setup","rx","tx","tag","address","overlap","queue"};
    char report[352];
    snprintf(report, sizeof report,
        VERSION_LABEL " bus=%s slot=%u expansion=%u missed=%u first=$%04X save=%u tags=%u want=%u got=%u at_us=%u retry=%u rearm=%u overlaps=%u xor=%08X addr=$%04X reset_diff=%u serial=%s\r\n",
        names[atomic_load(&state)], atomic_load(&slot_reads), atomic_load(&expansion_reads),
        atomic_load(&missed), atomic_load(&first_miss), (unsigned)atomic_load(&save_status),
        atomic_load(&tag_faults), atomic_load(&expected_tag), atomic_load(&observed_tag),
        atomic_load(&fault_us), atomic_load(&retries), atomic_load(&reset_restarts),
        atomic_load(&overlaps), atomic_load(&late_xor), atomic_load(&fault_address),
        atomic_load(&reset_edges), A2EXT_DEBUG_NAME);
    a2ext_debug_report(report);
}

static inline void count(atomic_uint *n) {
    atomic_store_explicit(n, atomic_load_explicit(n, memory_order_relaxed)+1, memory_order_relaxed);
}

// Same tagged, late-qualified PIO responder as the slot demo. No per-cycle
// DMA or second capture consumer. Tick 45 supplies the entire write byte.
static void bus_core(void) {
    a2ext_wait_host_clock(false);
    uint32_t start = time_us_32();
    unsigned attempts = 0;
    enum fault reason;
restart:
    // Reinitialize both FIFOs, program counters, ownership and tag seed.
    reason = SETUP;
    if (!rom_bus_setup()) goto fault;
    const uint32_t stall = 1u << (PIO_FDEBUG_RXSTALL_LSB + SM);
    pio0->fdebug = pio2->fdebug = stall;
    uint32_t tag = TAG_START;
    bool owned = false, reset_held = false, active = false;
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
        if ((result >> 23) != (tag & 0x1ff)) {
            // A speculative reply may already have reached the host.
            if (request || (result & (1u << 16))) active = true;
            atomic_store(&expected_tag, tag & 0x1ff);
            atomic_store(&observed_tag, result >> 23);
            reason = TAG;
            break;
        }
        if (--tag == 0) tag = TAG_START;
        if (video_reset_cycle(early, low, result)) {
            if ((low ^ (result << A2EXT_GPIO_RWB)) & (1u << A2EXT_GPIO_RES_N))
                count(&reset_edges);
            owned = false;
            active = true;
#ifdef DVI_ROM
            config_lock();
#endif
            if (!reset_held && !video_push(&video, 0, 0, true)) { reason = QUEUE; break; }
            reset_held = true;
            continue;
        }
        if ((early ^ low) & (0x1ffffu << A2EXT_GPIO_ADDR_BASE)) { reason = ADDRESS; break; }
        uint32_t diff = video_overlap(low, result);
        if (diff) {
            if (request || (result & (1u << 16))) active = true;
            atomic_store(&late_xor, diff);
            atomic_store(&fault_address, a);
            reason = OVERLAP;
            break;
        }
        reset_held = false;
        bool read = low & (1u << A2EXT_GPIO_RWB);
        if (a >= 0xc100 && a <= 0xcfff) {
            if (a == 0xcfff) { owned = false; continue; }
            bool slot = a < 0xc800;
            if (slot) {
                if (low & (1u << A2EXT_GPIO_IOSEL_N)) continue;
                active = true;
                owned = true;
            } else if (!owned || (low & (1u << A2EXT_GPIO_IOSTRB_N))) continue;
            if (!read) continue;
            count(slot ? &slot_reads : &expansion_reads);
        } else if (a >= 0xc090 && a < 0xc100 && !(low & (1u << A2EXT_GPIO_DEVSEL_N))) {
            active = true;
            if (!read) { config_write(a & 15, result >> 8); continue; }
            if ((a & 15) != 5) continue;
        } else {
            if (video_event(a, read)) {
                active = true;
                if (!video_push(&video, a, result >> 8, false)) { reason = QUEUE; break; }
#ifndef DVI_ROM
            } else if (!read && (a == 0xc021 || a == 0xc02a)) {
                active = true;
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
    rom_bus_release();
    if (reason == TAG || reason == OVERLAP) {
        uint32_t now = time_us_32();
        atomic_store(&fault_us, now - start);
        count(reason == TAG ? &tag_faults : &overlaps);
        atomic_store(&state, reason);
        if (video_startup_retry(start, now, attempts, active)) {
            ++attempts;
            count(&retries);
            a2ext_wait_host_clock(false);
        } else {
            // Never resume a running slot program after losing continuity.
            // Keep the LED code visible until an Apple hardware reset.
            a2ext_wait_host_clock(true);
#ifdef DVI_ROM
            config_lock();
#endif
            if (!video_push(&video, 0, 0, true)) { reason = QUEUE; goto fault; }
            count(&reset_restarts);
            start = time_us_32();
            attempts = 0;
        }
        goto restart;
    }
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
    a2ext_init();
#ifdef APPLE_MODEL_IIPLUS
    a2ext_shadow_init(&shadow, false);
#else
    a2ext_shadow_init(&shadow, true);
#endif
    video_bank_defaults(&shadow);
    vga_prepare_replies(&replies, firmware_rom);
    // Match the diagnostic ROM and Mockingboard slot core priority.
    hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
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
        if (a2ext_debug_read() == '?') status();
        enum fault bus = atomic_load(&state);
        a2ext_led(bus == RUNNING ? atomic_load(&missed) != 0 :
                  a2ext_blink(bus == WAITING ? 1 : bus, time_us_32()));
    }
}
