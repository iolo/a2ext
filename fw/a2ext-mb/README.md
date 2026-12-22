# a2ext-mb prototype firmware

This dedicated P3 firmware emulates two 6522 VIAs, two AY-3-8913 sound chips and the upstream SSI-263 speech model. Core 0 sends 44.1 kHz, 16-bit stereo PCM to the HiLetgo PCM5102A over I²S. Core 1 services the Apple II slot. The HiLetgo Arduino Audio Tools page supplies the breakout pinout only. The firmware uses the Pico SDK and the vendored Mockingboard core. [Breakout wiring and power](../../hw/a2ext-mb/README.md)

## Choosing an image

| Feature | Standard | Diagnostic v26 |
|---|---|---|
| CMake target | `a2ext-mb` (default) | `a2ext-mb-check-recover` (optional) |
| System clock | 150 MHz | 252 MHz, overclocked |
| Slot core bus priority | Default | Elevated |
| AY music | Stereo | Stereo |
| SSI-263 speech | Both channels | Left only |
| I²S output drive | SDK default | 2 mA |
| KEY tap during slot operation | No action | Reference playback and digital readback |
| Extra registers at $CnA0–$CnAF | None | Audio levels and channel swap |
| Receive FIFO stall | Releases bus until firmware restart | Waits for host reset and attempts recovery |

Both share the VIA, AY and speech emulation fixes. Both start quietly
in slot mode and support standalone tones with KEY held at power-up.
The hardware audit passes were on **check v18 at 252 MHz**. The
150 MHz standard build and v26 still need their own full hardware runs.
See [diagnostic history](DIAGNOSTICS.md) for earlier targets.

## Build and flash

Use Pico SDK 2.2.0 or newer and the repository's RP2350B WeAct board definition. With the repository's cached toolchain and an installed picotool CMake package:

```sh
cmake -S . -B build/mb-prototype -DCMAKE_BUILD_TYPE=Release \
  -DPICO_SDK_PATH="$PWD/.cache/pico-sdk-2.2.0" \
  -DPICO_TOOLCHAIN_PATH="$PWD/.cache/arm-toolchain/usr" \
  -Dpicotool_DIR=/path/to/picotool
cmake --build build/mb-prototype --target a2ext-mb -j4
```

Copy `build/mb-prototype/fw/a2ext-mb/a2ext-mb.uf2` to the BOOTSEL drive while the carrier is outside the host. Use the P3 stock primary-flash-only module. Hold KEY at startup for the standalone stereo test. Release KEY before startup for slot mode. Both modes use a 150 MHz system clock and require the VIN sense divider for external I²S output. [Carrier flashing procedure](../../hw/a2ext-carrier/README.md)

## Slot behavior

| Address, where n is the physical slot | Function |
|---|---|
| $Cn00–$Cn0F, mirrored at $Cn10–$Cn1F | Left VIA and AY |
| $Cn40–$Cn7F, writes also at $CnC0–$CnFF | SSI-263 register mirrors, with VIA 1 CA1 handshake |
| $Cn80–$Cn8F, mirrored at $Cn90–$Cn9F | Right VIA and AY |

PIO0 takes the address at each rising PHI0. PIO2 checks the physical slot selects, R/W, reset and PHI0, and consumes a reply carrying the current cycle tag. Each high phase has one opportunity to drive. After sampling the late controls and data, PIO2 releases D0–D7 at the falling edge and reports whether it enabled its outputs. A VIA read clears its flags only after this report. Core 1 ticks both VIAs on every captured host cycle, processes writes in bus order, and drives /IRQ open-drain. Unmapped offsets and other slots receive no reply. In the standard image, a stalled receive FIFO latches a bus fault and releases data and IRQ until restart. A PIO drive report describes the card's output enable. CPU setup and hold margins require a scope measurement.

PIO1 generates the I²S clocks from its fractional divider. One DMA channel feeds 32-bit packed stereo frames from a four-block queue. Each block has 64 frames (1.45 ms). A missing block plays as silence and increments the underrun counter. The audio pins stay disabled until VIN sense has been high for 10 ms, and a falling-edge GPIO interrupt disables the drivers. The pinout reserves KEY, LED, UART and RUN for their carrier functions.

## Checkout

### Mockingboard compatibility with mb-audit

Check v18 passed Quick Audit and Full Soak with mb-audit v1.60 on a
65C02 host in slot 4, including the prompted reset. Speech intermittently
sounds like noise on this setup. See the [hardware results](../../docs/VERIFICATION.md)
and [diagnostic history](DIAGNOSTICS.md).

