#include "applebus/buffers.h"
#include "render.h"
void render_frame(void) {
    update_text_flasher();
    bool dbl=(soft_switches&(SOFTSW_DGR|SOFTSW_80COL))==(SOFTSW_DGR|SOFTSW_80COL);
    switch (soft_switches&SOFTSW_MODE_MASK) {
    case 0: if(dbl) render_dgr(); else render_lores(); break;
    case SOFTSW_MIX_MODE: if(dbl) render_mixed_dgr(); else render_mixed_lores(); break;
    case SOFTSW_HIRES_MODE: if(dbl) render_dhgr(); else render_hires(); break;
    case SOFTSW_HIRES_MODE|SOFTSW_MIX_MODE: if(dbl) render_mixed_dhgr(); else render_mixed_hires(); break;
    default: render_text(); break;
    }
}
