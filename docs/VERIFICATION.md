# P3 stock-module verification

Revision **PCB-P3-STOCK**. The original October checks were software-only.

## P3 slot 7 bench report (2026-12-15)

The user tested the v2 demo on an enhanced Apple IIe in 40-column mode
with a stock WeAct RP2350B (R16 and R19 intact). The card started without
pressing Pico RST. Slot reads were stable. A read-only check reported
`rom_reads=15 queued=15 driven=15`, `missed=0` and `fault=none`.
`C7A0G` printed `4132455854204445` and `C700G` displayed the banner and
started the IDC UART terminal. The repeated status snapshot does not
establish a counter delta for the expansion reads.

The [handoff](../HANDOFF.md) records the image hash and test procedure.
Electrical margins, bus timing, IRQ/NMI and other slots remain unverified.

## Passive debugger coverage

[Debugger replay](../tests/test_debug.c) feeds paired samples through the
firmware trace and shadow logic. [Serial tests](../tests/test_debug.py)
exercise the same C command handler and Python client over a POSIX
pseudo-terminal using pyserial. The slot 7 bench report above applies only
to the demo. The debugger still needs installed UART and DMA checks.

## Reproduce

```sh
python3 tools/smoke.py --erc --firmware-from build/local
/usr/bin/python3 tools/check_pcbs.py --export
python3 tools/render_pcbs.py --gerbv /path/to/gerbv
```

The build matrix reads dependency paths from `build/local`, creates fresh
build folders and builds demo/debug/VGA/DVI/Mockingboard in default IIe, II/II+ and
video-test-pattern configurations. `build/last-verification.json` identifies
the latest matrix and its saved configure/build logs. The 2026-12-16 run checked 19 ELF/UF2/map
sets and SRAM budgets, including the standalone VGA chart and setup ROM for
both Apple models. The ROM build requires the AppleII-VGA fonts. With py65
installed, both menu builds passed emulated entry, expansion ROM selection
and release, previews, save and return in slots 1–7. Host tests use undefined-behavior/bounds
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
AN3/DHIRES (Apple IIe Technical Reference Manual, table 2-10, p.29). The default
shadow policy retains RAM on reset and reacquires switches from bus accesses.
IIe video assumes 80STORE and RAMWRT off and IOUDIS on at startup and reset.
After capture loss, initialize switches explicitly before redrawing.

## DVI bench retest

On 2026-12-21 the user reported inverse `@` characters in text mode and
black HGR output. Reset sometimes restored text for a few seconds. Mode
switching still appeared to work. After trying the revised DVI firmware,
the user reported working output with no issues observed so far.

The local Release build of `build/a2ext-dvi.uf2` (IIE, test pattern off)
matched a clean build byte for byte. Its SHA-256 is
`42d7dabd531821aa186c9fd4aebc5e9de58f165091f786905538b77cc1a2a434`.

The revision moves the bus sample later, copies only the selected display
pages and keeps the last observed bytes and bank selection across capture
gaps. [Host replay](../tests/test_render_dvi.c) verifies that text and HGR
writes resume after a simulated gap. Missed writes or bank switches can
still leave stale content. Reinitialize the switches and redraw if needed.

No UART counters or timing measurements accompanied the retest. The
original cause, individual mode coverage and sustained stability remain
open. See the [DVI checks](../fw/a2ext-dvi/README.md#checking-capture-on-the-iie)
for the diagnostic procedure.

## Apple IIe VGA bench results

On 2026-12-16 the user confirmed stable VGA output across the firmware
bring-up sequence, culminating in `a2ext-vga-double.uf2`. The assembled
board displayed 40-column text, native IIe 80-column text, both HGR pages,
mixed HGR, double lores and double hires.

Rapid HGR page flipping passed with the Applesoft program below and again
with lines 70 and 90 deleted. The two pages contain opposite diagonals.
Lines 60 and 80 select page 1 ($C054) and page 2 ($C055), respectively.

```basic
10 HGR
20 HCOLOR=3
30 HPLOT 0,0 TO 279,191
40 HGR2
50 HPLOT 279,0 TO 0,191
60 POKE 49236,0
70 FOR I=0 TO 100:NEXT I
80 POKE 49237,0
90 FOR I=0 TO 100:NEXT I
100 GOTO 60
```

This was a visual check. The maximum switching rate and number of page
changes displayed per second were not measured.

Videx 80-column hardware was untested and the current
VGA firmware does not enable Videx support. These observations cover VGA only.

## Apple IIe VGA setup ROM v2

On 2026-12-16 the user confirmed that the setup menu worked in both
slot 1 and slot 7 with `a2ext-vga-rom-v2.uf2`. The first ROM build had
halted before showing the menu in both slots. The exact cause was not isolated.

The IIe build output `build/a2ext-vga-rom.uf2` matched the v2 test image
byte for byte. Its SHA-256 is
`428521b605bd7bdb7e3ad404530ad97984c01aa1f41787ed7b314205d2d5c6fc`.

The user confirmed that saving and loading settings worked. With two monitors
connected, the triangle preview appeared on VGA while built-in composite
continued to show the text menu, as designed. The preview uses card-local RAM.
The user also confirmed that COLOR BARS and VIEW CHARACTERS appeared on
both monitors. These previews use host screen memory.

Persistence across a full power cycle, original configuration disk operation
and bus timing margins have not been separately confirmed.

## Apple IIe VGA setup ROM v3

On 2026-12-18 the user confirmed that repeat saves worked with
`a2ext-vga-rom-v3.uf2`. The rebuilt IIe image matched the tested UF2
byte for byte. Its SHA-256 is
`2f5b147b32f838db4259ca43664492cc1406878e8008e64adce7ade3199f6010`.

With v2, a later save failed almost immediately. A host test reproduced
this with one unrelated byte in the second sector. The physical flash
contents were not inspected. The [v3 storage policy](../fw/a2ext-vga/rom/README.md)
keeps the current save and tries two additional sectors when necessary.

Host tests cover six successive saves with a blocked sector, selection of
the last spare, protection of another model's settings, exhausted space
and failed programming. The 6502 tests check each error message and timeout.
Power-cycle retention still needs a separate hardware check.

## Tools and artifacts

The original checks used Pico SDK 2.2.0. The December matrix used SDK
2.3.1 with TinyUSB. Its Release IIe demo matched the archived UF2 byte for
byte. SDK 2.2.0 also built the demo with TinyUSB supplied separately and
the other three targets without TinyUSB. ARM GCC 14.2.1/newlib and ca65/ld65
build the firmware; installed picotool 2.3.1 generates UF2 files (binary hash
recorded in `fw/dependencies.json`). The current demo requires TinyUSB for its USB console.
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
