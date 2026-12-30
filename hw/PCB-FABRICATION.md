# Two-layer prototype fabrication and assembly

Carrier **P3-JP2**, VGA/DVI/Mockingboard **PCB-P3-STOCK** and SSC **AT-5**,
2026-12-30. All five boards use through-hole
components and the carrier accepts an unmodified WeAct V1.0 primary-flash-only
module. P3 changes the carrier pin map and retains the stock USB power path;
use P3 firmware. The power arrangement remains simple: slot power when installed,
USB-powered flashing only outside the host. The compact carrier and new
Mockingboard PCB still need physical checks.

## Deliverables

Order each board separately using its own Gerber ZIP.

| Board | Outline dimensions | Editable board | Fabrication ZIP |
|---|---|---|---|
| Carrier | 94.695 x 74.74 mm including tab | [KiCad PCB](a2ext-carrier/a2ext-carrier.kicad_pcb) | [Gerbers/drills](a2ext-carrier/a2ext-carrier-gerbers.zip) |
| VGA | 45 x 45 mm | [KiCad PCB](a2ext-vga/a2ext-vga.kicad_pcb) | [Gerbers/drills](a2ext-vga/a2ext-vga-gerbers.zip) |
| DVI | 45 x 45 mm | [KiCad PCB](a2ext-dvi/a2ext-dvi.kicad_pcb) | [Gerbers/drills](a2ext-dvi/a2ext-dvi-gerbers.zip) |
| [Mockingboard](a2ext-mb/README.md) | 45 x 45 mm | [KiCad PCB](a2ext-mb/a2ext-mb.kicad_pcb) | [Gerbers/drills](a2ext-mb/a2ext-mb-gerbers.zip) |
| [SSC Wi-Fi AT-5](a2ext-ssc/README.md) | 45 x 45 mm with antenna cutout | [KiCad PCB](a2ext-ssc/a2ext-ssc.kicad_pcb) | [Gerbers/drills](a2ext-ssc/a2ext-ssc-gerbers.zip) |

**SSC power qualification is pending.** Before installing AT-5 in an Apple,
check the fused IDC19 supply under sustained Wi-Fi traffic. F2 has a
100 mA hold rating. See the [bench procedure](a2ext-ssc/README.md).
Keep the antenna cutout when routing the outline. AT-5 uses 0.75 mm
power and ground tracks and has no vias or copper pours.

The [90 × 90 mm V-score panel](a2ext-panel/README.md) is an optional production
reference that excludes AT-5. The instructions below apply to individual boards.

Each ZIP contains top/bottom copper, mask, silk and paste Gerbers, a closed
outline, a Gerber job file and separate plated/nonplated Excellon drills.
Copper and drills share the absolute origin. Do not mirror or rescale them.
Both paste layers are empty; no solder stencil is needed.
Open each `.kicad_pro` beside its board and retain the shared `a2ext.pretty`
library. `previews/` contains top/bottom layer plots and an assembly plot with
pad numbers; bottom plots show the view from the underside. `previews/`
also includes `gerber-top.png` and `gerber-bottom.png`, rendered from the actual
exported copper, mask, silk and drill geometry. `validation/`
contains ERC/DRC results, routed lengths, drill reports and SHA256 checksums of
the exported PCB, schematic and fabrication files.

![PCB overview](pcb-overview.png)

## Fabricator instructions

| Parameter | Specification |
|---|---|
| Stack | Two layers, FR-4, nominal 1.6 mm finished thickness |
| Copper | 35 um / 1 oz finished copper on each side |
| Traces | 0.25 mm nominal; 0.20 mm carrier minimum, 0.15 mm daughterboard minimum; 0.50 mm slot-power routing |
| Clearance | 0.20 mm carrier, 0.15 mm daughterboards, ground pours 0.20 mm |
| Vias | 0.60 mm pad / 0.30 mm finished plated drill, also 0.80 / 0.40 mm on the carrier |
| DVI HDMI signal pads | 0.80 mm lands / 0.55 mm plated holes; 0.125 mm annular ring |
| DVI HDMI shell tabs | Four plated 0.90 x 2.70 mm slots, not round holes |
| Mask / silk | Both sides, as supplied |
| Daughterboard finish | ENIG |
| Carrier finish | Selective hard gold on both sets of 25 contacts; ENIG elsewhere |
| Carrier insertion edge | 45 degree bevel on both faces; maximum 1.0 mm setback from the bottom outline |
| Profile | Edge.Cuts; no panelization or breakaway tabs included |

