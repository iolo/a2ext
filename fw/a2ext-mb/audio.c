#include "prototype.h"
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
static int channel;
volatile uint32_t mb_audio_underruns;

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
    sm_config_set_clkdiv(&cfg, (float)clock_get_hz(clk_sys) / (64u * SAMPLE_RATE));
    pio_sm_init(pio1, AUDIO_SM, offset, &cfg);
    for (unsigned pin = MB_BCK; pin <= MB_DIN; ++pin) {
        pio_gpio_init(pio1, pin);
        gpio_disable_pulls(pin);
    }
    // gpio_set_function in pio_gpio_init resets pad overrides.
    enable_drivers(false);
    pio_sm_set_consecutive_pindirs(pio1, AUDIO_SM, MB_BCK, 3, true);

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

void mb_audio_poll(bool tones) {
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
    uint32_t *output = blocks[produced % BLOCKS];
    int16_t samples[MB_AUDIO_FRAMES * 2];
    if (!tones) mb_core_produce_pcm(samples, MB_AUDIO_FRAMES);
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
        } else {
            left = samples[2*i];
            right = samples[2*i+1];
        }
        output[i] = ((uint32_t)(uint16_t)left << 16) | (uint16_t)right;
    }
    irq_state = save_and_disable_interrupts();
    __dmb();
    ++produced;
    restore_interrupts(irq_state);
}
