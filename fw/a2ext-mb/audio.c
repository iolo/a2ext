#include "prototype.h"
#include "audio_check.h"
#include "pico/time.h"
#include "mb_core.h"
#include "audio.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"

enum { AUDIO_SM = 0, BLOCKS = 4, SAMPLE_RATE = 44100 };
static uint32_t blocks[BLOCKS][MB_AUDIO_FRAMES];
static const uint32_t silence[MB_AUDIO_FRAMES];
static volatile uint32_t produced, consumed;
static bool playing_block;
static volatile bool streaming;
static volatile bool qualifying_power;
#ifdef MB_CHECK
#include "speech_check.h"
mb_speech_check_t mb_speech_check;
static volatile uint32_t vin_falls;
#endif
static int channel;
volatile uint32_t mb_audio_underruns;

#ifdef MB_PAD_TEST
#include "clip.h"
#include "pad_check.h"
_Static_assert(sizeof clip / sizeof *clip == MB_CLIP_FRAMES, "unexpected reference length");
static uint32_t received[MB_RX_WORDS], prior_falls, prior_underruns;
static unsigned clip_pos = MB_CLIP_FRAMES;
static int rx_channel;
static bool capturing;

void mb_pad_start(void) {
    prior_falls = vin_falls;
    prior_underruns = mb_audio_underruns;
    capturing = true;
    clip_pos = 0;
    dma_channel_config dc = dma_channel_get_default_config(rx_channel);
    channel_config_set_read_increment(&dc, false);
    channel_config_set_write_increment(&dc, true);
    channel_config_set_dreq(&dc, pio_get_dreq(pio1, 1, false));
    dma_channel_configure(rx_channel, &dc, received, &pio1->rxf[1], MB_RX_WORDS, true);
}

unsigned mb_pad_result(void) {
    capturing = false;
    if (dma_channel_is_busy(rx_channel)) {
        dma_channel_abort(rx_channel);
        return 3;
    }
    __dmb();
    if (prior_falls != vin_falls || prior_underruns != mb_audio_underruns) return 4;
    return mb_pad_match(clip, received) ? 1 : 2;
}
#endif

static void dma_next(void) {
    playing_block = consumed != produced;
    const uint32_t *source = playing_block ? blocks[consumed % BLOCKS] : silence;
    if (!playing_block) ++mb_audio_underruns;
    dma_channel_set_read_addr(channel, source, false);
    dma_channel_set_trans_count(channel, MB_AUDIO_FRAMES, true);
}

static void audio_irq(void) {
    dma_channel_acknowledge_irq0(channel);
    if (playing_block) ++consumed;
    dma_next();
}

static void enable_drivers(bool enable) {
    for (unsigned pin = MB_BCK; pin <= MB_DIN; ++pin)
        gpio_set_oeover(pin, enable ? GPIO_OVERRIDE_NORMAL : GPIO_OVERRIDE_LOW);
}

// Out-of-host USB flashing can power the RP2350 while breakout VIN is off.
// Catch a dip even if VIN has recovered before the next foreground poll.
static void power_irq(void) {
    if (gpio_get_irq_event_mask(MB_VIN_SENSE) & GPIO_IRQ_EDGE_FALL) {
        enable_drivers(false);
#ifdef MB_CHECK
        ++vin_falls;
#endif
        streaming = false;
        qualifying_power = false;
        gpio_acknowledge_irq(MB_VIN_SENSE, GPIO_IRQ_EDGE_FALL);
    }
}

void mb_audio_init(void) {
    gpio_init(MB_VIN_SENSE);
    gpio_pull_down(MB_VIN_SENSE); // default off even with the harness removed
    enable_drivers(false);
    gpio_add_raw_irq_handler(MB_VIN_SENSE, power_irq);
    gpio_set_irq_enabled(MB_VIN_SENSE, GPIO_IRQ_EDGE_FALL, true);

    if (pio_set_gpio_base(pio1, 16) != PICO_OK) panic("PIO1 GPIO base");
    pio_sm_claim(pio1, AUDIO_SM);
    uint offset = pio_add_program(pio1, &mb_i2s_program);
    pio_sm_config cfg = mb_i2s_program_get_default_config(offset);
    sm_config_set_sideset_pins(&cfg, MB_BCK);
    sm_config_set_out_pins(&cfg, MB_DIN, 1);
    sm_config_set_out_shift(&cfg, false, true, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&cfg, (float)clock_get_hz(clk_sys) / (32u * mb_i2s_ticks_per_bit * SAMPLE_RATE));
    pio_sm_init(pio1, AUDIO_SM, offset, &cfg);
    for (unsigned pin = MB_BCK; pin <= MB_DIN; ++pin) {
        pio_gpio_init(pio1, pin);
        gpio_disable_pulls(pin);
#ifdef MB_CHECK
        gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_2MA);
#endif
    }
    // gpio_set_function in pio_gpio_init resets pad overrides.
    enable_drivers(false);
    pio_sm_set_consecutive_pindirs(pio1, AUDIO_SM, MB_BCK, 3, true);

