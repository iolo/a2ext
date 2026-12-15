# a2ext handoff — 2026-12-15

## Where to resume

The user got the P3 demo working on a real Apple IIe and suggested a useful
firmware for **live debugging** with Codex. We discussed a separate
`fw/a2ext-debug` target and a host serial CLI. Neither has been implemented.
Keep the working demo as a baseline. The commit adding this handoff
(parent `f8fa112`) contains the reviewed sources and tests. Check
`git status --short` before resuming. Keep the private `putty.log` untracked.

## Known working hardware and image

- Enhanced Apple IIe, 40-column mode, slot 7. P3 carrier, stock WeAct
  RP2350B, R16/R19 intact. The user confirmed cold start without pressing
  Pico RST, stable slot reads, the expansion probe, the demo banner and
  working terminal communication over IDC UART.
- With power off, remove the card before connecting the module's USB for
  BOOTSEL or USB CDC. Disconnect USB before reinstalling. The stock power
  path lacks verified isolation. Never hot-plug. For installed testing use
  3.3 V TTL UART, 115200 8N1. Adapter RX to IDC pin 1, TX to pin 2, GND to
  16 or 20. Leave adapter power disconnected.
- Use Ctrl+T in PuTTY for diagnostics. The user prefers terminal commands
  over the physical KEY button. Leave the Mockingboard's KEY behavior alone.
- The single Release demo is `build/a2ext-demo.uf2`. Banner contains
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
  The demo runs at an experimental 252 MHz. No oscilloscope validation.

## Reproduce the demo

From the repo root, use a fresh build directory to preserve the current build.
Pico SDK 2.2.0 is now the minimum. The working image used 2.3.1 with TinyUSB.
The cached 2.2.0 checkout lacked TinyUSB. ca65, ld65, ARM GCC/newlib, CMake,
Python 3 and picotool are needed. No active/passive or USB flags remain.

```sh
cmake -S . -B build/resume -DCMAKE_BUILD_TYPE=Release \
  -DPICO_SDK_PATH=/home/iolo/pico-sdk \
  -Dpicotool_DIR=/home/iolo/.local/lib/cmake/picotool
cmake --build build/resume --target a2ext-demo -j4
python3 tools/smoke.py
```

Read `fw/a2ext-demo/README.md` for the full procedure. Check the Monitor
dump first. `C7A0.C7AD` must consistently read
`A9 C7 8D F8 07 2C FF CF AD 00 C8 20 DA FD`. Check Ctrl+T for advancing
cycles, no new misses and no fault. Only then use `C7A0G`, which printed
`4132455854204445` on the real machine. `C700G` starts the terminal.
Apple keyboard ESC exits. Serial ESC and Ctrl+N assert IRQ and NMI.
The last pasted counters repeated the pre-probe snapshot, so there is no
verified post-probe counter delta. Avoid the older stack-loop probe.

## Technical findings

- The old responder sometimes missed consecutive instruction reads. Its
  shared IRQ completion flag also raced. The old probe made only one C8
  read before printing garbage and crashing. The exact hardware cause was
  never isolated. The working probe uses eight independent reads.
- The demo now uses its own `bus.c` and `rom.pio`, separate from the generic
  library responder. Core 1 waits for 32 PHI0 edges with /RES high. PIO0
  samples address early and late. PIO2 checks an 18-bit tag, reset, phase,
  selects and R/W before driving a byte. It reports drive state per cycle.
  A drive report cannot confirm CPU sampling. Core 0 handles USB and UART.
- `$CFFF` or reset clears expansion ownership. Local /IOSEL sets it.
  Other slot pages leave it latched. Expansion reads require /IOSTRB.
  P3 uses GPIO20 /IOSEL, 21 /IOSTRB, 22 PHI0, 24 /RES, 26–33 data.
  The demo executes within Cnxx and reselects before reading shared data.
  Enhanced IIe internal firmware at C850 starts `A5 25 8D FB 05 A4 24 CC`.
- Software checks included `tests/test_rom_pio.py` and local sim65 checks
  of all seven slot pages. Real hardware confirmation is for slot 7 only.

## Proposed next work, pending user direction

1. Keep the working demo unchanged. Start a separate passive debugger using
   `fw/a2ext-lib/capture.c`, `a2ext.pio`, `a2ext.h` and the generated pin map.
   Keep Apple bus pins as inputs. Use the paired PIO/DMA capture path,
   track overflow epochs and invalidate discontinuous traces.
2. Put filtering and a bounded circular buffer on the capture core.
   Freeze on address/read/write triggers, then transfer the trace on
   demand. Continuous full-speed bus output exceeds 115200 baud. Label
   sampled read data as observational. Flag unknown shadow RAM after startup
   or loss. Do not promise single-stepping or breakpoints.
3. Suggested commands include status, pins, trace, watch and dump. Add a
   Python CLI under `tools/` for machine-readable output, timeouts and
   replay tests. Check which serial port is actually accessible to this
   workspace. PuTTY may already own it. Direct Codex serial access has
   not been established. No automatic flashing or host reset was set up.
