# a2ext-mb prototype firmware

Send `?` on [CDC1](../../docs/JP2-TESTS.md) with either JP2 setting.
Expect `serial=cdc1`. Both data paths stay idle. Test USB off-host.
Installed debug queries require a separately power-qualified setup.

This dedicated P3 firmware emulates two 6522 VIAs, two AY-3-8913 sound chips and the upstream SSI-263 speech model. Core 0 sends 44.1 kHz, 16-bit stereo PCM to the HiLetgo PCM5102A over I²S. Core 1 services the Apple II slot. The HiLetgo Arduino Audio Tools page supplies the breakout pinout only. The firmware uses the Pico SDK and the vendored Mockingboard core. [Breakout wiring and power](../../hw/a2ext-mb/README.md)

## Firmware

The `a2ext-mb` image runs at 252 MHz and retains the elevated
slot-core priority used for the 252 MHz v18 audit. The system clock
exceeds the RP2350's rated 150 MHz. The [200 MHz trial](../../docs/VERIFICATION.md#200-mhz-regression-testing)
showed intermittent instability. The [IIe retest](../../docs/VERIFICATION.md#clock-qualified-iie-images)
passed the register probe and mb-audit. A full soak remains open. [Previous diagnostic builds](DIAGNOSTICS.md)

Slot mode starts with digital silence until the host requests audio.
AY music remains stereo. SSI-263 speech goes
to the left channel only, as in v26. Timed phonemes fade out while
waiting for the next command. Untimed mode 0 remains continuous.
Holding KEY at startup selects standalone sine tones. In slot mode,
tap KEY to [compare audio sources](#audio-comparison) without restarting.

Before power-up, [verify the four rear jumpers](../../hw/a2ext-mb/README.md#rear-jumper-settings)
and the separate SCK ground connection. The tested board uses 1=L,
2=L, 3=H and 4=L.

## Build and flash

Use Pico SDK 2.2.0 or newer and the repository's RP2350B WeAct board definition. With the repository's cached toolchain and an installed picotool CMake package:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DPICO_SDK_PATH="$PWD/.cache/pico-sdk-2.2.0" \
  -DPICO_TOOLCHAIN_PATH="$PWD/.cache/arm-toolchain/usr" \
  -Dpicotool_DIR=/path/to/picotool
cmake --build build --target a2ext-mb -j4
```

Copy `build/a2ext-mb.uf2` to the BOOTSEL drive while the carrier is outside the host. Use the P3 stock primary-flash-only module. Hold KEY at startup for the standalone stereo test. Release KEY before startup for slot mode. Both modes require the VIN sense divider for external I²S output. [Carrier flashing procedure](../../hw/a2ext-carrier/README.md)

## Slot behavior

| Address, where n is the physical slot | Function |
|---|---|
| $Cn00–$Cn0F, mirrored at $Cn10–$Cn1F | Left VIA and AY |
| $Cn40–$Cn7F, writes also at $CnC0–$CnFF | SSI-263 register mirrors, with VIA 1 CA1 handshake |
| $Cn80–$Cn8F, mirrored at $Cn90–$Cn9F | Right VIA and AY |

PIO0 takes the address at each rising PHI0. PIO2 checks the physical slot selects, R/W, reset and PHI0, and consumes a reply carrying the current cycle tag. Each high phase has one opportunity to drive. After sampling the late controls and data, PIO2 releases D0–D7 at the falling edge and reports whether it enabled its outputs. A VIA read clears its flags only after this report. Core 1 ticks both VIAs on every captured host cycle, processes writes in bus order, and drives /IRQ open-drain. Unmapped offsets and other slots receive no reply. Startup waits for a stable PHI0 clock with /RES high. A stalled receive FIFO releases data and IRQ. After physical reset and clock qualification, both state machines restart together with empty FIFOs. A PIO drive report describes the card's output enable. CPU setup and hold margins require a scope measurement.

PIO1 generates the I²S clocks from its fractional divider. DIN changes halfway through BCK low, about 177 ns before the sampling edge. One DMA channel feeds 32-bit packed stereo frames from a four-block queue. Each block has 64 frames (1.45 ms). A missing block plays as silence and increments the underrun counter. The audio pins stay disabled until VIN sense has been high for 10 ms, and a falling-edge GPIO interrupt disables the drivers. The pinout reserves KEY, LED, UART and RUN for their carrier functions.

## Checkout

### Audio comparison

Connect a powered speaker or amplifier line input with power off. Keep
the cable in place throughout the test. Use a headphone amplifier for
passive headphones. Start at low volume with KEY released. Run mb-audit D
as soon as the menu appears. There is no warm-up interval. Tap and release the WeAct
KEY button to advance one row at a time.

| Step | LED | Output |
|---|---|---|
| Power on | Off | Live audio, silent while idle |
| First tap | Slow blink | Digital silence |
| Second tap | Fast blink | Sine waves at 440 Hz left and 880 Hz right |
| Third tap | Off | Live audio resumes at the current position |

A steady LED in slot mode indicates a bus fault. In live mode, short
[LED pulse groups](../../docs/JP2-TESTS.md#bus-startup-checks-without-usb)
indicate waiting (1), missed reads (2) or recovery (3). The button switches
sources after synthesis with a 5.8 ms fade. The Apple II, synth, DMA
and I²S clocks keep running. The DAC may auto-mute during digital
silence, so also check the sine waves. Repeat with speech (C) and
note which channels have noise. If the sine waves also sound noisy,
the live synth samples alone cannot explain it.

The CDC1 `?` report shows `output=live`, `mute` or `sine`. Compare
`underruns` (no block ready) and `tx_stalls` (DMA intervals with
a PIO transmit stall) before and after playback.

### Mockingboard compatibility with mb-audit

Check v18 passed Quick Audit and Full Soak with mb-audit v1.60 on a
65C02 host in slot 4, including the prompted reset. Speech was intermittently noisy
during those earlier tests. See the [hardware results](../../docs/VERIFICATION.md)
and [diagnostic history](DIAGNOSTICS.md).

Use [Tom Charlesworth’s mb-audit](https://github.com/tomcw/mb-audit) as
the primary hardware compatibility test. The menu keys below refer to the
[v1.61 disk](https://github.com/tomcw/mb-audit/releases/tag/v1.61).
Boot with KEY released. Record the Apple II model, CPU, slot, firmware
image and audit version. Repeat after a warm restart.

If the audit reports “No Mockingboard detected”, record the LED and
CDC1 status if available before pressing Apple II Ctrl+Reset. Rerun Quick Audit.
A software restart alone cannot clear a stalled slot responder.

1. Run **A** (quick audit) first. Record card identification, both VIA
   results and the first failing test ID with expected and actual bytes.
2. Run **D** (music) and check playback on both physical channels.
3. Run **B** (audit soak) to look for intermittent failures. Record
   elapsed time and any errors. **E** targets the Timer 2 high byte only.
4. Use **C** for a separate speech playback check. To isolate noise,
   also run **D** immediately after a cold boot, before any speech
   or audit, then compare **D** after **C**. Check each channel.

A question mark in the initial slot scan means a VIA was detected.
Follow the reset and manual tone prompts if reached. The audit typically
stops at the first failure. In CC:TT:nn, record the component, test and
subtest along with both byte values. See the [upstream guide](https://github.com/tomcw/mb-audit#operation).

Repeat the failing test after a fix, then rerun the quick audit. Confirm
compatibility on the current image before marking it verified.

### Supplemental checks

- Run the [AppleSoft listing](checkout.bas) on an Apple II with AppleSoft installed. Enter the slot containing this board. It programs AY channel A first on the left, then on the right, checks the tone-period register through each VIA and silences each channel. Expect roughly 441 Hz and 876 Hz. A failed read prints its observed byte.
- For diagnostics on CDC1, use a power-qualified setup. Send `?` for the mode, VIN sense, slot state, missed mapped reads, audio underruns and dropped AY/speech events. A healthy run keeps all error counters at zero. If `vin=0`, check the divider and slot supply. The LED stays on in tone mode or while a bus fault is active. In slot mode, expect `running=1 bus_fault=0 recovered=0`. With no fault, `running=0` means the slot responder has not started yet. `recovered=1` records a restart after a stall since power-up. Missed reads accumulate across restarts.
- To qualify active response, scope PHI0, /IOSEL and D0–D7 against a known read pattern on a fixture first. Run the upstream `mbstress` and `mbexp` programs on the target host with both timers active. Check the returned bytes and IRQ while audio plays. Repeat on each intended host. A good tone alone exercises only the audio path. [Upstream test procedures](https://github.com/shunkita/a2picoMb/blob/7e514040f546f5ec0573e4e7fc8c6800c52609c4/tests/README.md)
- Run `python3 tools/smoke.py --erc` for host stereo synthesis, VIA timing/read-clear tests, instruction-level PIO tests and schematic checks. Scope timing, sustained audio, line level and standard firmware compatibility remain open.

## Source

The firmware compiles a modified copy of shunkita/a2picoMb under
[`upstream/`](upstream/). See [upstream changes](UPSTREAM.md) for the
pinned sources, rationale, regression tests and update procedure.
The original [MIT license](upstream/LICENSE) and source notices are preserved.
