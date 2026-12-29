#include "host_clock.h"
#include <assert.h>

// Repeated samples of the same level must not count as transitions.
static void stable(host_clock_t *g, uint32_t us, bool ready) {
    for (unsigned i = 0; i <= 128; ++i) {
        bool phi = !g->phi;
        assert(host_clock_ready(g, false, phi, us + i/2) == (ready && i == 128));
        assert(!host_clock_ready(g, false, phi, us + i/2));
    }
}

int main(void) {
    host_clock_t g = {.armed = true};
    stable(&g, UINT32_MAX - 32, true); // boot after reset and timer wrap
    g = (host_clock_t){0};
    stable(&g, 0, false); // recovery requires a real reset
    for (unsigned i = 0; i < 256; ++i)
        assert(!host_clock_ready(&g, true, !g.phi, 100 + i/2));
    for (unsigned i = 0; i < 256; ++i)
        assert(!host_clock_ready(&g, false, !g.phi, 300 + i*100));
    for (unsigned i = 0; i < 256; ++i)
        assert(!host_clock_ready(&g, false, !g.phi, 30000 + i/4));
    for (unsigned i = 0; i < 120; ++i)
        assert(!host_clock_ready(&g, false, !g.phi, 31000 + i/2));
    assert(!host_clock_ready(&g, false, g.phi, 32000)); // stopped clock
    for (unsigned i = 0; i < 120; ++i)
        assert(!host_clock_ready(&g, false, !g.phi, 32001 + i/2));
    assert(!host_clock_ready(&g, true, g.phi, 32062));
    stable(&g, 32063, true);
}
