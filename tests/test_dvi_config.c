#include <assert.h>
#include <stdio.h>
#define CONFIG_HOST_TEST
#include "../fw/a2ext-vga/rom/config.c"

struct dvi_inst dvi0;
bool mono_rendering;
uint8_t color_mode;

static void command(uint8_t reg, uint8_t value) {
    config_write(reg, value);
    config_poll();
}

int main(void) {
    memset(storage, 0xff, sizeof storage);
    storage[0][0] = 0x42; // occupied by unrelated data
    config_init();
    assert(!mono_rendering && !color_mode && !dvi0.scanline_emulation);
    assert(!memcmp(character_rom, fonts[0], CHARACTER_ROM_SIZE));
    uint32_t original[48];
    memcpy(original, tmds_lorescolor, sizeof original);
    command(15,22);
    command(4,2);
    assert(!save_status);
    command(15,11);
    command(0,1);
    command(15,22);
    command(4,2);
    assert(!save_status && !dvi0.scanline_emulation);
    command(15,11);
    command(15,22);
    command(0,1);
    command(1,2);
    command(6,128);
    command(7,2);
    command(4,17);
    assert(!memcmp(character_rom, fonts[1], CHARACTER_ROM_SIZE));
    assert(memcmp(original, tmds_lorescolor, sizeof original));
    config_write(4,2);
    assert(save_status == 0x80);
    config_poll();
    assert(save_status == SAVED && current == 1 && storage[0][0] == 0x42);
    command(4,0);
    assert(!color_mode && !mono_rendering && !dvi0.scanline_emulation);
    assert(!memcmp(original, tmds_lorescolor, sizeof original));
    command(4,1);
    assert(color_mode == 2 && mono_rendering && dvi0.scanline_emulation);
    assert(!memcmp(character_rom, fonts[1], CHARACTER_ROM_SIZE));
    command(1,1);
    command(4,2);
    assert(current == 2 && save_status == SAVED);
    config_init();
    assert(color_mode == 1);
    storage[2][10] ^= 1;
    config_init();
    assert(current == 1 && color_mode == 2);
    command(1,255);
    assert(color_mode == 2);
    command(15,0);
    command(4,0);
    assert(color_mode == 2);
    command(15,11);
    command(15,22);
    config_lock();
    command(4,0);
    assert(color_mode == 2);
    command(15,11);
    command(15,22);
    fail_program = true;
    command(4,2);
    assert(save_status == VERIFY_FAILED && current == 1);
    fail_program = false;
    memset(storage[2], 0x42, sizeof storage[2]);
    memset(storage[3], 0x42, sizeof storage[3]);
    command(4,2);
    assert(save_status == NO_SPACE && current == 1);
    config_init();
    assert(current == 1 && color_mode == 2 && storage[0][0] == 0x42);
    puts("DVI ROM: unlock, settings, palette, fonts, saves and recovery passed");
}
