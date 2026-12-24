#include "monitor.h"
#include <string.h>

// About two seconds of captured traffic at 1 MHz.
enum { BOOT_BLOCKS = 2048 };

void monitor_init(monitor_t *m, a2ext_capture_stats_t stats) {
    m->info = (trace_info_t){.capture=stats, .filter={BOTH, 0, 0xffff}};
    m->setting = MODEL_AUTO;
    m->identified = false;
    m->boot_blocks = BOOT_BLOCKS;
    memset(m->banner, 0, sizeof m->banner);
    // Preserve IIe switch accesses that may precede the banner.
    a2ext_shadow_init(&m->shadow, true);
    m->shadow.epoch = stats.epoch;
}

void monitor_sync(monitor_t *m, a2ext_capture_stats_t stats) {
    trace_info_t *t = &m->info;
    if (stats.epoch != t->capture.epoch) {
        memset(m->banner, 0, sizeof m->banner);
        t->state = LOST;
        t->count = t->head = 0;
        a2ext_shadow_epoch(&m->shadow, stats.epoch);
    }
    t->capture = stats;
}

// II+ marks the absent MMU switches as known off. Drop old IIe values
// along with the bank assignments, retaining reset counters and epoch.
static void reset_banking(a2ext_shadow_t *shadow, bool iie) {
    shadow->iie = iie;
    atomic_store_explicit(&shadow->flags, A2EXT_TEXT, memory_order_relaxed);
    a2ext_shadow_invalidate(shadow);
}

// Observe raw text writes before banking is known. The A2DVI reference
// checks $0413 and $0415. Require the whole high-bit title at column 15.
// Bound detection to startup so later application text cannot select a model.
static void observe_boot(monitor_t *m, const a2ext_cycle_t *c) {
    enum { TITLE = 0x040f };
    if (c->reset) {
        m->boot_blocks = BOOT_BLOCKS;
        if (m->shadow.reset_held) return;
        memset(m->banner, 0, sizeof m->banner);
        return;
    }
    if (!m->boot_blocks || c->read || c->address < TITLE ||
        c->address >= TITLE + sizeof m->banner) return;
    m->banner[c->address - TITLE] = c->data & 0x80 ? c->data & 0x7f : 0;
    if (!memcmp(m->banner, "Apple ][", 8) || !memcmp(m->banner, "Apple //e", 9)) {
        m->identified = true;
    } else if (!memcmp(m->banner, "APPLE ][", 8)) {
        m->identified = true;
        reset_banking(&m->shadow, false);
        for (unsigned i = 0; i < 8; ++i) {
            a2ext_cycle_t write = {.address=TITLE+i, .data=m->banner[i] | 0x80};
            a2ext_shadow_apply(&m->shadow, &write);
        }
    }
}

// Keep the full address/control decode out of the ordinary read path.
static __attribute__((noinline)) void apply_shadow(monitor_t *m,
                                                   uint32_t low, uint32_t high) {
    a2ext_shadow_t *shadow = &m->shadow;
    a2ext_cycle_t c = a2ext_decode_cycle(low, high);
    if (!m->identified) observe_boot(m, &c);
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
            apply_shadow(m, low, high);
        if (t->state != ROLLING && t->state != ARMED) continue;
        bool match = c.address >= f.first && c.address <= f.last &&
                     (f.direction == BOTH || f.direction == (c.read ? READ : WRITE));
        if (t->state == ROLLING && !match) continue;
        m->ring[t->head] = (entry_t){t->cycles,low,high};
        t->head = (t->head + 1) % TRACE_SIZE;
        if (t->count < TRACE_SIZE) ++t->count;
        if (t->state == ARMED && match && !c.reset) t->state = TRIGGERED;
    }
    if (m->boot_blocks) --m->boot_blocks;
}

void monitor_request(monitor_t *m, const request_t *req, reply_t *reply) {
    trace_info_t *t = &m->info;
    switch (req->op) {
    case SET_MODEL: {
        // Run between capture blocks. Raw trace entries are model-independent.
        bool iie = req->setting != MODEL_IIPLUS;
        if (req->setting == MODEL_AUTO || iie != m->shadow.iie) {
            reset_banking(&m->shadow, iie);
        }
        m->setting = req->setting;
        m->identified = m->setting != MODEL_AUTO;
        m->boot_blocks = m->identified ? 0 : BOOT_BLOCKS;
        memset(m->banner, 0, sizeof m->banner);
        break;
    }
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
    reply->manual = m->setting != MODEL_AUTO;
    reply->identified = m->identified;
    reply->iie = m->shadow.iie;
    reply->resets = m->shadow.resets;
    reply->known = m->shadow.known;
    reply->switches = m->shadow.flags;
}
