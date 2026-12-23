#include "pico.h"
#include "buffers.h"
#include "render.h"
#include "vga.h"
#include "textfont/textfont.h"
#include "render_fixture.h"
#include "render_output.h"
#include "../fw/video/bank_defaults.h"
uint64_t host_time;
static struct vga_scanline scanlines[8];
static unsigned head;
void vga_prepare_frame(void) { memset(pixels,0,sizeof pixels); row=0; }
void vga_skip_lines(unsigned n) { row+=n; assert(row<=480); }
struct vga_scanline *vga_prepare_scanline(void) {
    struct vga_scanline *s=&scanlines[head++%8]; memset(s,0,sizeof *s); return s;
}
void vga_submit_scanline(struct vga_scanline *s) {
    assert(s->length<328);
    for(unsigned repeat=0;repeat<=s->repeat_count;++repeat) {
        unsigned x=0; assert(row<480);
        for(unsigned i=0;i<s->length*2;++i) {
            uint16_t v=(s->data[i/2]>>(16*(i&1)))&0xffff;
            const unsigned lengths[9]={1,0,0,0,8,7,4,3,2};
            unsigned jump=v>>9; assert(jump<9 && lengths[jump]);
            for(unsigned n=0;n<lengths[jump];++n) {
                assert(x<640);
                pixels[row][x][0]=((v>>6)&7)*255/7;
                pixels[row][x][1]=((v>>3)&7)*255/7;
                pixels[row][x][2]=(v&7)*255/7; ++x;
            }
        }
        assert(x>=560 && x<=640); ++row;
    }
}
int main(int argc,char **argv) {
    assert(argc==2);
#ifdef APPLE_MODEL_IIPLUS
    fixture(false); memcpy(character_rom,textfont_iiplus_us,sizeof character_rom);
#else
    fixture(true); memcpy(character_rom,textfont_iie_us_enhanced,sizeof character_rom);
#endif
    render_init();
    for(unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        uint32_t f=cases[i].flags;
#ifdef APPLE_MODEL_IIPLUS
        f &= 15;
#endif
        memset(main_memory, 0xa5, sizeof main_memory);
        memset(aux_memory, 0xa5, sizeof aux_memory);
        atomic_store(&shadow.flags, f);
        render_frame(&shadow); assert(row==432); save_frame(argv[1],cases[i].name);
    }
    host_time=1000000; atomic_store(&shadow.flags, A2EXT_TEXT);
    render_frame(&shadow); assert(row==432); save_frame(argv[1],"text40_flash");
#ifdef APPLE_MODEL_IIE
    // Enter both double modes through bus accesses with no prior $C07E write.
    a2ext_shadow_init(&shadow, true);
    video_bank_defaults(&shadow);
    access_bus(0xc00d, 0, false); // 80COL
    access_bus(0xc050, 0, true);
    access_bus(0xc056, 0, true);
    access_bus(0xc05e, 0, true);
    access_bus(0xc001, 0, false); // 80STORE, PAGE2 selects write bank
    access_bus(0xc055, 0, true);
    access_bus(0x400, 0x0f, false);
    access_bus(0xc054, 0, true);
    access_bus(0x400, 0xf0, false);
    render_frame(&shadow);
    for (unsigned x=0; x<14; ++x) {
        assert(pixels[48][40+x][0] == (x<7 ? 255 : 0));
        assert(pixels[56][40+x][0] == (x<7 ? 0 : 255));
    }
    access_bus(0xc057, 0, true);
    access_bus(0xc055, 0, true);
    access_bus(0x2000, 0x7f, false);
    access_bus(0xc054, 0, true);
    access_bus(0x2000, 0x01, false); // eight white dots across bank boundary
    render_frame(&shadow);
    for (unsigned x=0; x<16; ++x)
        assert(pixels[48][40+x][0] == (x<8 ? 255 : 0));
    assert(!(atomic_load(&shadow.known) & A2EXT_IOUDIS));
    access_bus(0xc05f, 0, false);
    assert(!(atomic_load(&shadow.flags) & A2EXT_DHIRES));
    access_bus(0xc07f, 0, false);
    access_bus(0xc05e, 0, true);
    assert(!(atomic_load(&shadow.flags) & A2EXT_DHIRES));
    access_bus(0xc07e, 0, false);
    access_bus(0xc05e, 0, false);
    assert(atomic_load(&shadow.flags) & A2EXT_DHIRES);
#endif
    puts("VGA: actual renderer replay, scanline bounds and dimensions passed");
}
