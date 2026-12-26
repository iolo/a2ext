#include "ssc.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

static ssc_t s;
mailbox_t to_apple, from_apple;
static uint8_t rom[2048];

static unsigned candidate(unsigned addr) {
    unsigned pins = (addr << A2EXT_GPIO_ADDR_BASE) | (1u << A2EXT_GPIO_RWB) |
                    (1u << A2EXT_GPIO_RES_N) | (1u << A2EXT_GPIO_PHI0);
    return early_reply(&s.replies, pins, s.owned);
}

static void write_reg(unsigned reg, uint8_t byte) {
    ssc_finish(&s, 0xc0a0 + reg, 0x5c | (byte << 8));
}

static uint8_t read_reg(unsigned reg) {
    unsigned word = candidate(0xc0a0 + reg);
    assert((word & 63) == REG_READ);
    ssc_finish(&s, 0xc0a0 + reg, 0x1005d);
    return word >> 24;
}

static void test_map(void) {
    for (unsigned i = 0; i < sizeof rom; ++i) rom[i] = i ^ (i >> 8);
    ssc_init(&s, rom);
    for (unsigned slot = 1; slot <= 7; ++slot) {
        unsigned page = 0xc000 + 256 * slot;
        assert(!candidate(0xc800));
        ssc_finish(&s, page, 0x5f); // another slot
        assert(!s.owned);
        ssc_finish(&s, page, 0x1005b);
        assert(s.owned);
        for (unsigned i = 0; i < 256; ++i)
            assert(candidate(page+i) == ((unsigned)rom[0x700+i] << 24 | SLOT_READ));
        for (unsigned i = 0; i < 2047; ++i)
            assert(candidate(0xc800+i) == ((unsigned)rom[i] << 24 | EXP_READ));
        assert(!candidate(0xcfff));
        ssc_finish(&s, 0xcfff, 0x56 | (slot & 1));
        assert(!s.owned);
        for (unsigned i = 0; i < 16; ++i) {
            bool mapped = i == 1 || i == 2 || (i >= 8 && i <= 11);
            assert(!!candidate(0xc080 + slot*16 + i) == mapped);
            if (!mapped || i < 8) write_reg(i, 255);
        }
    }
    assert(!candidate(0xc088) && !candidate(0xd008));
    assert(read_reg(1) == 0xee && read_reg(2) == 0x70);
    assert(read_reg(8) == 0 && read_reg(9) == 16);
    ssc_finish(&s, 0xc0aa, 0xff5e);
    assert(!read_reg(10));
}

static void test_baud(void) {
    bool pending;
    uint8_t byte;
    assert(ssc_next_baud(&s, &pending) == 115200 && !pending);
    // Slot ROM initialization and 14B select 9600 without sending data.
    write_reg(11, 0x1e);
    assert(ssc_next_baud(&s, &pending) == 9600 && !pending);
    write_reg(9, 0);
    assert(ssc_next_baud(&s, &pending) == 9600 && !pending);
    write_reg(8, 0x55);
    write_reg(11, 0x10); // Speediboot switches to the fast client
    write_reg(8, 0xaa);
    assert(ssc_next_baud(&s, &pending) == 9600 && pending);
    assert(mail_read(&from_apple, &byte, 1) && byte == 0x55);
    assert(ssc_next_baud(&s, &pending) == 115200 && pending);
    assert(mail_read(&from_apple, &byte, 1) && byte == 0xaa);
    write_reg(11, 0x1f);
    assert(ssc_next_baud(&s, &pending) == 19200 && !pending);
    write_reg(11, 0x3a);
    assert(ssc_next_baud(&s, &pending) == 2400 && !pending);
    write_reg(11, 0);
    assert(ssc_next_baud(&s, &pending) == 115200 && !pending);
    write_reg(11, 0x1e);
    ssc_reset(&s);
    assert(ssc_next_baud(&s, &pending) == 115200 && !pending);
}

int main(void) {
    test_map();
    test_baud();
    atomic_store(&to_apple.head, UINT_MAX - 2);
    atomic_store(&to_apple.tail, UINT_MAX - 2);
    for (unsigned i = 0; i < 4; ++i) {
        write_reg(11, 0x9f | (i << 5));
        write_reg(10, 0xbd);
        write_reg(8, 255);
        write_reg(9, 0);
        assert(read_reg(10) == 0xa0 && read_reg(11) == (0x9f | (i << 5)));
        uint8_t b;
        assert(mail_read(&from_apple, &b, 1) && b == (255 >> i));
        assert(mail_write(&to_apple, (uint8_t[]){255}, 1));
        assert(read_reg(8) == 0); // queued after empty snapshot
        assert(read_reg(9) == 24);
        ssc_finish(&s, 0xc0a8, 0x5d); // missed
        ssc_finish(&s, 0xc0a8, 0x5f); // other slot
        assert(s.missed == i+1 && read_reg(8) == (255 >> i));
    }
    write_reg(11, 0);
    for (unsigned i = 0; i < MAIL_SIZE; ++i) write_reg(8, i);
    assert(read_reg(9) == 0);
    write_reg(8, 42);
    assert(s.tx_drops == 1);
    for (unsigned i = 0; i < MAIL_SIZE; ++i) ssc_echo();
    write_reg(8, 42);
    ssc_echo();
    assert(mail_count(&from_apple) == 1 && read_reg(9) == 24);
    for (unsigned i = 0; i < MAIL_SIZE; ++i) assert(read_reg(8) == i);
    ssc_echo();
    write_reg(8, 2);
    write_reg(11, 0xff);
    ssc_finish(&s, 0xc700, 0x5a);
    assert(s.owned && mail_count(&to_apple) && mail_count(&from_apple));
    ssc_reset(&s);
    ssc_flush();
    assert(!s.owned && !read_reg(10) && !read_reg(11) && s.mask == 255);
    assert(!mail_count(&to_apple) && !mail_count(&from_apple));
    assert(read_reg(9) == 16);
    puts("SSC: slot windows, baud transitions, switches, masking, queue wrap, overrun, reset and read commit passed");
}
