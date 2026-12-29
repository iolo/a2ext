# a2ext

GOAL: A beginner-assemblable hobby Apple II extension card using a stock WeAct
Studio RP2350B Core Board, with VGA, DVI and Mockingboard daughterboards.

Revision **P3 / stock module**, 2026-10-19. Replace the earlier implementation;
there is no old-pinout firmware mode or backward-compatibility requirement.
Use full parallel address/data capture, not multiplexing to save GPIOs.
The host scope is Apple II/II+ and IIe, including IIe auxiliary-memory video.

## Deliverables

1. Carrier KiCad schematic, PDF, BOM, two-layer PCB, Gerbers/drills and assembly notes in `hw/a2ext-carrier`.
2. RGB333 VGA equivalents in `hw/a2ext-vga`.
3. DVI over HDMI connector equivalents in `hw/a2ext-dvi`.
4. Shared capture, active-response, UART and shadow library in `fw/a2ext-lib`.
5. ROM-enabled VGA firmware in `fw/a2ext-vga`.
6. ROM-enabled DVI firmware in `fw/a2ext-dvi`.
7. Diagnostics in `fw/a2ext-diag` with continuous capture and an optional slot ROM controlled by `rom on` and `rom off`.
8. Mockingboard firmware in `fw/a2ext-mb` and the PCB and DAC wiring in `hw/a2ext-mb`.

Keep reference trees unchanged and retain upstream licenses/attribution.
Produce ELF, UF2 and linker maps with documented dependencies. Verify the
implementation with host tests, real firmware builds, ERC, PCB DRC and netlist
agreement. Record actual hardware bring-up separately; software checks are not
proof that a physical Apple II or monitor has been tested. This is a hobby
prototype, not a certification or product-compliance exercise.

## Assembly and stock module

- All soldering on the four custom boards is through-hole. Any separate ICs
  must be DIP; use sockets for the module and appropriate ICs. Never require
  component removal, trace cuts, SMD pad bridges, or SMD soldering on the module.
- Use the WeAct V1.0 board with primary firmware flash U6 fitted and optional
  secondary memory U7 absent. U6 is flash, not PSRAM. Purchase this stock
  configuration; populated U7 variants are outside this revision's scope.
- Keep R16, R19, R14, U2 and all other factory-fitted components intact. With U7
  absent, R14 can remain and any R13 pull-up is on 3.3 V UART TX, not a 5 V bus
  line. No module memory rework is part of assembly.
- GPIO23 remains the active-low KEY input; never configure or externally drive
  it as a push-pull output. On P3-JP2, sample GPIO25 with pulls disabled at startup
  (data only, open = CDC0, closed = UART0), then restore the status LED output with
  its factory LED load. Export both through IDC20 as dedicated functions.
- BOOTSEL, RUN/reset, SWD, USB and primary flash remain usable.
- The module uses two 2x15 2.54 mm headers, not Pico headers; its body is about
  41.4 x 41.1 mm. Preserve USB/button access and check header orientation.
- Retain the compact 94.695 x 74.74 mm carrier and 45 x 45 mm daughterboard
  envelopes where practical, through-hole video connectors, and a 65.532 mm slot tab.
  Support a right-angle IDC20 ribbon header or a straight stacking header
  with spacers. Larger geometry is acceptable if assembly needs it.

## Practical power arrangement

Keep the simple direct bus and existing fused slot supply:
`slot 25 -> F1 -> D1 -> VSYS -> module H1.2 (marked 5V)`.
D1 is a through-hole 1N5819 with cathode/band toward VSYS. H1.1/VBUS is
unconnected on the carrier; stock on-module U2 remains connected internally
between USB VBUS and module 5V. F2 supplies IDC/HDMI +5V_DB from the fused slot
rail before D1. Retain supply decoupling and the RUN pull-up.

Normal use: power the card from the Apple II slot with USB disconnected.
Flashing: turn off the Apple II, remove the card, hold BOOTSEL and plug in an
ordinary USB cable, then copy the UF2. USB supplies module power; no external
slot-power fixture is required. Disconnect USB before inserting the card.
USB-only operation does not supply the daughterboard's slot-derived +5V_DB;
USB flashing does not need a monitor. Power video bench tests from slot pins
25/26 with the card outside the host and USB disconnected.

No extra supply-isolation ICs, supervisors, or automatic power-switching system
are required. Do not assume that the unspecified U2 isolates an attached PC
from slot power: simultaneous installed USB use is not part of this simple
operating procedure. Do not hot-plug the card. Direct 5 V bus inputs require
powered module IOVDD at 3.3 V; this circuit has no power-off bus isolation.
Keep GPIO40-47 on the 3.3 V daughterboard interface.

