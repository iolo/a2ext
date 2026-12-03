# a2ext-mb prototype firmware

This dedicated P3 firmware emulates two 6522 VIAs, two AY-3-8913 sound chips and the upstream SSI-263 speech model. Core 0 sends 44.1 kHz, 16-bit stereo PCM to the HiLetgo PCM5102A over I²S. Core 1 services the Apple II slot. The HiLetgo Arduino Audio Tools page supplies the breakout pinout only. The firmware uses the Pico SDK and the vendored Mockingboard core. [Breakout wiring and power](../../hw/a2ext-mb/README.md)

## Build and flash

Use the repository's Pico SDK 2.2.0 configuration and RP2350B WeAct board definition. With the repository's cached toolchain and an installed picotool CMake package:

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
| $Cn00–$Cn0F | Left VIA and AY |
| $Cn40–$Cn7F | SSI-263 register mirrors, with VIA 1 CA1 handshake |
| $Cn80–$Cn8F | Right VIA and AY |

PIO0 takes the address at each rising PHI0. PIO2 checks the physical slot selects, R/W, reset and PHI0, and consumes a reply carrying the current cycle tag. Each high phase has one opportunity to drive. After sampling the late controls and data, PIO2 releases D0–D7 at the falling edge and reports whether it enabled its outputs. A VIA read clears its flags only after this report. Core 1 ticks both VIAs on every captured host cycle, processes writes in bus order, and drives /IRQ open-drain. Unmapped offsets and other slots receive no reply. A stalled receive FIFO latches a bus fault and releases data and IRQ until restart. A PIO drive report describes the card's output enable. CPU setup and hold margins require a scope measurement.

PIO1 generates the I²S clocks from its fractional divider. One DMA channel feeds 32-bit packed stereo frames from a four-block queue. Each block has 64 frames (1.45 ms). A missing block plays as silence and increments the underrun counter. The audio pins stay disabled until VIN sense has been high for 10 ms, and a falling-edge GPIO interrupt disables the drivers. The pinout reserves KEY, LED, UART and RUN for their carrier functions.

## Checkout

- Run the [AppleSoft listing](checkout.bas) on an Apple II with AppleSoft installed. Enter the slot containing this board. It programs AY channel A first on the left, then on the right, checks the tone-period register through each VIA and silences each channel. Expect roughly 441 Hz and 876 Hz. A failed read prints its observed byte.
- For diagnostics, connect a common ground and 3.3 V UART adapter to IDC1 (carrier TX) and IDC2 (carrier RX), 115200 8N1. Send `?` for the mode, VIN sense, latched bus fault, missed mapped reads, audio underruns and dropped AY/speech events. A healthy run keeps all error counters at zero. If `vin=0`, check the divider and slot supply. The LED stays on in tone mode or after a bus fault.
- To qualify active response, scope PHI0, /IOSEL and D0–D7 against a known read pattern on a fixture first. Run the upstream `mbstress` and `mbexp` programs on the target host with both timers active. Check the returned bytes and IRQ while audio plays. Repeat on each intended host. A good tone alone exercises only the audio path. [Upstream test procedures](https://github.com/shunkita/a2picoMb/blob/7e514040f546f5ec0573e4e7fc8c6800c52609c4/tests/README.md)
- Run `python3 tools/smoke.py --erc` for host stereo synthesis, VIA timing/read-clear tests, instruction-level PIO tests and schematic checks. Physical bus timing, sustained audio, line level and software compatibility are pending. Upstream's known Timer 1 free-run difference of one host cycle is retained.

## Source

The contents of `upstream/` are the emulation and synthesis sources from shunkita/a2picoMb commit `7e514040f546f5ec0573e4e7fc8c6800c52609c4`. The local VIA header splits readout from flag clearing. The audio source omits one unused statistics variable. The original MIT license and source notices are included, including the AYumi and SSI-263 credits. [Upstream revision](https://github.com/shunkita/a2picoMb/tree/7e514040f546f5ec0573e4e7fc8c6800c52609c4) · [License](upstream/LICENSE)
