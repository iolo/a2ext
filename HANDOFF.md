# a2ext handoff

Current video builds include the slot ROM. Use [VGA ROM](fw/a2ext-vga/rom/README.md)
or [DVI ROM](fw/a2ext-dvi/rom/README.md). The passive video results below
apply to earlier images.

The four default UF2s now share the build root and run at [252 MHz](docs/clock-policy.md).
The [IIe baseline](docs/VERIFICATION.md#clock-qualified-iie-images) uses the
video-overlap VGA and DVI builds and the host-clock Mockingboard build.
All expose CDC1 debug. JP2 selects the payload path only. For video faults
record the [LED and counters](docs/JP2-TESTS.md#bus-startup-checks-without-usb)
before module reset. The 200 MHz trials are retired.

## Super Serial Card

Build the optional [a2ext-ssc](fw/a2ext-ssc/README.md) with a local ROM.
Keep the ROM and containing UF2s out of Git. The bare carrier passed
[ADTPro bootstrap](docs/VERIFICATION.md#ssc-adtpro-compatibility) after
the UART baud update. The earlier build passed disk imaging. Repeat
disk imaging and the 32 KiB UART checkout on the revised build before
expanding [SSC compatibility](PLAN-ssc.md). Close the Python helper and
terminal before starting ADTPro. Keep module USB disconnected in the slot.

## DVI

The user confirmed output with the former passive IIe build. The
[bench retest](docs/VERIFICATION.md#dvi-bench-retest) records the baseline
UF2 hash and the limits of the result. If symptoms recur, compare CDC1
`?` replies before and after the failure.

## VGA on the Apple IIe

[Bench results](docs/VERIFICATION.md#apple-iie-vga-bench-results) cover native
text and graphics, fast page flipping and the [setup ROM](fw/a2ext-vga/rom/README.md)
in slots 1 and 7. Save and reload worked. Power-cycle persistence and the
original configuration disk still need confirmation.

## Unified diagnostics

Build `build/a2ext-diag.uf2` for both host families. Capture starts on
boot. Send `rom on` before slot reads. The [slot 7 UART retest](docs/VERIFICATION.md#slot-7-uart-retest)
confirmed automatic IIe detection, two-way text and concurrent tracing.
The final snapshot showed 110,797,745 ROM reads with zero misses.

With a separately power-qualified USB setup, log `status` from cold start through ROM enable and terminal entry.
Investigate the earlier capture gap and callback drops. Compare `overflows`,
`epoch` and `uart_drops` before and after each step. Keep private logs
untracked. The [cooperative debug bridge](docs/a2ext-diag-plan.md) is a
proposal for a future session.

## Hardware and archived standalone demo

The standalone demo baseline is commit `41d95d3`.

- Enhanced Apple IIe, 40-column mode, slot 7. P3 carrier, stock WeAct
  RP2350B, R16/R19 intact. The user confirmed cold start without pressing
  Pico RST, stable slot reads, the expansion probe, the demo banner and
  working terminal communication over IDC UART.
- With power off, remove the card before connecting the module's USB for
  BOOTSEL or USB CDC. Disconnect USB before reinstalling. The stock power
  path lacks verified isolation. Never hot-plug. For installed SSC data, close JP2 and use
  3.3 V TTL UART, 115200 8N1. Adapter RX to IDC pin 1, TX to pin 2, GND to
  16 or 20. Leave adapter power disconnected.
- Use Ctrl+T in PuTTY for diagnostics. The user prefers terminal commands
  over the physical KEY button. Leave the Mockingboard's KEY behavior alone.
- The archived standalone Release demo banner contains
  `slot ROM v2`. The local image from the successful session was copied to
  `.cache/baselines/2026-12-15-p3-demo-v2/a2ext-demo.uf2`.
  SHA-256 is `5979e195477cf0851bbd6c834c1e4293a524833faaf9acf2949552e02c19ede7`.
  This is a local copy, not a device readback. The ignored baseline folder
  also contains the ELF, ROM, software test log, pre-review diff against `f8fa112`,
  tarball of the four new source files and SHA256SUMS. A clone will not
  contain this folder. Verify locally with
  `(cd .cache/baselines/2026-12-15-p3-demo-v2 && sha256sum -c SHA256SUMS)`.
- Earlier hardware documents contain pre-bring-up NOT_RUN entries. The
  user-reported functional results above do not establish electrical margins,
  long-duration stability, IRQ/NMI behavior or other firmware operation.
  The tested demo ran at [252 MHz](docs/clock-policy.md). No oscilloscope validation.

## Reproduce the diagnostic build

From the repo root, use `build/` for all firmware images. Run model comparisons in temporary directories with `tools/smoke.py --firmware-from build`.
Pico SDK 2.2.0 is now the minimum. The working image used 2.3.1 with TinyUSB.
The cached 2.2.0 checkout lacked TinyUSB. ca65, ld65, ARM GCC/newlib, CMake,
Python 3 and picotool are needed. No active/passive or USB flags remain.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DPICO_SDK_PATH=/home/iolo/pico-sdk \
  -Dpicotool_DIR=/home/iolo/.local/lib/cmake/picotool
cmake --build build --target a2ext-diag -j4
python3 tools/smoke.py --firmware-from build
```

Read `fw/a2ext-diag/README.md` and issue `rom on`. Check the Monitor
dump first. `C7A0.C7AD` must consistently read
`A9 C7 8D F8 07 2C FF CF AD 00 C8 20 DA FD`. Check Ctrl+T for advancing
cycles, no new misses and no fault. Only then use `C7A0G`, which printed
`4132455854204445` on the real machine. `C700G` starts the terminal.
Apple keyboard ESC exits. Use `send TEXT` and `recv` for terminal traffic.
Only issue `rom off` after exiting.
The standalone demo test did not record a post-probe counter delta.
Avoid the older stack-loop probe.

## Technical findings

- The old responder sometimes missed consecutive instruction reads. Its
  shared IRQ completion flag also raced. The old probe made only one C8
  read before printing garbage and crashing. The exact hardware cause was
  never isolated. The working probe uses eight independent reads.
- Diagnostics use their own `bus.c` and `rom.pio`, separate from the generic
  library responder. Core 1 waits for 32 PHI0 edges with /RES high. PIO0
  samples address early and late. PIO2 checks an 18-bit tag, reset, phase,
  selects and R/W before driving a byte. It reports drive state per cycle.
  A drive report cannot confirm CPU sampling. Core 0 handles diagnostic capture and USB.
- `$CFFF` or reset clears expansion ownership. Local /IOSEL sets it.
  Other slot pages leave it latched. Expansion reads require /IOSTRB.
  P3 uses GPIO20 /IOSEL, 21 /IOSTRB, 22 PHI0, 24 /RES, 26–33 data.
  The demo executes within Cnxx and reselects before reading shared data.
  Enhanced IIe internal firmware at C850 starts `A5 25 8D FB 05 A4 24 CC`.
- Software checks included `tests/test_rom_pio.py` and local sim65 checks
  of all seven slot pages. Real hardware confirmation is for slot 7 only.

## Debugger handoff

Use the [dual CDC checklist](docs/JP2-TESTS.md) for current builds.
Open CDC1 with PuTTY closed for [CLI](tools/a2ext_debug.py) access.
The earlier installed UART test used retired firmware. Long-duration
capture throughput remains unverified.
The CLI does not flash or reset the board.
