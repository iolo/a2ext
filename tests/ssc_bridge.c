// py65 callbacks use the firmware queues and late-read commit path.
#include "ssc.h"
#include <assert.h>

static ssc_t s;
mailbox_t to_apple, from_apple;

void start(void) {
    static const uint8_t rom[2048];
    ssc_flush();
    ssc_init(&s, rom);
}

int access_reg(int addr, int data, int loopback) {
    ssc_refresh(&s);
    unsigned value = s.replies.word[addr & 15] >> 24;
    ssc_finish(&s, addr, data < 0 ? 0x1005d : 0x5c | (data << 8));
    if (loopback) ssc_echo();
    assert(!s.tx_drops && !s.missed);
    return value;
}

int take(void) {
    uint8_t b;
    return mail_read(&from_apple, &b, 1) ? b : -1;
}

int put(int data) {
    uint8_t b = data;
    return mail_write(&to_apple, &b, 1);
}

unsigned next_baud(void) {
    bool pending;
    return ssc_next_baud(&s, &pending);
}
