#include "a2ext.h"
#include "a2ext_pins.h"
#include "a2ext_clock.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "capture_queue.h"
#include "capture_block.h"
#include <string.h>
#include "a2ext_internal.h"
#include "a2ext.pio.h"

// Diagnostics reserve SM0 on PIO0/PIO2 for the independent ROM responder.
#ifdef A2EXT_DIAG_CAPTURE
#include "capture_late.pio.h"
#define CAPTURE_SM 1u
#define CAPTURE_HIGH pio1
#define CAPTURE_PROGRAM a2ext_capture_late_program
#define CAPTURE_CONFIG a2ext_capture_late_program_get_default_config
#else
#define CAPTURE_SM 0u
#define CAPTURE_HIGH pio2
#define CAPTURE_PROGRAM a2ext_capture_program
#define CAPTURE_CONFIG a2ext_capture_program_get_default_config
#endif
#define BLOCK_WORDS A2EXT_CAPTURE_BLOCK_WORDS

#define RXSTALL (1u << (PIO_FDEBUG_RXSTALL_LSB + CAPTURE_SM))

static PIO const capture_pio[2] = {pio0, CAPTURE_HIGH};
static uint32_t blocks[2][2][BLOCK_WORDS];
static int channels[2][2] = {{-1, -1}, {-1, -1}};
static uint32_t channel_mask;
static unsigned program_offset[2];
static volatile bool fault;
static volatile a2ext_capture_queue_t queue;
static volatile a2ext_capture_stats_t stats;
static bool running;
static uint32_t mismatches;

uint32_t a2ext_block_mismatches(void) { return mismatches; }

static bool capture_stalled(void) {
    return ((pio0->fdebug | CAPTURE_HIGH->fdebug) & RXSTALL) != 0;
}

static void capture_halt(void) {
    for (unsigned lane = 0; lane < 2; ++lane)
        pio_sm_set_enabled(capture_pio[lane], CAPTURE_SM, false);
}

/* A DMA block becomes readable only after BOTH synchronized lanes finish. */
static void __not_in_flash_func(capture_irq)(void) {
    uint32_t pending = dma_hw->ints1 & channel_mask;
    dma_hw->ints1 = pending;
    if (!pending) return;
    if (capture_stalled()) fault = true;
    for (unsigned lane = 0; lane < 2 && !fault; ++lane) {
        uint32_t bits = pending & ((1u << channels[lane][0]) | (1u << channels[lane][1]));
        if (!bits) continue;
        unsigned done = (bits & (1u << channels[lane][0])) ? 0 : 1;
        if (bits != (1u << channels[lane][done]) ||
            !a2ext_capture_lane_complete(&queue, lane, done)) {
            fault = true;
            break;
        }
        __dmb();
        if (queue.ready[done]) ++stats.blocks;
        dma_channel_set_write_addr(channels[lane][done], blocks[lane][done], false);
        dma_channel_set_trans_count(channels[lane][done], BLOCK_WORDS, false);
    }
    if (fault) capture_halt();
}

static void capture_reset_stream(void) {
    capture_halt();
    uint32_t start_mask = 0;
    for (unsigned lane = 0; lane < 2; ++lane) {
        PIO pio = capture_pio[lane];
        for (unsigned i = 0; i < 2; ++i) {
            dma_channel_set_irq1_enabled(channels[lane][i], false);
            dma_channel_abort(channels[lane][i]);
        }
        pio_sm_clear_fifos(pio, CAPTURE_SM);
        pio_sm_restart(pio, CAPTURE_SM);
        pio_sm_exec(pio, CAPTURE_SM, pio_encode_jmp(program_offset[lane]));
        pio->fdebug = RXSTALL;
        for (unsigned i = 0; i < 2; ++i) {
            dma_channel_set_write_addr(channels[lane][i], blocks[lane][i], false);
            dma_channel_set_trans_count(channels[lane][i], BLOCK_WORDS, false);
            dma_channel_set_irq1_enabled(channels[lane][i], true);
        }
        start_mask |= 1u << channels[lane][0];
    }
    dma_hw->ints1 = channel_mask;
    queue = (a2ext_capture_queue_t){0};
    fault = false;
    dma_start_channel_mask(start_mask);
    // PIO0 is the previous neighbor of PIO1 and next neighbor of PIO2.
    const uint32_t mask = 1u << CAPTURE_SM;
    pio_enable_sm_multi_mask_in_sync(CAPTURE_HIGH, CAPTURE_HIGH == pio1 ? mask : 0,
                                      mask, CAPTURE_HIGH == pio2 ? mask : 0);
}

