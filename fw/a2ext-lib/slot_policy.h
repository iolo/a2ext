#pragma once
#include "a2ext.h"
#include "a2ext_pins.h"

#include <stdatomic.h>

// The bus core owns selection. The LED core only needs a snapshot of this bit.
typedef struct { atomic_bool c800_owned; } a2ext_slot_policy_t;

static inline bool a2ext_slot_owned(const a2ext_slot_policy_t *state) {
    return atomic_load_explicit(&state->c800_owned, memory_order_relaxed);
}

static inline void a2ext_slot_set_owned(a2ext_slot_policy_t *state, bool owned) {
    atomic_store_explicit(&state->c800_owned, owned, memory_order_relaxed);
}

static inline bool a2ext_slot_selected(a2ext_slot_policy_t *state, const a2ext_cycle_t *c) {
    if (c->reset || c->address == 0xcfff) {
        a2ext_slot_set_owned(state, false);
        return false;
    }
    // A different slot's select does not reset this card's hardware latch.
    if (c->iosel && c->address >= 0xc100 && c->address < 0xc800) {
        a2ext_slot_set_owned(state, true);
        return true;
    }
    if (c->devsel && c->address >= 0xc090 && c->address <= 0xc0ff) return true;
    return c->iostrb && a2ext_slot_owned(state) && c->address >= 0xc800 && c->address < 0xcfff;
}
