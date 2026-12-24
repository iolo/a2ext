# a2ext-vga

Revision 1.0-stock uses A4 landscape with enlarged text: 1.524 mm pin names,
wire labels and values, 1.27 mm pin numbers, and 1.778 mm references/notes.
The revised layout preserves all electrical connections.

KiCad 10 schematic and project-local symbols for a passive 9-bit VGA
daughterboard. J1 follows the common IDC20 pinout. J2 is a female DE-15HD;
its SH pin represents both plated shell/mounting contacts in the selected
project-local DE-15 footprint.

The PCB-P3-STOCK 45 x 45 mm two-layer board uses axial 1/4 W DIN0207 resistors
with leads formed to 7.62 mm pitch, a bottom-mounted 2x10 female
socket at J1, and a right-angle DE-15HD female connector at J2. The connector
requires 2.29 x 1.90 mm signal pitch, 25 mm shell-hole spacing, and a 3.03 mm
edge-pin-offset pattern. Compare its mechanical drawing before purchasing.
H1/H2 are 2.7 mm spacer holes aligned with the carrier. See
[fabrication notes](../PCB-FABRICATION.md), [Gerbers and drills](a2ext-vga-gerbers.zip),
[top](previews/top.svg), [bottom](previews/bottom.svg), and
[assembly](previews/assembly-top.svg) plots. DRC, ERC, and schematic parity
reports in `validation/` have zero findings.
All components use through-hole leads; no SMD assembly or solder stencil is
required. The original resistor values and tolerances are preserved.

GPIO37-45 are R0-R2, G0-G2, B0-B2. GPIO46/47 are HSYNC/VSYNC. UART, KEY/LED,
power, and RUN are unused. Both IDC ground contacts connect to VGA grounds and
shell. DDC, ID, and pin 9 power are unconnected, as specified in the PRD.

Each color has 2 kohm, 1 kohm, and 500 ohm resistors for bits 0, 1, and 2.
Use 1% tolerance. With a 75 ohm monitor load and ideal 3.3 V GPIO outputs:

`Vout = 3.3 * (b0/2000 + b1/1000 + b2/500) / (1/75 + 1/2000 + 1/1000 + 1/500)`

The eight nominal levels are 0, 0.0980, 0.1960, 0.2941, 0.3921, 0.4901,
0.5881, and 0.6861 V. Full-scale current is 9.15 mA per color; the MSB GPIO
supplies about 5.23 mA. Firmware pad drive settings must support this load;
start with 8 mA drive and verify voltage and edge quality on hardware. Real
GPIO output impedance changes these ideal values.

R10/R11 are 47 ohm series resistors on sync. Use a [straight J2 header](../a2ext-carrier/README.md#choose-j2) for direct mating
for initial qualification; an IDC ribbon cable has no validated length.

Validation: KiCad ERC and exported named-net checks; physical levels and
640x480 timing are not yet tested. Run from the repository root:

```sh
python3 tools/schematics.py vga
python3 tools/check_schematics.py a2ext-vga
```

Design references: PRD resistor network and the bundled A2VGA2 schematic.