bool a2ext_capture_start(void) {
    if (running) return true;
    if (clock_get_hz(clk_sys) < A2EXT_BUS_HZ) return false;
    for (unsigned lane = 0; lane < 2; ++lane) {
        PIO pio = capture_pio[lane];
        if (pio_sm_is_claimed(pio, CAPTURE_SM)) return false;
        if (pio_set_gpio_base(pio, lane * 16) != PICO_OK ||
            !pio_can_add_program(pio, &CAPTURE_PROGRAM)) return false;
    }
    for (unsigned lane = 0; lane < 2; ++lane)
        for (unsigned i = 0; i < 2; ++i)
            channels[lane][i] = dma_claim_unused_channel(false);
    for (unsigned lane = 0; lane < 2; ++lane) {
        for (unsigned i = 0; i < 2; ++i) {
            if (channels[lane][i] < 0) {
                for (unsigned l = 0; l < 2; ++l)
                    for (unsigned n = 0; n < 2; ++n)
                        if (channels[l][n] >= 0) dma_channel_unclaim(channels[l][n]);
                return false;
            }
        }
    }
    channel_mask = 0;
    for (unsigned lane = 0; lane < 2; ++lane) {
        PIO pio = capture_pio[lane];
        pio_sm_claim(pio, CAPTURE_SM);
        program_offset[lane] = pio_add_program(pio, &CAPTURE_PROGRAM);
        pio_sm_config cfg = CAPTURE_CONFIG(program_offset[lane]);
        sm_config_set_in_pins(&cfg, lane * 16);
        sm_config_set_in_shift(&cfg, false, true, 32);
        sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
        sm_config_set_clkdiv(&cfg, a2ext_pio_divider(A2EXT_BUS_HZ));
        pio_sm_init(pio, CAPTURE_SM, program_offset[lane], &cfg);
        for (unsigned i = 0; i < 2; ++i) {
            int channel = channels[lane][i];
            channel_mask |= 1u << channel;
            dma_channel_config dc = dma_channel_get_default_config(channel);
            channel_config_set_transfer_data_size(&dc, DMA_SIZE_32);
            channel_config_set_read_increment(&dc, false);
            channel_config_set_write_increment(&dc, true);
            channel_config_set_dreq(&dc, pio_get_dreq(pio, CAPTURE_SM, false));
            channel_config_set_chain_to(&dc, channels[lane][i ^ 1u]);
            channel_config_set_high_priority(&dc, true);
            dma_channel_configure(channel, &dc, blocks[lane][i], &pio->rxf[CAPTURE_SM], BLOCK_WORDS, false);
        }
    }
    irq_set_exclusive_handler(DMA_IRQ_1, capture_irq);
    irq_set_priority(DMA_IRQ_1, PICO_HIGHEST_IRQ_PRIORITY);
    irq_set_enabled(DMA_IRQ_1, true);
    ++stats.epoch;
    running = true;
    capture_reset_stream();
    return true;
}

void a2ext_capture_stop(void) {
    if (!running) return;
    irq_set_enabled(DMA_IRQ_1, false);
    capture_halt();
    for (unsigned lane = 0; lane < 2; ++lane) {
        for (unsigned i = 0; i < 2; ++i) {
            dma_channel_set_irq1_enabled(channels[lane][i], false);
            dma_channel_abort(channels[lane][i]);
            dma_channel_unclaim(channels[lane][i]);
        }
        pio_remove_program(capture_pio[lane], &CAPTURE_PROGRAM, program_offset[lane]);
        pio_sm_unclaim(capture_pio[lane], CAPTURE_SM);
    }
    dma_hw->ints1 = channel_mask;
    irq_remove_handler(DMA_IRQ_1, capture_irq);
    running = false;
    ++stats.epoch;
}

bool __not_in_flash_func(a2ext_next_cycle)(a2ext_cycle_t *cycle) {
    if (!running || !cycle) return false;
    uint32_t saved = save_and_disable_interrupts();
    if (fault || capture_stalled()) goto recover;
    if (!queue.ready[queue.read_block]) {
        restore_interrupts(saved);
        return false;
    }
    __dmb();
    uint32_t low = blocks[0][queue.read_block][queue.read_position];
    uint32_t high = blocks[1][queue.read_block][queue.read_position];
    if (!a2ext_samples_match(low, high)) goto recover;
    a2ext_capture_advance(&queue);
    restore_interrupts(saved);
    *cycle = a2ext_decode_cycle(low, high);
    a2ext_latch_cycle(cycle);
    return true;
recover:
    ++stats.overflows;
    ++stats.epoch;
    capture_reset_stream();
    restore_interrupts(saved);
    return false;
}

a2ext_capture_stats_t __not_in_flash_func(a2ext_capture_stats)(void) {
    uint32_t saved = save_and_disable_interrupts();
    a2ext_capture_stats_t snapshot = stats;
    restore_interrupts(saved);
    return snapshot;
}

// Amortize interrupt masking over a whole block. Leave the DMA IRQ enabled
// during the copy so either lane wrapping onto this block latches a fault.
bool __not_in_flash_func(a2ext_next_block)(a2ext_block_t *block) {
    if (!running || !block) return false;
    unsigned index = queue.read_block;
    if (!fault && !capture_stalled()) {
        if (!queue.ready[index] || queue.read_position) return false;
        __dmb();
        memcpy(block->low, blocks[0][index], sizeof block->low);
        memcpy(block->high, blocks[1][index], sizeof block->high);
        __dmb();
        uint32_t saved = save_and_disable_interrupts();
        // A completion still awaiting IRQ service also makes the copy suspect.
        bool valid = !fault && !capture_stalled() && !(dma_hw->ints1 & channel_mask);
        if (valid) {
            queue.ready[index] = false;
            queue.read_block ^= 1u;
        }
        restore_interrupts(saved);
        if (valid) {
            if (a2ext_block_valid(block)) return true;
            ++mismatches;
        }
    }
    uint32_t saved = save_and_disable_interrupts();
    ++stats.overflows;
    ++stats.epoch;
    capture_reset_stream();
    restore_interrupts(saved);
    return false;
}
