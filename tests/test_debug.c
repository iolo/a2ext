// Native replay of the same paired blocks, trigger engine and console as the UF2.
#include "monitor.h"
#include "bus.h"
#include "mailbox.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Stand in for the independent responder core. The terminal fixture echoes
// queued bytes through the production rings when a status snapshot is taken.
mailbox_t to_apple, from_apple;
static bool enabled, echo;
void a2ext_irq(bool on) { (void)on; }
void a2ext_nmi(bool on) { (void)on; }
bool rom_enabled(void) { return enabled; }
bool demo_bus_started(void) { return enabled; }
bool demo_slot_selected(void) { return false; }
const char *rom_fault(void) { return NULL; }
demo_rom_stats_t demo_rom_stats(void) { return (demo_rom_stats_t){0}; }
void rom_set_enabled(bool on) {
    enabled = on;
    if (!on) atomic_store(&to_apple.tail, atomic_load(&to_apple.head));
}

static monitor_t monitor;
static a2ext_block_t block;
static a2ext_capture_stats_t stats = {.epoch=1};

static void put(unsigned i, uint16_t addr, uint8_t data, bool read, bool reset) {
    uint64_t pins = ((uint64_t)data << 26) | ((uint32_t)addr << 2) |
                    (read << 18) | (!reset << 24) | (7u << 19);
    if (addr >> 8 == 0xc7) pins &= ~(1ull << 20);
    if (addr >= 0xc800 && addr <= 0xcfff) pins &= ~(1ull << 21);
    if (addr >> 4 == 0xc0f) pins &= ~(1ull << 19);
    block.low[i] = pins;
    block.high[i] = pins >> 16;
}

static void replay(void) {
    if (a2ext_block_valid(&block)) {
        ++stats.blocks;
        monitor_block(&monitor,&block);
    } else {
        ++stats.overflows;
        ++stats.epoch;
    }
    monitor_sync(&monitor,stats);
}

static void pattern(void) {
    for (unsigned i=0; i<A2EXT_CAPTURE_BLOCK_WORDS; ++i) put(i,0x8000+i,i,true,false);
    put(0,0xc004,0,false,false); // RAMWRT main
    put(1,0x300,0xc1,false,false);
    put(2,0xc005,0,false,false); // RAMWRT aux
    put(3,0x300,0xfe,false,false);
    put(4,0xc0f0,0x80,true,false);
    put(5,0xc800,0x41,true,false);
    put(6,0xc700,0xff,true,true);
    put(7,0xc700,0x42,false,false);
    put(8,0xc700,0xa9,true,false);
    put(9,0xc004,0,false,false);
    put(10,0x300,0xc1,false,false);
    put(11,0xc005,0,false,false);
    put(12,0x300,0xfe,false,false);
}

uint32_t a2ext_callback_drops(void) { return 0; }
void emit(const char *s) { puts(s); fflush(stdout); }

void submit(const request_t *q, reply_t *r) {
    if (enabled && echo) {
        uint8_t data[MAIL_SIZE];
        unsigned n = mail_read(&to_apple,data,MAIL_SIZE);
        assert(mail_write(&from_apple,data,n));
    }
    r->running = true;
    r->pins = block.low[8] | ((uint64_t)block.high[8] << 16);
    monitor_request(&monitor,q,r);
    if (q->op == ARM || q->op == WATCH) replay();
}

static void blank(void) {
    for (unsigned i=0; i<A2EXT_CAPTURE_BLOCK_WORDS; ++i) put(i,0x8000,0,true,false);
}

static void banner(const char *text) {
    blank();
    for (unsigned i=0; text[i]; ++i) put(i,0x40f+i,0x80 | text[i],false,false);
    replay();
}

static void detection(void) {
    reply_t r;
    request_t status = {.op=STATUS};
    monitor_init(&monitor,stats);
    blank();
    put(0,0x413,0xc5,false,false);
    put(1,0x415,0xdd,false,false);
    replay();
    submit(&status,&r);
    assert(!r.identified); // Two characters alone are ambiguous.
    banner("APPLE ");
    blank();
    put(0,0,0,true,true);
    put(1,0x415,0xdd,false,false);
    put(2,0x416,0xdb,false,false);
    replay();
    assert(!monitor.identified);
    monitor_init(&monitor,stats);
    banner("APPLE ");
    ++stats.epoch;
    monitor_sync(&monitor,stats);
    blank();
    put(0,0x415,0xdd,false,false);
    put(1,0x416,0xdb,false,false);
    replay();
    assert(!monitor.identified);
    monitor.boot_blocks = 1;
    blank();
    replay();
    banner("APPLE ][");
    assert(!monitor.identified);
    blank();
    put(0,0,0,true,true);
    put(1,0xc004,0,false,false);
    put(2,0x300,0x42,false,false);
    replay();
    banner("Apple ][");
    submit(&status,&r);
    uint8_t byte;
    assert(r.identified && r.iie && r.info.state == LOST);
    assert(a2ext_shadow_byte(&monitor.shadow,false,0x300,&byte) && byte == 0x42);
    banner("APPLE ][");
    assert(monitor.shadow.iie); // Model is latched.
    monitor_init(&monitor,stats);
    banner("Apple ");
    blank();
    put(0,0x417,0xe5,false,false);
    put(1,0x416,0xaf,false,false);
    put(2,0x415,0xaf,false,false);
    replay();
    assert(monitor.identified && monitor.shadow.iie);
    monitor_init(&monitor,stats);
    banner("APPLE ][");
    assert(monitor.identified && !monitor.shadow.iie);
    assert(a2ext_shadow_byte(&monitor.shadow,false,0x40f,&byte) && byte == 0xc1);
    stats = (a2ext_capture_stats_t){.epoch=1};
}

