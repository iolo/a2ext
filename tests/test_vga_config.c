#include <assert.h>
#include <stdio.h>
#include "protocol.h"
#include "bus_recovery.h"
#include "video_queue.h"
#define CONFIG_HOST_TEST
#include "config.c"

const uint8_t *default_character_rom = textfont_iie_us_enhanced;
const uint8_t *character_roms[16] = {textfont_iie_us_enhanced, textfont_iiplus_us};

static void write_bus(uint16_t a, uint8_t v) {
    a2ext_cycle_t c = {.address=a, .devsel=a>=0xc0f0, .data=v};
    int reg = vga_register(&c);
    assert(reg >= 0);
    config_write(reg, v);
}
static void test_queue(void) {
    static video_queue_t queue;
    static a2ext_shadow_t shadow;
    a2ext_shadow_init(&shadow, true);
    video_bank_defaults(&shadow);
    for (unsigned a=0; a<65536; ++a) {
        bool mode = (a>=0xc050 && a<=0xc057) || a==0xc05e || a==0xc05f;
        assert(video_event(a,true)==mode);
        assert(video_event(a,false)==(mode || (a>=0xc000 && a<=0xc00f) ||
            a==0xc07e || a==0xc07f || (a>=0x400 && a<0xc00) || (a>=0x2000 && a<0x6000)));
    }
    for (unsigned i=1; i<VIDEO_EVENTS; ++i)
        assert(video_push(&queue, 0x400, 0xc1, false));
    assert(!video_push(&queue, 0x400, 0x42, false));
    video_drain(&queue, &shadow);
    assert(video_push(&queue, 0xc005, 0, false));
    assert(video_push(&queue, 0x400, 0xc2, false));
    assert(video_push(&queue, 0, 0, true));
    assert(video_push(&queue, 0x401, 0xc3, false));
    video_drain(&queue, &shadow);
    uint8_t v;
    assert(a2ext_shadow_byte(&shadow, false, 0x400, &v) && v==0xc1);
    assert(a2ext_shadow_byte(&shadow, true, 0x400, &v) && v==0xc2);
    assert(a2ext_shadow_byte(&shadow, false, 0x401, &v) && v==0xc3);
}

