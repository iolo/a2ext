#pragma once
#include "applebus/buffers.h"
#include "fonts/textfont.h"
#include "render/render.h"
#include "config/config.h"

// Same hex keys as the VGA menu. Unassigned digits restore the US font.
static const uint8_t *const fonts[] = {
#ifdef APPLE_MODEL_IIPLUS
    textfont_iiplus_us, textfont_iiplus_videx_lowercase1,
    textfont_iiplus_videx_lowercase2, textfont_iiplus_pigfont,
    textfont_iiplus_jp_katakana,
#else
    textfont_iie_us_enhanced, textfont_iie_us_unenhanced,
    textfont_iie_us_reactive, textfont_iie_uk_enhanced,
    textfont_iie_fr_ca_enhanced, textfont_iie_de_enhanced,
    textfont_iie_spanish_enhanced, textfont_iie_it_enhanced,
    textfont_iie_hebrew_enhanced, textfont_iie_se_fi_enhanced,
#endif
    textfont_clone_pravetz_cyrillic
};
#define MAGIC 0x41445631u
#define default_character_rom fonts[0]

// Only core 1 touches the unlock state. A reset always closes the window.
static unsigned unlock;
void config_lock(void) { unlock = 0; }
static bool accept_command(uint8_t reg, uint8_t value) {
    if (reg == 15) {
        unlock = value == 11 ? 1 : (unlock == 1 && value == 22 ? 2 : 0);
        return false;
    }
    // An intervening register write cancels a partial unlock.
    if (unlock == 1) config_lock();
    return unlock == 2;
}
