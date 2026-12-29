# a2ext-carrier — stock-module revision

Revision **P3-JP2** retains the P3-compact dimensions and uses an unmodified WeAct RP2350B V1.0
module and through-hole components. Open the KiCad 10 project; symbols and
footprints are local. `BOM.csv` and `connections.json` describe the implemented
parts and wiring. No compatibility mode for the former pin map is provided.

The two-layer carrier is 94.695 × 74.74 mm including the Apple II insertion
tab. The insertion tab is now 65.532 mm wide, 0.508 mm narrower than the
original. The P3 slot contacts and electrical pin map are unchanged. M1 uses
two 2×15 female sockets. The original carrier was 5 mm wider and 4 mm taller.
See [fabrication/assembly notes](../PCB-FABRICATION.md),
[Gerbers/drills](a2ext-carrier-gerbers.zip), [top](previews/top.svg),
[bottom](previews/bottom.svg), and [assembly](previews/assembly-top.svg).

## JP2 serial selection

JP2 sits between R4 and R5 along the top edge. Fit R5 and R6 even
when leaving the shunt off. R4 remains the RUN pull-up. JP1 remains the separate slot-7 SYNC jumper.

```text
+3V3 ── JP2 ── R5 1 kΩ ──┬── GPIO25 (M1 H2.29, J2 pin 15)
                         └── R6 4.7 kΩ ── GND
```

| JP2 at module startup | GPIO25 | Application data | Bench test flashes |
|---|---|---|---|
| Open (default) | Low | Native USB CDC0 | 1 |
| Closed | High | UART0 on J2 pins 1 and 2 | 2 |

The standalone blink test passed on a hand-patched carrier. The default
[application builds](../../fw/README.md) now sample GPIO25 with internal
pulls disabled before driving the LED. They latch the selection until module
reset. Both USB ports always enumerate when attached to a PC. CDC1 is
reserved for debug. Firmware without application data leaves CDC0 and
UART0 idle. Only the blink test displays the flash counts above. See the
[application retest](../../docs/JP2-TESTS.md). Apple II /RES is separate from RUN.
JP2 controls neither power nor USB wiring. Keep USB disconnected in the host.

R5 limits current when the LED output goes low with JP2 closed. Never
bridge R5. R6 provides the default low even with the factory LED and R19
installed. Leave J2 pin 15 undriven on daughterboards. Older carriers
without the patch lack this external pull-down.