int main(void) {
    const uint32_t reset_pin = 1u << A2EXT_GPIO_RES_N;
    const uint32_t ctrl = reset_pin | (1u << A2EXT_GPIO_PHI0) | (1u << A2EXT_GPIO_RWB);
    for (unsigned sample = 0; sample < 8; ++sample) {
        uint32_t early = sample & 1 ? ctrl : ctrl ^ reset_pin;
        uint32_t late = sample & 2 ? ctrl : ctrl ^ reset_pin;
        uint32_t data = (sample & 4 ? ctrl : ctrl ^ reset_pin) >> A2EXT_GPIO_RWB;
        assert(video_reset_cycle(early, late, data) == (sample != 7));
    }
    assert(video_overlap(ctrl, ctrl >> A2EXT_GPIO_RWB) == 0);
    for (unsigned pin = 18; pin <= 22; ++pin)
        assert(video_overlap(ctrl, (ctrl ^ (1u << pin)) >> A2EXT_GPIO_RWB) == (1u << pin));
    assert(video_overlap(ctrl, (ctrl >> A2EXT_GPIO_RWB) ^ 0xff00u) == 0);
    uint32_t write = reset_pin | (0xc095u << A2EXT_GPIO_ADDR_BASE);
    assert(video_overlap(write, (write >> A2EXT_GPIO_RWB) ^ 0x0100u) == (1u << A2EXT_GPIO_D0));
    assert(video_startup_retry(100, 101, 0, false));
    assert(video_startup_retry(100, 2099, 1, false));
    assert(!video_startup_retry(100, 2100, 0, false));
    assert(!video_startup_retry(100, 101, 2, false));
    assert(!video_startup_retry(100, 101, 0, true));
    assert(video_startup_retry(UINT32_MAX - 10, 5, 1, false));
    test_queue();
    unsigned controls = (1u<<24) | (1u<<22) | (1u<<18);
    static vga_replies_t replies;
    uint8_t rom[4096];
    for (unsigned i=0; i<4096; ++i) rom[i] = (uint8_t)i;
    vga_prepare_replies(&replies, rom);
    for (unsigned a=0; a<=0xffff; ++a) {
        unsigned pins = controls | (a<<2);
        unsigned want = a<0xc000 || a>0xcfff ? 0 : a>=0xc800 ? (a==0xcfff ? 0 : EXP_READ) :
                        a>=0xc100 ? SLOT_READ : a>=0xc090 && (a&15)==5 ? REG_READ : 0;
        unsigned packed = want;
        if (want==EXP_READ || want==SLOT_READ) packed |= (a&255u)<<24;
        assert(vga_reply(&replies, pins, true)==packed);
        assert(vga_reply(&replies, pins, false)==(want==EXP_READ ? 0 : packed));
        assert(vga_candidate(pins, true)==want);
        assert(vga_candidate(pins, false)==(want==EXP_READ ? 0 : want));
        for (unsigned bit=18; bit<=24; bit+=bit==18 ? 4 : 2) {
            assert(!vga_candidate(pins & ~(1u<<bit), true));
            assert(!vga_reply(&replies, pins & ~(1u<<bit), true));
        }
    }
    a2ext_cycle_t other = {.address=0xc0f4};
    assert(vga_register(&other)<0);
    memset(storage, 0xff, sizeof storage);
    config_init();
    write_bus(0xc0f0,1);
    write_bus(0xc0f1,0x62);
    write_bus(0xc021,0x80);
    write_bus(0xc02a,0x80);
    write_bus(0xc0f4,17);
    config_poll();
    assert(soft_monochrom && soft_smooth_hires && soft_force_alt_textcolor);
    assert(soft_scanline_emulation && mono_bg_color==mono_bg_colors[2] && mono_fg_color==mono_fg_colors[2]);
    assert(!memcmp(character_rom, textfont_iiplus_us, sizeof character_rom));
    write_bus(0xc0f2,255);
    for (int i=0; i<9; ++i) write_bus(0xc0f3, i+1);
    write_bus(0xc0f4,2);
    assert(save_status==0x80);
    config_poll();
    assert(save_status==1 && character_rom[2047]==8 && character_rom[0]==9);
    write_bus(0xc0f4,0);
    config_poll();
    assert(!soft_scanline_emulation && !soft_monochrom && !soft_smooth_hires);
    write_bus(0xc0f4,1);
    config_poll();
    assert(soft_scanline_emulation && character_rom[0]==9);
    write_bus(0xc0f0,2);
    write_bus(0xc0f4,2);
    config_poll();
    config_init();
    assert(!soft_scanline_emulation);
    storage[1][25] ^= 1;
    config_init();
    assert(soft_scanline_emulation);
    storage[2][0] = storage[3][0] = 0;
    storage[1][0] = 0;
    write_bus(0xc0f4,2);
    config_poll();
    assert(save_status == NO_SPACE && storage[1][0] == 0);
    config_init();
    assert(sequence == 1 && soft_scanline_emulation);
    // A foreign byte at the very end of flash must not block the next save.
    memset(storage, 0xff, sizeof storage);
    storage[1][4095] = 0x42;
    config_init();
    for (int i=0; i<6; ++i) {
        write_bus(0xc0f0, (i & 1) ? 2 : 1);
        write_bus(0xc0f4, 2);
        config_poll();
        assert(save_status == 1);
        config_init();
        assert(sequence == (unsigned)i+1 && soft_scanline_emulation == !(i & 1));
        assert(storage[1][4095] == 0x42);
    }
    // The last spare is still usable if the first spare belongs to another model.
    memset(storage[2], 0xff, sizeof storage[2]);
    uint32_t foreign[] = {MAGIC, VERSION ^ 1u};
    memcpy(storage[2], foreign, sizeof foreign);
    config_init();
    assert(current == 0 && sequence == 5);
    write_bus(0xc0f0, 2);
    write_bus(0xc0f4, 2);
    config_poll();
    config_init();
    assert(save_status == SAVED && current == 3 && sequence == 6);
    assert(!memcmp(storage[2], foreign, sizeof foreign));

    fail_program = true;
    write_bus(0xc0f4, 2);
    config_poll();
    assert(save_status == VERIFY_FAILED);
    config_init();
    assert(sequence == 6 && !soft_scanline_emulation);
    fail_program = false;
    atomic_store(&dropped, true);
    write_bus(0xc0f4, 2);
    config_poll();
    assert(save_status == COMMAND_LOSS);
    puts("VGA: bus qualification, disk commands, glyph wrap, save/reload and corruption fallback passed");
}
