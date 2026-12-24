# a2ext stock-module implementation plan

Target: **PCB-P3-STOCK**, hobby project, no backward compatibility. The current
PRD is authoritative. Replace the earlier prepared-module implementation;
record completed work and evidence in PROGRESS.md. Keep reference sources
unchanged. Physical bring-up is a follow-up on assembled hardware, not a claim
made by automated checks or a requirement for product certification.

## 1. Shared contract and assembly

Adopt the P3 pin map in `hw/pinout.json`: A0-A15 on GPIO2-17, controls on
18-22/24, D0-D7 on 26-33, IRQ/NMI/SYNC on 34-36, UART0 on 0/1, video/general
on 37-47, KEY/LED on 23/25. Expose eleven video/general signals and dedicated
KEY/LED on IDC20. Generate the header, validate uniqueness and pad constraints,
and remove obsolete pin assumptions throughout hardware, firmware and docs.

Support the stock primary-flash-only WeAct V1.0 module (U7 absent); keep all
factory components including R16/R19/R14/U2. Make the purchasing and assembly
instructions explicit. Do not preserve an old firmware or PCB compatibility mode.

## 2. Schematics, simple power and physical boards

Keep direct parallel bus connections and F1/D1 slot power to H1.2. Keep U2
intact, H1.1 NC on the carrier, and +5V_DB on the F1/F2 slot branch. USB powers
BOOTSEL flashing outside the host; use USB disconnected while installed.
No extra power-isolation system is required. Keep ordinary no-hot-plug and
socket/diode orientation instructions. Retain through-hole assembly and the
mechanical mounting/connector geometry.

Regenerate all schematic sources/PDFs/BOMs and connectivity contracts. Reroute
the carrier for the new pin map, update daughterboard labels and revision,
and regenerate Gerber/drill packages, checksums and previews. Preserve the DVI
output-pair geometry where still applicable. Validate ERC, DRC, schematic/PCB
parity, all pad endpoints, through-hole construction and mating alignment.

## 3. Paired capture and active response

Use PIO0/base0 and PIO2/base16 for simultaneous 32-bit snapshots; PHI0 at GPIO22
is visible to both. Restart both state machines and dividers together. Use two
ping-pong DMA channels per lane, publish only complete paired blocks, check
shared GPIO16-31, and stop/discard/restart both streams on loss. Preserve epochs,
shadow invalidation, and nonblocking consumers. Keep 126 MHz sampling timing.

For the generic library responder, run the tag/early-snapshot program on both blocks. The lower
block observes only (OUT count zero, no TX requests); the upper block drives
GPIO26-33 together. Match early tags/snapshots and delayed snapshots before
callbacks. Fail on either FIFO error, sample mismatch or cycle mismatch; release
data before stopping. Preserve C800 policy, late-reply rejection and explicit
experimental opt-in. Fit response (27 words) plus delayed capture (3 words)
in each block's 32-word program memory. Passive and active bus engines are
mutually exclusive; PIO1 remains available for video in either case.

Add KEY input and LED output helpers. Do not initialize KEY/LED as bus pins.
Test data crossing GPIO31/32, address/control extraction, paired-lane completion
in both orders, stalls/loss handling, KEY/LED independence, tag matching and
output release. Retain shadow/load and renderer regressions.

The diagnostics and both video ROMs instead use the shared tagged responder in
`fw/a2ext-diag/rom.pio`. Diagnostics capture concurrently on PIO0/PIO1 SM1.
Mockingboard has a separate VIA responder.

## 4. Video and builds

Map VGA RGB to GPIO37-45 and sync to 46/47. Map DVI data pairs to 38-43 and
clock to 44/45. Keep the shared renderer/shadow behavior, PIO1 base16 and 64-bit
GPIO access. Budget four capture DMA channels for the debugger and six for DVI.
Build all four targets for IIe and II/II+ using the recorded Pico SDK/toolchain.
Check ELF/UF2/maps and SRAM. No legacy pin configuration is retained.

## 5. Verify and deliver

Run `python3 tools/smoke.py --erc --firmware-from build`,
`/usr/bin/python3 tools/check_pcbs.py --export`, and the fabrication preview
renderer. Inspect all schematic pages and PCB previews. Resolve actual
connectivity/routing/test failures; do not add unrelated certification work.
Update READMEs, assembly/flashing instructions, resources, verification records,
TODO and progress to describe only the current implementation. Preserve dated
history as history, not as current instructions.

Record basic hobby bring-up checks separately: continuity, slot/USB-off-host
power, KEY/LED behavior, passive bus capture, UART, video and optional active
responses. Keep unperformed measurements marked NOT_RUN. There is no assembled
hardware in the workspace; do not invent physical results or block delivery of
the reviewed implementation on a product-grade qualification program.

## 6. Mockingboard prototype and daughterboard

Use the P3 IDC20 header and a HiLetgo PCM5102A breakout for stereo line
output. Support the wired prototype and the 45 x 45 mm daughterboard with
47 µF and 100 nF across the DAC supply. Use the breakout's labelled terminals and adapt the
a2picoMb emulation core to a Pico SDK I²S output at 44.1 kHz. Supply the
wiring sheet, a standalone left/right tone mode and an AppleSoft slot checkout.
Verify the netlist, PIO framing, register behavior and firmware builds in
software. Measure bus timing and listen to both channels on assembled hardware.

## References

- `ref/WeActStudio.RP2350BCoreBoard/HDK/` for module schematic and mechanics.
- [PIO SDK](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html)
  for GPIOBASE and synchronized multi-block state-machine startup.
- `docs/resources.md` for the implemented PIO/DMA/clock/memory allocation.
- `hw/PCB-FABRICATION.md` for reproducible board generation and assembly.
