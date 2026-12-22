#include "applebus/buffers.h"
#include "render/render.h"
#include "fonts/textfont.h"
#include "render_fixture.h"
#include "../fw/video/shadow_block.h"
#include "render_output.h"
uint64_t host_time;
struct dvi_inst dvi0;
bool mono_rendering,color_support,reload_colors;
uint8_t color_mode;
static uint32_t scanlines[8][962];
static bool busy[8];
void queue_remove_blocking_u32(queue_t *q,void *out) {
    (void)q;
    for (unsigned i=0;i<8;++i) if (!busy[i]) {
        busy[i]=true; memset(scanlines[i],0,sizeof scanlines[i]);
        scanlines[i][0]=scanlines[i][961]=0xdeadbeef;
        *(uint32_t**)out=&scanlines[i][1]; return;
    }
    assert(!"exhausted scanline pool");
}
static uint8_t decode(uint16_t t) {
    uint8_t q=(t&0xff)^((t&0x200)?0xff:0);
    return (q^(q<<1)^((t&0x100)?0:0xfe))&0xff;
}
void queue_add_blocking_u32(queue_t *q,const void *in) {
    (void)q; const uint32_t *buf=*(uint32_t*const*)in;
    unsigned index=0;
    while(index<8 && buf!=&scanlines[index][1]) ++index;
    assert(index<8 && busy[index]);
    assert(scanlines[index][0]==0xdeadbeef && scanlines[index][961]==0xdeadbeef);
    busy[index]=false;
    for(unsigned y=0;y<2;++y) {
        assert(row<432);
        for(unsigned x=0;x<640;++x)
            for(unsigned rgb=0;rgb<3;++rgb) {
                uint32_t v=buf[(2-rgb)*320+x/2]; assert(v<0x100000);
                pixels[row][x][rgb]=decode(v>>(10*(x&1)));
            }
        ++row;
    }
}
static void test_recovery(void) {
    a2ext_shadow_init(&shadow,true);
    video_bank_defaults(&shadow);
    access_bus(0x400,0xc1,false);
    access_bus(0x2000,0x7f,false);
    dvi_recover_shadow(&shadow,1);
    uint8_t v;
    assert(!atomic_load(&shadow.known));
    assert(!a2ext_shadow_byte(&shadow,false,0x400,&v));
    access_bus(0x401,0xc2,false);
    dvi_snapshot(&shadow);
    assert(apple_memory[0x400]==0xc1 && apple_memory[0x401]==0xc2);
    access_bus(0xc050,0,true);
    access_bus(0xc057,0,true);
    access_bus(0x2001,0x55,false);
    dvi_snapshot(&shadow);
    assert(apple_memory[0x2000]==0x7f && apple_memory[0x2001]==0x55);
    access_bus(0xc001,0,false);
    access_bus(0xc055,0,true);
    dvi_recover_shadow(&shadow,2);
    access_bus(0x2000,0x33,false);
    assert(a2ext_shadow_byte(&shadow,true,0x2000,&v) && v==0x33);
    access_bus(0xc054,0,true);
    access_bus(0x2000,0,false);
    dvi_snapshot(&shadow);
    assert(apple_memory[0x2000]==0);
}

int main(int argc,char **argv) {
    test_recovery();
    assert(argc==2);
#ifdef APPLE_MODEL_IIPLUS
    fixture(false); memcpy(character_rom,textfont_iiplus_us,2048);
#else
    fixture(true); memcpy(character_rom,textfont_iie_us_enhanced,2048);
#endif
    // The normal shadow API loses validity. The DVI frame must survive.
    dvi_recover_shadow(&shadow,1);
    DVI_INIT_RESOLUTION(640); tmds_color_load();
    for(unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        uint32_t flags=cases[i].flags;
#ifdef APPLE_MODEL_IIPLUS
        flags &= 15;
#endif
        atomic_store(&shadow.flags,flags);
        memset(apple_memory,0,sizeof apple_memory);
        memset(aux_memory,0,sizeof aux_memory);
        dvi_snapshot(&shadow);
        row=48; memset(pixels,0,sizeof pixels);
        render_frame(); assert(row==432);
        if (flags == A2EXT_HIRES) {
            // The patterned HGR fixture must produce visible pixels after loss.
            bool lit=false;
            for (unsigned y=48;y<432;++y)
                for (unsigned x=40;x<600;++x)
                    if (pixels[y][x][1]>127) lit=true;
            assert(lit);
        }
        save_frame(argv[1],cases[i].name);
    }
    host_time=1000000; atomic_store(&shadow.flags,A2EXT_TEXT); dvi_snapshot(&shadow); row=48; memset(pixels,0,sizeof pixels);
    render_frame(); assert(row==432); save_frame(argv[1],"text40_flash");
    // Exercise the setup ROM's monochrome paths with the last phosphor
    // table. Every lit dot should have red and green, with blue off.
    mono_rendering=true;
    color_mode=2;
    for(unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        uint32_t flags=cases[i].flags;
#ifdef APPLE_MODEL_IIPLUS
        flags &= 15;
#endif
        atomic_store(&shadow.flags,flags);
        dvi_snapshot(&shadow);
        row=48;
        render_frame();
        assert(row==432);
        bool lit=false;
        for(unsigned y=48;y<432;++y)
            for(unsigned x=40;x<600;++x) {
                assert(pixels[y][x][2] <= 1); // balanced TMDS black is 0/1
                if(pixels[y][x][0] > 250 && pixels[y][x][1] > 120) lit=true;
            }
        assert(lit);
    }
    puts("DVI: color and monochrome renderer replay, TMDS decoding and dimensions passed");
}