#ifdef MB_CHECK
    // Inputs stay enabled by pio_gpio_init. SM1 only samples the pads.
    _Static_assert(MB_BCK == 37 && MB_LCK == 38, "update mb_listen WAIT pins");
    pio_sm_claim(pio1, 1);
    uint rx_offset = pio_add_program(pio1, &mb_listen_program);
    pio_sm_config rx = mb_listen_program_get_default_config(rx_offset);
    sm_config_set_in_pins(&rx, MB_DIN);
    sm_config_set_in_shift(&rx, false, false, 32);
    sm_config_set_fifo_join(&rx, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio1, 1, rx_offset, &rx);
    pio_sm_set_enabled(pio1, 1, true);
#endif

#ifdef MB_PAD_TEST
    rx_channel = dma_claim_unused_channel(true);
#endif
    channel = dma_claim_unused_channel(true);
    dma_channel_config dc = dma_channel_get_default_config(channel);
    channel_config_set_transfer_data_size(&dc, DMA_SIZE_32);
    channel_config_set_read_increment(&dc, true);
    channel_config_set_write_increment(&dc, false);
    channel_config_set_dreq(&dc, pio_get_dreq(pio1, AUDIO_SM, true));
    dma_channel_configure(channel, &dc, &pio1->txf[AUDIO_SM], silence, 0, false);
    dma_channel_set_irq0_enabled(channel, true);
    irq_set_exclusive_handler(DMA_IRQ_0, audio_irq);
    // Prime with silence, including time for the synth to fill its first block.
    produced = BLOCKS;
    dma_next();
    irq_set_enabled(DMA_IRQ_0, true);
    pio_sm_set_enabled(pio1, AUDIO_SM, true);
}

#ifdef MB_CHECK
#ifdef MB_CLOCK_TEST
void mb_audio_pause_clock(bool pause) {
    // Freeze TX during silence. DMA waits on DREQ, preserving FIFO contents
    // and bit position. VIN edge protection remains active throughout.
    pio_sm_set_enabled(pio1, AUDIO_SM, !pause);
}
#endif
bool mb_audio_enabled(void) { return streaming; }
uint32_t mb_audio_blocks(void) { return consumed; }

// Require repeated examples of each polarity on each channel. The receiver
// skips frames while resynchronizing, so do not compare absolute sample times.
unsigned mb_audio_check(bool continuous) {
    static unsigned frames, hits[4];
    while (!pio_sm_is_rx_fifo_empty(pio1, 1)) {
        uint32_t word = pio_sm_get(pio1, 1);
        if (!streaming) continue;
        if (frames < 256) ++frames;
        uint16_t left = word >> 16, right = word;
        if (!continuous && left && right) continue;
        if (continuous && (!left || !right)) continue;
        if (left == 0x0400 && hits[0] < 64) ++hits[0];
        if (left == 0xfc00 && hits[1] < 64) ++hits[1];
        if (right == 0x0400 && hits[2] < 64) ++hits[2];
        if (right == 0xfc00 && hits[3] < 64) ++hits[3];
    }
    if (frames < 256) return 6;
    for (unsigned i = 0; i < 4; ++i)
        if (hits[i] < 64) return 7;
    return 0;
}
#endif