static void override_model(void) {
    reply_t r;
    request_t set = {.op=SET_MODEL, .setting=MODEL_IIPLUS};
    request_t trace = {.op=TRACE};
    request_t status = {.op=STATUS};
    uint8_t byte;
    monitor_init(&monitor,stats);
    banner("Apple //e");
    pattern();
    replay();
    submit(&trace,&r);
    unsigned count = r.info.count;
    assert(a2ext_shadow_byte(&monitor.shadow,true,0x300,&byte));
    submit(&set,&r);
    assert(r.manual && !r.iie && r.identified && r.info.state == FROZEN);
    assert((r.known & A2EXT_AUXWRITE) && !(r.switches & A2EXT_AUXWRITE));
    assert(!a2ext_shadow_byte(&monitor.shadow,true,0x300,&byte));
    replay(); // Includes host reset and writes to IIe switches.
    banner("Apple ][");
    submit(&status,&r);
    assert(r.manual && !r.iie && r.info.count == count && r.resets == 2);
    assert(a2ext_shadow_byte(&monitor.shadow,false,0x300,&byte) && byte == 0xfe);
    submit(&set,&r);
    assert(a2ext_shadow_byte(&monitor.shadow,false,0x300,&byte));
    set.setting = MODEL_IIE;
    submit(&set,&r);
    assert(r.manual && r.iie && !r.known);
    assert(!a2ext_shadow_byte(&monitor.shadow,false,0x300,&byte));
    ++stats.epoch;
    monitor_sync(&monitor,stats);
    banner("APPLE ][");
    submit(&status,&r);
    assert(r.manual && r.iie && r.info.state == LOST);
    set.setting = MODEL_AUTO;
    submit(&set,&r);
    assert(!r.manual && !r.identified);
    banner("APPLE ][");
    submit(&status,&r);
    assert(!r.manual && r.identified && !r.iie);
    stats = (a2ext_capture_stats_t){.epoch=1};
}

static void check(void) {
    reply_t r;
    request_t dump = {.op=DUMP,.count=2,.filter.first=0x300};
    monitor_init(&monitor,stats);
    submit(&dump,&r);
    assert(r.bytes[0] == -1);
    pattern();
    for (unsigned i=0; i<10; ++i) replay();
    assert(monitor.info.count == TRACE_SIZE && monitor.info.head == 2048);
    assert(monitor.ring[monitor.info.head].cycle == 2049);
    submit(&dump,&r);
    assert(r.bytes[0] == 0xc1 && r.bytes[1] == -1);
    dump.aux = true;
    submit(&dump,&r);
    assert(r.bytes[0] == 0xfe && r.resets == 10);
    request_t watch = {.op=WATCH,.filter={READ,0xc700,0xc7ff}};
    submit(&watch,&r);
    assert(r.info.state == ARMED && monitor.info.state == TRIGGERED);
    assert(monitor.info.count == 9 && monitor.ring[8].cycle == 10249);
    replay();
    assert(monitor.info.count == 9 && monitor.ring[8].cycle == 10249);
    block.high[1000] ^= 2;
    replay();
    submit(&dump,&r);
    assert(r.info.state == LOST && !r.info.count && r.bytes[0] == -1);
    assert(r.info.capture.epoch == 2 && r.info.capture.overflows == 1);
    pattern();
    replay();
    assert(monitor.info.state == LOST && !monitor.info.count);
    watch.filter.direction = WRITE;
    submit(&watch,&r);
    assert(monitor.info.count == 8 && monitor.info.state == TRIGGERED);
    put(500,0x200,0,true,true);
    replay();
    submit(&dump,&r);
    assert(r.bytes[0] == -1);
    monitor_init(&monitor,stats);
    banner("APPLE ][");
    pattern();
    submit(&watch,&r);
    dump.aux = false;
    submit(&dump,&r);
    assert(!r.iie && r.bytes[0] == 0xfe);
    puts("debug: paired replay, wrap, read/write triggers, reset, epochs and bank visibility passed");
}

int main(int argc, char **argv) {
    if (argc == 1) { detection(); override_model(); check(); return 0; }
    monitor_init(&monitor,stats);
    if (!strcmp(argv[1],"plus")) banner("APPLE ][");
    if (!strcmp(argv[1],"enhanced")) banner("Apple //e");
    pattern();
    replay();
    if (!strcmp(argv[1],"wrap"))
        for (unsigned i=0; i<9; ++i) replay();
    if (!strcmp(argv[1],"gap")) {
        block.high[0] ^= 1;
        replay();
    }
    echo = !strcmp(argv[1],"enhanced");
    console_t console = {0};
    int ch;
    while ((ch=getchar()) != EOF) {
        console_byte(&console,ch);
        while (console_next(&console,&monitor)) {}
    }
    return 0;
}