Quote the hard-gold process and bevel explicitly; these instructions are not
encoded in Gerber copper. Fingers are 1.778 x 7.62 mm on 2.54 mm pitch, ending
1.27 mm above the bottom edge. The tab is 65.532 mm wide and projects 10.16 mm
below the shoulders. Measure between the straight sides above the 1.27 mm
corner chamfers. The revised profile removes 0.254 mm per side from the
66.04 mm tab while preserving the finger locations. This matches the
65.532 mm span measured on the Edge.Cuts Gerbers exported from
[A2DVI](https://github.com/rallepalaveev/A2DVI) v1.6, v2.4 and v5.1.
The tab contains no paste or ground pour. Check finished
thickness against the actual host slot before inserting an assembled card.

The carrier has track/via keepouts over the slot-contact wiping area. Routing
enters the board-side ends of the fingers; the generator uses shortened
router-only access shapes while the actual PCB/Gerbers retain full 7.62 mm
contact pads. The checker rejects any routed copper extending beyond Y120.5 mm
into that region. Do not remove these keepouts during manual routing.

## Footprints and component selection

| References | Physical implementation |
|---|---|
| Carrier J1 | 50-contact Apple II edge; pins 1-25 component side, 50-26 opposite |
| Carrier M1 | Stock WeAct RP2350B V1.0 (U7 absent); two top-mounted 2x15, 2.54 mm female sockets |
| Carrier J2 | 2x10 male, 2.54 mm pitch. Shrouded right-angle for ribbon or straight unshrouded for stacking |
| VGA/DVI/MB/SSC J1 | **Bottom-mounted** vertical 2x10, 2.54 mm female socket |
| SSC J2/J3 | Top-mounted vertical male/female 1×4, 2.54 mm pitch. Both pin 1 pads are 5 V. See [bench wiring](a2ext-ssc/README.md#bench-headers) |
| SSC M1 | ESP32-C3 SuperMini in two 1×8 sockets, 2.54 mm pitch, 15.24 mm between rows |
| VGA J2 | Right-angle female DE-15HD, 2.29 x 1.90 mm signal pitch, 25 mm shell-hole spacing, 3.03 mm edge-pin offset / 4.94 mm shell-hole-to-edge offset |
| DVI J2 | **Kycon KDMIX-SL1-NS-WS-B15**, upright right-angle HDMI Type A; all 19 signal pins and four SH/GND shell tabs through-hole |
| Carrier D1 | **1N5819**, axial DO-41, leads formed to 10.16 mm pitch; pad 1 cathode/band, pad 2 anode |
| Carrier F1/F2 | **Bourns MF-R050 / MF-R010**, 500 mA / 100 mA hold at 23 C; radial, 5.1 mm lead pitch, 0.9 mm holes |
| All resistors | Axial DIN0207, nominal 1/4 W, maximum body 6.3 x 2.5 mm, leads formed to 7.62 mm pitch; retain BOM values and tolerances |
| Carrier C8 / DVI C1 / Mockingboard C2 | 100 nF nonpolar radial ceramic, at least 10 V; 5.0 mm pitch, maximum 7.0 x 4.5 mm body |
| Mockingboard C1 | 47 µF radial electrolytic rated at least 10 V, 6.3 mm diameter, 2.5 mm pitch. Connect pin 1 (+) to VIN and pin 2 (−) to GND |
| Mockingboard M1 | Six short wires to the separate HiLetgo PCM5102A breakout. Match the signal labels on both ends |
| Carrier C9/C10 | **TDK FG26X5R1H106KRT00**, 10 uF, 50 V, X5R radial ceramic, 5.0 mm pitch; account for DC-bias derating |
| Carrier JP1 | 1x2, 2.54 mm; leave open unless slot-7 SYNC is verified |
| Carrier JP2 | Vertical 1×2, 2.54 mm, optional removable shunt. [Data on CDC0 when open, UART0 when closed](a2ext-carrier/README.md#jp2-serial-selection) with JP2 firmware |
| Carrier R5 / R6 | 1 kΩ / 4.7 kΩ respectively, 1% axial. Populate both for JP2 |
| PCB H references | 2.7 mm nonplated holes for M2.5 hardware |

Compare the VGA connector manufacturer's drawing to the local footprint before
purchasing. A generic DE-15 part description is insufficient. Use the exact
Kycon HDMI part above; the previous Molex connector cannot fit this revision.
Its signal rows have 1.155 mm pitch within each row, 1.0 mm row spacing and
0.5775 mm staggering. The source footprint follows the vendor drawing.

The schematics contain no separate ICs to convert to DIP. The RP2350B and its
support components remain on the preassembled WeAct module, plugged into
through-hole sockets. Their factory SMD components stay intact; no SMD
soldering or component removal is required anywhere in the assembly workflow.
Card-edge fingers are planar contacts, not surface-mount components.

## Assembly and mating

1. Populate carrier leaded parts and check D1 polarity: the diode band goes to
   pad 1 / VSYS. Form resistor leads to 7.62 mm and diode leads to 10.16 mm
   without stressing the body. Use nonpolar ceramic capacitors. Follow the
   [carrier notes](a2ext-carrier/README.md) to select the stock U7-absent module,
   install its sockets and plug it in without modifying it.
2. Choose the [carrier J2 assembly](a2ext-carrier/README.md#choose-j2)
   before soldering. Fit the daughterboard J1 socket underneath. The cable
   build requires a female-to-male connection to that socket. Check pin 1
   at both ends. The cable exits to the right, red stripe at the top.
   Leave both holes empty with the angled header. Its housing overlaps H1.
3. For direct stacking, use the straight header and match the M2.5 spacers
   to the engaged socket height. H1/H2 are 37 mm apart. Both copper layers
   have keepouts around these holes. They are separate from the WeAct
   header names. The 45 mm board projects 23.665 mm beyond the right edge.
4. Check lid, cable, connector and neighboring-card clearance.
   The Kycon port is upright, with a body height of about 16.4 mm; it exits the
   right board edge and overhangs by about 1.5 mm. Its panel opening differs
   from PCB-P1. Carrier F1/F2 bodies can reach 13.7 / 12.7 mm above their leads;
   reserve additional height for their lead forming and actual mounting.
5. Continuity-test supplies and grounds. Flash with USB/BOOTSEL while the card
   is outside the Apple II, then unplug USB before installation. No fixture is
   needed for flashing. The slot supply
   powers HDMI +5 V, which is unavailable during USB-only flashing.

M1 follows the vendor top view: H2 is the upper header, H1 the lower. Outer rows
are 38.1 mm apart, columns use 2.54 mm pitch, and the body outline measures
41.402 x 41.148 mm. Socket polarity and physical fit still require inspection
on actual parts.

## DVI routing and physical acceptance

Resistor-to-HDMI pairs use one copper layer per pair without vias: D0/D1 on
F.Cu, D2/clock on B.Cu. The three shorter conductors include small tuning
sections; output traces are approximately 18.5-29.4 mm long and have less than
0.020 mm intra-pair length difference. Both sides contain ground pours. The
through-hole resistors and connector add lead parasitics that PCB trace lengths
do not model. Carrier and IDC-to-resistor paths use the fixed pin map
and are not pair-length tuned or impedance controlled; complete net lengths
are in the validation summaries. Two-layer FR-4 and the reference's resistor
drive are experimental. DRC does not establish eye quality, HDMI compliance
or stable operation at the firmware's experimental 252 MHz clock.

Most grounded pads use thermal reliefs for hand soldering. Carrier C10 ground, M1 H1.3 and the
HDMI shell tabs use solid pour connections; allow adequate soldering heat.
Bourns PTC substitutions have different series resistance and trip curves from
the previous unspecified 1206 parts. Verify VSYS at load and +5V_DB at HDMI
pin 18 with the intended monitor, including fuse heating and recovery.

## Reproduction

[AT-5 regeneration](a2ext-ssc/README.md#regenerate-and-check) includes routing in the PCB generator. Skip the external router and pour steps for SSC.

```sh
python3 tools/check_schematics.py a2ext-carrier a2ext-vga a2ext-dvi a2ext-mb a2ext-ssc
/usr/bin/python3 tools/check_pcbs.py --export
```

The second command refills pours, requires zero ERC/DRC/parity findings, checks
pad contracts and mating geometry, and exports fabrication packages.
To refresh the Gerber PNG previews and overview, with Gerbv, Pillow and DejaVu
Sans installed, run `python3 tools/render_pcbs.py`. An executable outside PATH
can be selected with `--gerbv /path/to/gerbv`. Only temporary viewer copies lose
X2 metadata. The PNG backend omits G85 slots, so a temporary Gerber layer
derived from the actual Excellon slot commands supplies their visible geometry;
fabrication files retain their original G85 commands and dimensions.
`tools/pcbs.py` explicitly regenerates placement and DSN files and **replaces
routed PCBs**. Preserve manual work before running. The released carrier has manual routing
adjustments to remove unused fanout vias and duplicate tracks. Check new router
output for clearance and connectivity before exporting:

```sh
/usr/bin/python3 tools/pcbs.py
# Run Freerouting 2.5.0 for each board, for example:
java -Djava.awt.headless=true -jar /path/to/freerouting-2.5.0.jar \
  --gui.enabled=false --user_data_path=/tmp/a2ext-router -da \
  -de build/pcb/a2ext-carrier/a2ext-carrier.dsn \
  -do build/pcb/a2ext-carrier/a2ext-carrier.ses -mt 1 -mp 20
# Repeat for a2ext-vga and a2ext-dvi before importing all sessions.
/usr/bin/python3 tools/pcbs.py --import-session build/pcb
/usr/bin/python3 tools/pcbs.py --finish
/usr/bin/python3 tools/check_pcbs.py --export
```

The Mockingboard uses fixed routes and skips Freerouting. Regenerate it separately with the following commands.

```sh
python3 tools/schematics.py mb
/usr/bin/python3 tools/pcbs.py a2ext-mb
/usr/bin/python3 tools/pcbs.py --finish a2ext-mb
/usr/bin/python3 tools/check_pcbs.py --export a2ext-mb
python3 tools/render_pcbs.py --board a2ext-mb
```

DSN clearances and widths are written explicitly because standalone pcbnew
does not load project net classes during export. The final check accepts no
design-rule exceptions. DVI output tracks are preserved from the reviewed
`a2ext-dvi/tmds-routing.json` template and locked before autorouting the other
nets. Update that template when moving its resistors or HDMI connector.

## Sources

- [Tebl compact Apple II prototyping card](https://github.com/tebl/Apple2-Prototyping-Card/tree/master/small), revision `91ed325a28d3013bd6c6971858b9d634d92732c9`: measured envelope, tab and contact geometry, drawn for this project.
- WeAct V1.0 mechanical and pin drawings in `ref/WeActStudio.RP2350BCoreBoard/HDK/`.
- KiCad 10 footprints: attribution and retained license in [a2ext.pretty/README.md](a2ext.pretty/README.md).
- [Kycon KDMIX-SL1-NS-WS-B15 drawing](https://www.kycon.com/Pub_Eng_Draw/KDMIX-SL1-NS-WS-B15.pdf), revision A7: signal holes, plated slots, body and panel geometry.
- [Bourns MF-R data sheet](https://www.bourns.com/docs/product-datasheets/mf-r.pdf): independently drawn radial fuse footprints and height/hold-current limits.
- [Vishay 1N5819 data sheet](https://www.vishay.com/docs/88525/1n5817.pdf): leaded Schottky replacement.
- [TDK FG26X5R1H106KRT00](https://product.tdk.com/en/search/capacitor/ceramic/lead-mlcc/info?part_no=FG26X5R1H106KRT00): nonpolar leaded 10 uF capacitors.
- [Freerouting CLI documentation](https://github.com/freerouting/freerouting/blob/master/docs/command_line_arguments.md), used with version 2.5.0.