#ifdef MB_CHECK
// Update once per 64 DMA blocks (~93 ms). Measure the source before
// swapping and the physical pins afterwards. Neither read blocks audio.
static uint8_t pcm_peak[2], pin_peak[2];
static unsigned frame_count;
static void monitor_output(bool swap) {
    static unsigned ticks;
    while (!pio_sm_is_rx_fifo_empty(pio1, 1)) {
        uint32_t word = pio_sm_get(pio1, 1);
        pin_peak[0] = mb_peak(pin_peak[0], (int16_t)(word >> 16));
        pin_peak[1] = mb_peak(pin_peak[1], (int16_t)word);
        ++frame_count;
    }
    if (++ticks < 64) return;
    ticks = 0;
    for (unsigned chip = 0; chip < 2; ++chip) {
        unsigned i = 8 * chip;
        mb_levels[i] = mb_core_get_ay_reg(chip, 0);
        mb_levels[i+1] = mb_core_get_ay_reg(chip, 1);
        mb_levels[i+2] = mb_core_get_ay_reg(chip, 7);
        mb_levels[i+3] = mb_core_get_ay_reg(chip, 8);
        mb_levels[i+4] = pcm_peak[chip];
        mb_levels[i+5] = pin_peak[chip];
        pcm_peak[chip] = pin_peak[chip] = 0;
    }
    mb_levels[6] = swap;
    mb_levels[7] = 0xa6;
    mb_levels[14] = frame_count > 255 ? 255 : frame_count;
    // Bit 7 flags VIN falls in this window.
    static uint32_t last_falls;
    uint32_t falls = vin_falls, underruns = mb_audio_underruns;
    mb_levels[15] = (falls != last_falls ? 128u : 0u) | (underruns > 127 ? 127 : underruns);
    last_falls = falls;
    frame_count = 0;
}
#endif

void mb_audio_poll(unsigned tones) {
    static uint32_t phase_left, phase_right;
    static absolute_time_t power_good_since;
    if (!streaming && gpio_get(MB_VIN_SENSE)) {
        uint32_t irq_state = save_and_disable_interrupts();
        if (!gpio_get(MB_VIN_SENSE) ||
            (gpio_get_irq_event_mask(MB_VIN_SENSE) & GPIO_IRQ_EDGE_FALL)) {
            qualifying_power = false;
        } else if (!qualifying_power) {
            power_good_since = get_absolute_time();
            qualifying_power = true;
        } else if (absolute_time_diff_us(power_good_since, get_absolute_time()) >= 10000) {
            enable_drivers(true);
            streaming = true;
            qualifying_power = false;
        }
        restore_interrupts(irq_state);
    }
    // Only core 0 produces; its DMA IRQ releases a slot after its last read.
    // The producer owns the unqueued slot until it publishes the whole block.
    uint32_t irq_state = save_and_disable_interrupts();
    bool full = produced - consumed == BLOCKS;
    restore_interrupts(irq_state);
    if (full) return;
    bool swap = false;
#ifdef MB_CHECK
    if (!tones) {
        swap = atomic_load_explicit(&mb_swap, memory_order_relaxed);
#ifdef MB_PAD_TEST
        if (!capturing)
#endif
            monitor_output(swap);
    }
#endif
    uint32_t *output = blocks[produced % BLOCKS];
    int16_t samples[MB_AUDIO_FRAMES * 2];
    if (!tones) {
#ifdef MB_CHECK
#ifdef MB_PAD_TEST
        if (clip_pos < MB_CLIP_FRAMES) {
            swap = false;
            for (unsigned i = 0; i < MB_AUDIO_FRAMES; ++i) {
                samples[2*i] = clip_pos < MB_CLIP_FRAMES ? clip[clip_pos++] : 0;
                samples[2*i+1] = 0;
            }
        } else
#else
        if (!mb_replay_block(&mb_speech_check, samples, MB_AUDIO_FRAMES))
#endif
#endif
        {
            mb_core_produce_pcm(samples, MB_AUDIO_FRAMES);
#ifdef MB_COMPARE_PCM
            mb_record_block(&mb_speech_check, samples, MB_AUDIO_FRAMES);
#endif
        }
    }
    for (unsigned i = 0; i < MB_AUDIO_FRAMES; ++i) {
        int16_t left, right;
        if (tones) {
            // Small square waves for identifying the jack's stereo channels.
            phase_left += 440;
            phase_right += 880;
            if (phase_left >= SAMPLE_RATE) phase_left -= SAMPLE_RATE;
            if (phase_right >= SAMPLE_RATE) phase_right -= SAMPLE_RATE;
            left = phase_left < SAMPLE_RATE / 2 ? 1024 : -1024;
            right = phase_right < SAMPLE_RATE / 2 ? 1024 : -1024;
#ifdef MB_CHECK
            if (!(tones & 1)) left = 0;
            if (!(tones & 2)) right = 0;
#endif
        } else {
            left = samples[2*i];
            right = samples[2*i+1];
#ifdef MB_CHECK
            pcm_peak[0] = mb_peak(pcm_peak[0], left);
            pcm_peak[1] = mb_peak(pcm_peak[1], right);
#endif
        }
        output[i] = mb_pack(left, right, swap);
    }
    irq_state = save_and_disable_interrupts();
    __dmb();
    ++produced;
    restore_interrupts(irq_state);
}
