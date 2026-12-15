#include "monitor.h"

void monitor_init(monitor_t *m, bool iie, a2ext_capture_stats_t stats) {
    m->info = (trace_info_t){.capture=stats, .filter={BOTH, 0, 0xffff}};
    a2ext_shadow_init(&m->shadow, iie);
    m->shadow.epoch = stats.epoch;
}

void monitor_sync(monitor_t *m, a2ext_capture_stats_t stats) {
    trace_info_t *t = &m->info;
    if (stats.epoch != t->capture.epoch) {
        t->state = LOST;
        t->count = t->head = 0;
        a2ext_shadow_epoch(&m->shadow, stats.epoch);
    }
    t->capture = stats;
}

// Keep the full address/control decode out of the ordinary read path.
static __attribute__((noinline)) void apply_shadow(a2ext_shadow_t *shadow,
                                                   uint32_t low, uint32_t high) {
    a2ext_cycle_t c = a2ext_decode_cycle(low, high);
    if (c.reset && !shadow->reset_held && shadow->iie)
        a2ext_shadow_invalidate(shadow);
    a2ext_shadow_apply(shadow, &c);
}

void monitor_block(monitor_t *m, const a2ext_block_t *block) {
    trace_info_t *t = &m->info;
    filter_t f = t->filter;
    for (unsigned i=0; i<A2EXT_CAPTURE_BLOCK_WORDS; ++i) {
        uint32_t low = block->low[i], high = block->high[i];
        a2ext_cycle_t c = a2ext_decode_cycle(low, high);
        ++t->cycles;
        // Skip ordinary reads. Track reset transitions and soft switches
        // even while the history is frozen or excludes these addresses.
        if (!c.read || c.reset || m->shadow.reset_held || (c.address & 0xff00) == 0xc000)
            apply_shadow(&m->shadow, low, high);
        if (t->state != ROLLING && t->state != ARMED) continue;
        bool match = c.address >= f.first && c.address <= f.last &&
                     (f.direction == BOTH || f.direction == (c.read ? READ : WRITE));
        if (t->state == ROLLING && !match) continue;
        m->ring[t->head] = (entry_t){t->cycles,low,high};
        t->head = (t->head + 1) % TRACE_SIZE;
        if (t->count < TRACE_SIZE) ++t->count;
        if (t->state == ARMED && match && !c.reset) t->state = TRIGGERED;
    }
}

void monitor_request(monitor_t *m, const request_t *req, reply_t *reply) {
    trace_info_t *t = &m->info;
    switch (req->op) {
    case ARM:
    case WATCH:
        t->head = t->count = 0;
        t->filter = req->filter;
        t->state = req->op == WATCH ? ARMED : ROLLING;
        break;
    case TRACE:
        if (t->state == ROLLING) t->state = FROZEN;
        break;
    case DUMP:
        for (unsigned i = 0; i < req->count; ++i) {
            uint8_t byte;
            reply->bytes[i] = a2ext_shadow_byte(&m->shadow, req->aux,
                req->filter.first + i, &byte) ? byte : -1;
        }
        break;
    case STATUS:
    case PINS:
        break;
    }
    reply->info = *t;
    reply->iie = m->shadow.iie;
    reply->resets = m->shadow.resets;
    reply->known = m->shadow.known;
    reply->switches = m->shadow.flags;
}