To retrofit a P3 carrier with power disconnected, connect J2 pin 17
(+3V3) through JP2 and R5 to pin 15, and R6 from pin 15 to pin 16 (GND).
See the [bench check](POWER-VALIDATION.md#jp2-bench-check).

## Choose J2

Install one 2×10 male header on the component side, with 2.54 mm pitch
and tails that fit the 1 mm plated holes. Viewed with the slot fingers
down, pin 1 is the upper-left square pad. Pin 2 is to its right.
Pins 19 and 20 form the bottom row.

- **Ribbon cable** — Fit the shrouded right-angle IDC20 shown in the
  [assembly plot](previews/assembly-top.svg). Its opening faces the right
  edge. Align the red stripe with pin 1 at the top. Check the actual
  header drawing against the footprint before ordering. The nominal face
  sits 3.055 mm inside the right edge after moving J2 and both spacer holes
  2.54 mm left. Check that the plug clears the board lip and seats fully
  with the chassis closed. The shroud partly covers the empty
  H1 hole, so leave both standoffs off. With the specified female J1 socket
  on the daughterboard, use a straight-through cable with a female carrier
  end and a male daughterboard end, or a pin-for-pin adapter. Verify
  continuity before use.
- **Direct stacking** — Fit a straight unshrouded header on the same pads.
  Keep the daughterboard in its original front-view orientation. Its bottom
  socket mates with J2 and both 2.7 mm holes align with H1/H2. Use M2.5
  spacers matched to the engaged connector height. The 45 mm board extends
  23.665 mm past the right edge of the carrier, before allowing for
  connectors. Check side clearance and adjacent slots.

The H1/H2 bores belong to the local J2 footprint. Keep that footprint for
both builds so the drill file retains the holes.

The pin and hole locations are verified in KiCad. Test the actual connector
fit, cable bend and signal quality on the intended machine. The compact
revision has no physical checkout yet.

## Choose and install the module

Use the stock V1.0 module with primary firmware flash **U6 fitted** and the
optional secondary flash/PSRAM footprint **U7 empty**. U6 is not PSRAM.
Choose this configuration when buying the board; do not desolder a memory chip.
Keep **R16, R19, R14, U2 and every other factory-fitted part intact**. An R13
pull-up, if supplied with U7 absent, is compatible with the 3.3 V UART TX use.
The module needs no SMD work. Its two 2x15 headers are not Pico-compatible.

With all power disconnected, solder the carrier's through-hole parts and
sockets, check supply/ground continuity and diode orientation, then insert the
module in the vendor top-view orientation. Leave JP1 open unless your Apple II
has verified composite SYNC on slot 7 pin 19. Do not hot-plug the card.

## Pins and firmware

The shared [pin contract](../pinout.json) assigns address GPIO2-17, data
GPIO26-33, controls GPIO18-22/24, and IRQ/NMI/SYNC GPIO34-36. All Apple II lines
are direct connections to non-ADC pads. /INT and /DMA chains pass through;
unused supplies and auxiliary bus signals are NC. Firmware only asserts
IRQ/NMI low or releases them. Apple /RES is observed separately from module RUN.

GPIO23/KEY is an active-low input, on IDC14. GPIO25/LED doubles as a startup input and retains its
factory LED load, on IDC15. Never externally drive KEY high or use either pin
as a video output. The demo lights the LED during C800 ownership and blinks it on a responder fault.
UART0 is GPIO0/1 (IDC1/2), 115200 8N1 at 3.3 V. Eleven video/general signals
GPIO37-47 occupy IDC3-13. GPIO40-47 are not 5 V-tolerant.

PIO0/base0 and PIO2/base16 capture paired windows; PIO1 handles VGA or DVI.
Use the current firmware with this board. `a2ext_key_pressed()` and
`a2ext_led(bool)` expose the onboard peripherals to other applications.

## Power and flashing

Installed operation uses slot power with USB disconnected:
`J1.25 -> F1 -> D1 -> VSYS -> M1 H1.2 (5V)`.
D1 is a 1N5819; its band/cathode is pad 1 toward VSYS. H1.1/VBUS is NC on the
carrier, but the module's stock U2 still supplies its 5V input from USB.
F2 feeds +5V_DB/HDMI from the fused slot rail before D1. R4 pulls RUN up;
C8/C9/C10 provide local decoupling. No bus-isolation or supply-supervisor ICs
are added for this hobby design.

To flash: turn off the host, remove the card, hold BOOTSEL and connect USB.
Release BOOTSEL and copy the UF2 to the boot drive. USB powers the module;
no slot-power fixture or modified cable is needed. Disconnect USB before
reinstalling the card. Do not connect USB while the card is installed: U2's
reverse-current behavior is not established. USB-only flashing does not power
HDMI +5 V; video bench tests use 5 V at slot pins 25/26 with USB disconnected.

Direct bus inputs require powered IOVDD at 3.3 V; the card has no power-off bus
isolation. On the IIe and IIGS, all expansion cards share the 500 mA +5 V
budget specified by [Apple Technical Note #68](https://apple2.gs/technotes/tn-iigs-068/).
Check the other cards and measure the complete A2Ext load, including the
daughterboard. Fuse hold ratings do not establish the available current.
Reserve the IDC 3.3 V output for light loads.

## Checks

Run `python3 tools/pinout.py` and
`python3 tools/check_schematics.py a2ext-carrier` from the repository root.
PCB checks and fabrication exports use `tools/check_pcbs.py`. Automated results
are recorded in `validation/`; power, bus timing and video still need
verification on the P3-JP2 layout. Use the [basic power checks](POWER-VALIDATION.md)
and [bring-up guide](../../docs/HARDWARE-VALIDATION.md) when building a prototype.