Budget the complete card against the host's remaining slot power.
[Apple Technical Note #68](https://apple2.gs/technotes/tn-iigs-068/) specifies
500 mA at +5 V shared by all expansion cards on the IIe and IIGS. The original
400 mA carrier plus 100 mA daughterboard design allowances would consume
that entire budget. Measure the actual load. Use IDC 3.3 V only for light loads.

## Shared wiring contract

`hw/pinout.json` is the authoritative allocation; `tools/pinout.py` generates
`fw/a2ext-lib/include/a2ext_pins.h`. All 48 GPIOs are assigned: 33 Apple II,
2 UART, 11 daughterboard/video, and 2 dedicated KEY/LED signals.

### Apple II slot to GPIO

Slot numbering is counter-clockwise: component-side pins 1-25 oppose pins
50-26. /INT chains 23-28 and /DMA chains 24-27 pass through. Slot 25 is +5 V,
26 is ground; +12 V, negative supplies, /RDY, /DMA, /INH, auxiliary clocks and
USER1 are not connected. Keep JP1 open unless slot-7 pin 19 has verified
composite SYNC. Apple /RES is an observed input, separate from module RUN.
IRQ/NMI assert low or release; the host supplies their pull-ups.

| Signal | Slot contact | GPIO | Direction |
|---|---|---|---|
| A0 | 2 | 2 | input |
| A1 | 3 | 3 | input |
| A2 | 4 | 4 | input |
| A3 | 5 | 5 | input |
| A4 | 6 | 6 | input |
| A5 | 7 | 7 | input |
| A6 | 8 | 8 | input |
| A7 | 9 | 9 | input |
| A8 | 10 | 10 | input |
| A9 | 11 | 11 | input |
| A10 | 12 | 12 | input |
| A11 | 13 | 13 | input |
| A12 | 14 | 14 | input |
| A13 | 15 | 15 | input |
| A14 | 16 | 16 | input |
| A15 | 17 | 17 | input |
| D0 | 49 | 26 | bidirectional |
| D1 | 48 | 27 | bidirectional |
| D2 | 47 | 28 | bidirectional |
| D3 | 46 | 29 | bidirectional |
| D4 | 45 | 30 | bidirectional |
| D5 | 44 | 31 | bidirectional |
| D6 | 43 | 32 | bidirectional |
| D7 | 42 | 33 | bidirectional |
| RWB | 18 | 18 | input |
| DEVSEL_N | 41 | 19 | input |
| IOSEL_N | 1 | 20 | input |
| IOSTRB_N | 20 | 21 | input |
| PHI0 | 40 | 22 | input |
| RES_N | 31 | 24 | input |
| IRQ_N | 30 | 34 | open_drain |
| NMI_N | 29 | 35 | open_drain |
| SYNC | 19 | 36 | input |

### IDC20

Odd/even contacts oppose each other: 1/2, 3/4, through 19/20. UART directions
are from the carrier, 115200 8N1 at 3.3 V. All daughterboard signal pins use
3.3 V logic. RUN may be pulled low by an open-drain output, never driven high.
Supply pins are outputs. KEY_N is input-only; LED has the factory LED load.

| IDC contact | Function | GPIO |
|---|---|---|
| 1 | UART_TX | 0 |
| 2 | UART_RX | 1 |
| 3 | GPIO37 | 37 |
| 4 | GPIO38 | 38 |
| 5 | GPIO39 | 39 |
| 6 | GPIO40 | 40 |
| 7 | GPIO41 | 41 |
| 8 | GPIO42 | 42 |
| 9 | GPIO43 | 43 |
| 10 | GPIO44 | 44 |
| 11 | GPIO45 | 45 |
| 12 | GPIO46 | 46 |
| 13 | GPIO47 | 47 |
| 14 | KEY_N | 23 |
| 15 | LED | 25 |
| 16 | GND | — |
| 17 | +3V3 | — |
| 18 | RUN_N | — |
| 19 | +5V_DB | — |
| 20 | GND | — |

## VGA daughterboard and firmware

Use GPIO37-45 for R0-R2, G0-G2 and B0-B2 respectively, GPIO46/47 for HSYNC/VSYNC.
IDC contacts 3-13 carry these eleven signals. KEY, LED, UART, RUN and power
contacts are unused by this passive daughterboard.

Per color, connect bits 0/1/2 through 2 kohm / 1 kohm / 500 ohm 1% resistors to
DE-15 pins 1/2/3 (red/green/blue). The ideal full scale is 0.686 V into 75 ohms.
Connect sync through 47 ohm resistors to DE-15 pins 13/14. Connect ground to
5/6/7/8/10 and shell; leave other contacts unconnected. Use the documented
right-angle through-hole DE-15HD footprint, not an arbitrary connector pattern.

Port the bundled AppleII-VGA renderer to the shared shadow model. Use PIO1
base 16, contiguous RGB output, and 64-bit GPIO masks. Default to nominal
640x480/60 Hz; render scanlines rather than allocating a full output framebuffer.

## DVI daughterboard and firmware

| Lane | GPIO positive/negative | IDC positive/negative | HDMI positive/negative |
|---|---|---|---|
| D0 | 38/39 | 4/5 | 7/9 |
| D1 | 40/41 | 6/7 | 4/6 |
| D2 | 42/43 | 8/9 | 1/3 |
| Clock | 44/45 | 10/11 | 10/12 |

Use 270 ohm 1% series resistors per conductor and the through-hole Kycon
KDMIX-SL1-NS-WS-B15 HDMI connector. Ground pins 2/5/8/11/17 and shell;
pin 18 receives +5V_DB with 100 nF decoupling. Leave DDC, HPD, CEC and utility
unconnected. GPIO37/46/47, KEY/LED, UART, RUN and 3.3 V are unused.

Port the bundled A2DVI renderer/libdvi approach to the common shadow model.
Use PIO1 base 16, adjacent even/odd pairs, 64-bit GPIO masks and
`invert_diffpairs=false`. Clock uses the PWM slice for GPIO44/45. Default to
nominal 640x480/60 Hz. Audio, EDID and HDMI certification are outside scope.
Follow the [firmware clock decision](docs/clock-policy.md). Use 252 MHz for
all firmware targets. Keep default core voltage.

## Shared firmware and diagnostics

- Default library capture uses PIO0/base0 and PIO2/base16, synchronized on the same
  PHI0 edge. Capture the two 32-bit windows together after the existing
  29-cycle delay at 126 MHz. Combine full address/data/control information,
  check the overlapping GPIO16-31 samples, and invalidate both streams on
  FIFO loss or overwrite. Diagnostics use PIO0/PIO1 SM1 at tick 45 for
  concurrent capture while PIO0/PIO2 SM0 handle optional ROM replies.
- Use bounded paired DMA buffers (four channels). Publish a block only after
  both halves finish; retain nonblocking atomic bus-cycle reads, overflow
  counters, epochs and a coherent last-cycle getter interface.
- The diagnostic ROM and both video ROMs use an early address sample on PIO0,
  tagged replies on PIO2 and a paired delayed sample for writes. Only PIO2 drives GPIO26-33, all eight data
  pins together. Reject stale/zero replies, enforce selected reads and C800
  ownership/CFFF release, and release the bus before disabling PIO.
- Keep active mode explicit and experimental. Document the remaining final-
  enable/reset race and lack of CPU acknowledgement rather than claiming a
  software test establishes physical response timing.
- `a2ext_init`, `a2ext_getaddr`, `a2ext_getdata`, `a2ext_putdata`, `a2ext_irq`,
  `a2ext_nmi`, reset/SYNC callbacks and nonblocking serial I/O belong in the library.
  Expose CDC0 and CDC1 on all images. Reserve CDC1 for diagnostics.
  Leave CDC0 and UART0 idle unless the application enables data.
  Add `a2ext_key_pressed` and `a2ext_led` for the stock module peripherals.
- Core 0 handles TinyUSB, UART and callbacks. In video firmware, core 1 responds to
  slot reads and queues display events. Core 0 applies them before rendering.
  Missing optional SYNC must not prevent capture or video.
- Share main/aux RAM shadowing and soft-switch tracking between renderers.
  Preserve RAM on reset, invalidate knowledge on capture loss, and document
  that capture cannot reconstruct earlier host writes. Support 40-column text,
  lores/hires, mixed mode, both pages, and IIe 80-column/alternate-character,
  double-lores/double-hires and relevant banking/80STORE/IOUDIS behavior.
- Provide one diagnostic console with tracing, optional slot ROM, text
  queues and explicit IRQ/NMI controls. Use one II/II+/IIe diagnostic UF2
  with boot title detection and a manual model override. Retain host
  renderer replay tests.

## References

- [WeAct Studio RP2350B Core Board](ref/WeActStudio.RP2350BCoreBoard/README.md)
- [Module schematic](ref/WeActStudio.RP2350BCoreBoard/HDK/RP2350B_SCH.pdf)
- [Module dimensions](ref/WeActStudio.RP2350BCoreBoard/HDK/尺寸图.pdf)

- [AppleII-VGA](https://github.com/markadev/AppleII-VGA) original by markadev
- [AppleII-VGA-rallepalaveev](https://github.com/rallepalaveev/AppleII-VGA) for RP2350B by rallepalaveev
- [A2DVI](https://github.com/rallepalaveev/a2dvi)
- [A2DVI-Firmware](https://github.com/ThorstenBr/A2DVI-Firmware)
- [A2C_DVI_Prototype](https://github.com/FarLeftLane/A2C_DVI_Prototype)
- [a2pico](https://github.com/oliverschmidt/a2pico)
- [Raspberry Pi Pico C SDK](https://www.raspberrypi.com/documentation/pico-sdk/)
