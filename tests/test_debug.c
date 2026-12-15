// Native replay of the same paired blocks, trigger engine and console as the UF2.
#include "monitor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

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
    r->running = true;
    r->pins = block.low[8] | ((uint64_t)block.high[8] << 16);
    monitor_request(&monitor,q,r);
    if (q->op == ARM || q->op == WATCH) replay();
}

static void check(void) {
    reply_t r;
    request_t dump = {.op=DUMP,.count=2,.filter.first=0x300};
    monitor_init(&monitor,true,stats);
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
    monitor_init(&monitor,false,stats);
    pattern();
    submit(&watch,&r);
    dump.aux = false;
    submit(&dump,&r);
    assert(!r.iie && r.bytes[0] == 0xfe);
    puts("debug: paired replay, wrap, read/write triggers, reset, epochs and bank visibility passed");
}

int main(int argc, char **argv) {
    if (argc == 1) { check(); return 0; }
    monitor_init(&monitor,true,stats);
    pattern();
    replay();
    if (!strcmp(argv[1],"wrap"))
        for (unsigned i=0; i<9; ++i) replay();
    if (!strcmp(argv[1],"gap")) {
        block.high[0] ^= 1;
        replay();
    }
    int ch;
    while ((ch=getchar()) != EOF) console_byte(&monitor,ch);
    return 0;
}
