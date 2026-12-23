#include "hardware/irq.h"
#include "pico/stdlib.h"
#include "a2ext_pins.h"
#include "applebus/buffers.h"
#include "render/render.h"
struct dvi_inst dvi0;
uint8_t color_mode;
bool mono_rendering, color_support, reload_colors;
static struct dvi_serialiser_cfg serial = {
    .pio=pio1, .sm_tmds={0,1,2},
    .pins_tmds={A2EXT_GPIO_DVI_D0_P,A2EXT_GPIO_DVI_D1_P,A2EXT_GPIO_DVI_D2_P},
    .pins_clk=A2EXT_GPIO_DVI_CLK_P, .invert_diffpairs=false,
};
void dvi_rom_start(void) {
    DVI_INIT_RESOLUTION(640);
    tmds_color_load();
    dvi0.timing=&dvi_timing_640x480p_60hz; dvi0.ser_cfg=&serial;
    uint lock=spin_lock_claim_unused(true);
    dvi_init(&dvi0,lock,lock);
    dvi_register_irqs_this_core(&dvi0,DMA_IRQ_0);
    irq_set_priority(DMA_IRQ_0, PICO_DEFAULT_IRQ_PRIORITY);
    dvi_start(&dvi0);
}