Use [Tom Charlesworth’s mb-audit](https://github.com/tomcw/mb-audit) as
the primary hardware compatibility test. The menu keys below refer to the
[v1.61 disk](https://github.com/tomcw/mb-audit/releases/tag/v1.61).
Boot with KEY released. Record the Apple II model, CPU, slot, firmware
image and audit version. Keep results for the experimental check image
separate from the standard firmware.

1. Run **A** (quick audit) first. Record card identification, both VIA
   results and the first failing test ID with expected and actual bytes.
2. Run **D** (music) and check playback on both physical channels.
3. Run **B** (audit soak) to look for intermittent failures. Record
   elapsed time and any errors. **E** targets the Timer 2 high byte only.
4. Use **C** for a separate speech playback check.

A question mark in the initial slot scan means a VIA was detected.
Follow the reset and manual tone prompts if reached. The audit typically
stops at the first failure. In CC:TT:nn, record the component, test and
subtest along with both byte values. See the [upstream guide](https://github.com/tomcw/mb-audit#operation).

Repeat the failing test after a fix, then rerun the quick audit. Confirm
compatibility on the standard image before marking it verified.

### Supplemental checks

- Run the [AppleSoft listing](checkout.bas) on an Apple II with AppleSoft installed. Enter the slot containing this board. It programs AY channel A first on the left, then on the right, checks the tone-period register through each VIA and silences each channel. Expect roughly 441 Hz and 876 Hz. A failed read prints its observed byte.
- For diagnostics, connect a common ground and 3.3 V UART adapter to IDC1 (carrier TX) and IDC2 (carrier RX), 115200 8N1. Send `?` for the mode, VIN sense, latched bus fault, missed mapped reads, audio underruns and dropped AY/speech events. A healthy run keeps all error counters at zero. If `vin=0`, check the divider and slot supply. The LED stays on in tone mode or after a bus fault.
- To qualify active response, scope PHI0, /IOSEL and D0–D7 against a known read pattern on a fixture first. Run the upstream `mbstress` and `mbexp` programs on the target host with both timers active. Check the returned bytes and IRQ while audio plays. Repeat on each intended host. A good tone alone exercises only the audio path. [Upstream test procedures](https://github.com/shunkita/a2picoMb/blob/7e514040f546f5ec0573e4e7fc8c6800c52609c4/tests/README.md)
- Run `python3 tools/smoke.py --erc` for host stereo synthesis, VIA timing/read-clear tests, instruction-level PIO tests and schematic checks. Scope timing, sustained audio, line level and standard firmware compatibility remain open.

## Source

The contents of `upstream/` are the emulation and synthesis sources from shunkita/a2picoMb commit `7e514040f546f5ec0573e4e7fc8c6800c52609c4`. The local VIA code splits readout from flag clearing and models Timer 1 underflow and reload on separate cycles. Local changes also cover AY register selection after reset, SSI-263 request acknowledgement and optional speech diagnostics. The original MIT license and source notices are included, including the AYumi and SSI-263 credits. [Upstream revision](https://github.com/shunkita/a2picoMb/tree/7e514040f546f5ec0573e4e7fc8c6800c52609c4) · [License](upstream/LICENSE)

## Current diagnostic image

Use v26 for troubleshooting. It runs at an experimental 252 MHz with
the bus PIO at 126 MHz. Keep the standard 150 MHz image for normal use.
From the repository root, using the build directory configured above, run

```sh
cmake --build build/mb-prototype --target a2ext-mb-check-recover -j4
```

Flash `build/mb-prototype/fw/a2ext-mb/a2ext-mb-check-recover.uf2`
using the same out-of-host procedure. Keep USB disconnected in the slot.
Start with KEY released for quiet slot operation. Holding KEY at power-up
selects continuous test tones and disables the slot responder.

After the first four seconds, observe one two-second LED group outside
the KEY playback window. Speech uses the left channel only.

| LED | Status |
| --- | --- |
| One second on, one off | Mapped write seen or standalone tones active |
| One short | Waiting for a mapped write |
| Two short | VIN sense has not qualified audio |
| Three short | Waiting for host clocks or slot responder stopped |
| Four short, last stretched for IFR | Missed a mapped read |
| Two half-second pulses | Slot recovery attempted since power-up |
| Five short | No audio block consumed for over 50 ms |
| Six or seven short | Standalone tone check lacks frames or expected samples |

### KEY playback and pin check

This target uses the host C compiler (`cc`) to render the v23 fixed
phrase at build time. At Quick Audit’s reset prompt tap KEY once.
One left-only recording plays. Two seconds after the tap the blue LED
shows three groups of short flashes, then resumes normal status.
Wait eight seconds between taps.

* 1 means all 26,490 sampled stereo frames matched the reference.
* 2 means the capture completed but did not match.
* 3 means the capture did not complete in time.
* 4 means VIN fell or the playback DMA ran out of queued audio.

The existing receiver resynchronizes on alternate frames. A separate
DMA channel collects 30,000 words, including queued audio before the
clip. The comparison allows either parity and a variable start offset.
A match does not verify the intervening frames, clock timing, signal
quality at the DAC, or analog output. A mismatch may also reflect a
receiver or alignment issue. Compare results on noisy and clear runs.

### Slot recovery

If Quick Audit reports
"No Mockingboard detected!", note the LED before touching KEY, then
press Apple II Ctrl+Reset and rerun Quick Audit.

In this target only, a receive FIFO stall releases the bus and IRQ and
waits for physical /RES assertion and 32 PHI0 transitions with /RES
released. Both slot state machines then clear their FIFOs, reload their
starting state and resume together. A software reboot alone cannot
trigger this recovery. Two half-second pulses per two seconds indicate
a restart after a stall since power-up. This replaces the ordinary
running status until power-off or another stall. It confirms a restart
attempt, not successful detection. KEY results take priority for eight
seconds. Healthy resets retain the usual VIA reset behavior.
