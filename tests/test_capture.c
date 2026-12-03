#include <assert.h>
#include <stdio.h>
#include "a2ext.h"
#include "capture_queue.h"

static a2ext_cycle_t decode(unsigned address, unsigned data, unsigned controls, unsigned key_led) {
    uint64_t pins = ((uint64_t)address << 2) | ((uint64_t)data << 26) |
        ((uint64_t)(controls & 31) << 18) | ((uint64_t)(controls >> 5) << 24) |
        ((uint64_t)(key_led & 1) << 23) | ((uint64_t)(key_led >> 1) << 25);
    uint32_t low = (uint32_t)pins, high = (uint32_t)(pins >> 16);
    assert(a2ext_samples_match(low, high));
    for (unsigned bit = 0; bit < 16; ++bit)
        assert(!a2ext_samples_match(low, high ^ (1u << bit)));
    return a2ext_decode_cycle(low, high);
}

int main(void) {
    for (unsigned address = 0; address < 65536; ++address) {
        a2ext_cycle_t c = decode(address, 0x5a, 0x3e, address & 3);
        assert(c.address == address && c.data == 0x5a && !c.read && !c.reset);
        assert(!c.devsel && !c.iosel && !c.iostrb);
    }
    /* Every data value crosses the GPIO31/32 boundary; KEY/LED never affect it. */
    for (unsigned data = 0; data < 256; ++data)
        for (unsigned controls = 0; controls < 64; ++controls)
            for (unsigned key_led = 0; key_led < 4; ++key_led) {
                a2ext_cycle_t c = decode(0xa55a, data, controls, key_led);
                assert(c.address == 0xa55a && c.data == data);
                assert(c.read == !!(controls & 1));
                assert(c.devsel == !(controls & 2));
                assert(c.iosel == !(controls & 4));
                assert(c.iostrb == !(controls & 8));
                assert(c.reset == !(controls & 32));
            }

    a2ext_capture_queue_t q = {0};
    assert(!a2ext_capture_lane_complete(&q, 0, 1));
    for (unsigned block = 0; block < 8; ++block) {
        unsigned done = block & 1, first = (block >> 1) & 1;
        assert(a2ext_capture_lane_complete(&q, first, done));
        assert(!q.ready[done]); /* Half a sample block is never published. */
        assert(!a2ext_capture_lane_complete(&q, first, done));
        assert(!a2ext_capture_lane_complete(&q, first, done ^ 1));
        assert(a2ext_capture_lane_complete(&q, first ^ 1, done));
        for (unsigned word = 0; word < A2EXT_CAPTURE_BLOCK_WORDS; ++word) {
            assert(q.ready[q.read_block]);
            assert(q.read_position == word && q.read_block == done);
            a2ext_capture_advance(&q);
        }
        assert(!q.ready[done]);
    }
    q = (a2ext_capture_queue_t){0};
    assert(a2ext_capture_lane_complete(&q, 0, 0));
    assert(a2ext_capture_lane_complete(&q, 1, 0));
    a2ext_capture_advance(&q);
    assert(!a2ext_capture_lane_complete(&q, 0, 1));
    assert(!a2ext_capture_lane_complete(&q, 1, 1));
    puts("capture: paired GPIO windows, every address/data/control bit, KEY/LED independence, lane ordering and overwrite detection passed");
}
