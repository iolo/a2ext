// Exercise the two independent single-producer queues at capacity and wrap.
#include "../fw/a2ext-diag/replies.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

mailbox_t to_apple, from_apple;

static void test_replies(void) {
    static uint8_t rom[4096];
    static diag_replies_t r;
    const unsigned run = 1u << A2EXT_GPIO_RES_N;
    const unsigned phi = 1u << A2EXT_GPIO_PHI0;
    const unsigned read = 1u << A2EXT_GPIO_RWB;
    for (unsigned i=0; i<4096; ++i) rom[i] = i ^ (i >> 8);
    prepare_rom(&r, rom);
    prepare_mail(&r, false);
    for (unsigned a=0; a<=0xffff; ++a) {
        uint32_t pins = (a << A2EXT_GPIO_ADDR_BASE) | run | phi | read;
        for (unsigned owned=0; owned<=1; ++owned) {
            unsigned type = demo_candidate(pins, owned);
            unsigned byte = type == REG_READ ? (a & 1 ? 0x80 : 0) : rom[a & 4095];
            assert(early_reply(&r,pins,owned) == (type ? type | (byte << 24) : 0));
            assert(!early_reply(&r,pins ^ read,owned));
            assert(!early_reply(&r,pins ^ run,owned));
            assert(!early_reply(&r,pins ^ phi,owned));
        }
    }
    assert(mail_write(&to_apple,(const uint8_t *)"Ab",2));
    prepare_mail(&r,true); // The data read offered an empty register.
    assert(mail_count(&to_apple)==2 && (r.word[1] >> 24)==0xc0);
    prepare_mail(&r,false); // Miss or status poll must not consume data.
    assert((r.word[0] >> 24)=='A');
    prepare_mail(&r,true);
    assert((r.word[0] >> 24)=='b');
    prepare_mail(&r,true);
    assert(!mail_count(&to_apple) && (r.word[1] >> 24)==0x80);
    assert(mail_write(&from_apple,rom,MAIL_SIZE));
    prepare_mail(&r,false);
    assert((r.word[1] >> 24)==0);
    uint8_t ch;
    assert(mail_read(&from_apple,&ch,1)==1);
    assert(mail_write(&to_apple,(const uint8_t *)"x",1));
    refresh_mail(&r);
    assert((r.word[1] >> 24)==0xc0 && (r.word[0] >> 24)=='x');
}

int main(void) {
    test_replies();
    mailbox_t q = {0};
    uint8_t data[MAIL_SIZE], out[MAIL_SIZE];
    for (unsigned i=0; i<MAIL_SIZE; ++i) data[i] = i;
    atomic_store(&q.head, UINT_MAX-50);
    atomic_store(&q.tail, UINT_MAX-50);
    assert(!mail_read(&q,out,1));
    assert(mail_write(&q,data,MAIL_SIZE-1));
    assert(!mail_write(&q,data,2));
    assert(mail_count(&q) == MAIL_SIZE-1);
    assert(mail_write(&q,data+MAIL_SIZE-1,1));
    assert(!mail_write(&q,data,1));
    assert(mail_read(&q,out,64) == 64);
    assert(mail_write(&q,data,64));
    assert(mail_read(&q,out+64,MAIL_SIZE-64) == MAIL_SIZE-64);
    assert(!memcmp(out,data,MAIL_SIZE));
    assert(mail_read(&q,out,MAIL_SIZE) == 64 && !memcmp(out,data,64));
    assert(!mail_count(&q));
    puts("diagnostics: mailbox capacity, atomic rejection, FIFO order and wrap passed");
}
