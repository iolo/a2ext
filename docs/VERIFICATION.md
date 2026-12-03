# P3 stock-module verification

Revision **PCB-P3-STOCK**, 2026-10-19. No physical card was flashed or tested.
This record distinguishes implementation checks from hobby bench observations;
there is no product-certification claim.

## Reproduce

```sh
python3 tools/smoke.py --erc --firmware-from build/stock
/usr/bin/python3 tools/check_pcbs.py --export
python3 tools/render_pcbs.py --gerbv /path/to/gerbv
```

The build matrix reads dependency paths from `build/stock`, creates fresh
build folders and builds demo/VGA/DVI/Mockingboard in default IIe, II/II+ active-demo and
video-test-pattern configurations. `build/last-verification.json` identifies
the latest matrix and its saved configure/build logs. All twelve ELF/UF2/map
sets and SRAM budgets are checked. Host tests use undefined-behavior/bounds
sanitizers. References are not modified and tests do not flash hardware.

The wired Mockingboard prototype was added on 2026-12-03. Its six schematic nets,
PIO stereo framing, slot selection, timer IRQ and VIA read side effects have
software checks. The physical checkout covers VIN, both analog channels and
Apple II bus timing. [Mockingboard checkout](../fw/a2ext-mb/README.md)

## Original P3 results (2026-10-19)

| Check | Result | Evidence and scope |
|---|---|---|
| GPIO/IDC contract | PASS | 48 unique assignments; KEY23/LED25 excluded from host bus/video; data26-33 and video37-47 |
| Schematic ERC/netlists | PASS | Zero findings; carrier/VGA/DVI 58/17/18 named nets and all slot/module/IDC endpoints |
| Firmware matrix | PASS | Three variants times three targets, warnings treated as errors, ELF/UF2/maps and SRAM |
| Paired capture decoding | PASS | All 65,536 addresses, every byte/control combination, GPIO31/32 crossing and KEY/LED independence |
| Paired queue handling | PASS | Both lane completion orders, partial-block withholding, duplicate/skipped completion and unread-block overwrite |
| PIO response logic | PASS | Actual 27-instruction program interpreted; stale/zero tags, enqueue phases, release, wrap; 1024 paired cycles with asymmetric replies |
| PIO resource use | PASS | Two blocks each fit response27 plus delayed capture3; PIO1 remains for video |
| Slot/shadow/load | PASS | C800 ownership/CFFF release, banking/reset/epochs, 1,572,864 decoded writes concurrent with frame copies |
| Renderer replay | PASS | Real VGA and DVI renderers for IIe and II/II+; text geometry, extended modes, output bounds and TMDS decode |
| PCB DRC/parity | PASS | All severities, zero violations/unconnected/parity findings on all three boards |
| Fabrication contract | PASS | Through-hole pads, 93 net endpoint sets, mating pin/hole alignment, slot-contact wiping-area keepouts, DVI output-pair constraints |
| Physical power/capture/active/video | NOT RUN | No assembled module/carrier/host/monitor in this session |

Paired capture correctness depends on synchronous hardware startup, equal SM
clocks and loss detection on both lanes. The 16 shared input bits check sample
consistency but cannot uniquely identify repeated cycles by themselves. The
software tests do not emulate the analog input synchronizers or DMA arbitration.
Active callbacks retain the documented falling-edge/reset race and lack of
6502 acknowledgement. Those limitations need bench observation if active mode
is used; the firmware remains explicitly experimental.

Renderer replay compiles the production renderer files with small host SDK and
output-sink substitutes. Undefined-behavior/bounds sanitizers are enabled; a
violation fails the run. Images are written to `build/replay/{IIE,IIPLUS}/`
as PPM files. Palette/artifact-color differences inherited from the two upstream
projects are allowed; text geometry and page-selection checks are exact.
There is no emulation of PIO synchronization, DMA arbitration or analog video.

Replay exposed and fixed unsigned-shift requirements in DVI double-hires and
II/II+ character-ROM flash semantics. Manual review added IIe IOUDIS gating for
AN3/DHIRES (Apple IIe Technical Reference Manual, table 2-10, p.29). Reset remains
conservative: RAM is retained and switches are reacquired from observed accesses.
A host redraw alone is insufficient if bank switches are still unknown; see the
explicit initialization sequence in the hardware validation guide.

## Tools and artifacts

Pico SDK 2.2.0 is checked out at the recorded commit in
`.cache/pico-sdk-2.2.0`; the independently updated `/home/iolo/pico-sdk` is not
used by the current verification build. ARM GCC 14.2.1/newlib and ca65/ld65
build the firmware; installed picotool 2.3.1 generates UF2 files (binary hash
recorded in `fw/dependencies.json`). TinyUSB is unnecessary with runtime USB stdio disabled;
BOOTSEL USB support is in ROM. Dependency revisions remain in
`fw/dependencies.json`.

KiCad 10.0.7 checks schematic/PCB agreement and exports fabrication files.
Freerouting 2.5.0 rerouted the P3 carrier; the daughterboard signal order and
reviewed DVI output geometry are retained. `validation/summary.json`,
`drc.json`, `erc.json`, drill reports and `sha256.json` accompany each board.
Gerber/drill ZIPs, schematic PDFs and layer/assembly previews are regenerated.
Gerbv rendering uses temporary X2-stripped viewer copies and slot overlays;
the actual fabrication files retain their original metadata and drill commands.

Physical worksheet entries remain NOT_RUN. The stock module has no component
removal instructions: use U7 absent, keep R16/R19/R14/U2, flash by USB outside
the host and disconnect USB before installing. See
[bring-up notes](HARDWARE-VALIDATION.md) and
[fabrication/assembly instructions](../hw/PCB-FABRICATION.md).
