# Mockingboard daughterboard with HiLetgo PCM5102A

[KiCad PCB](a2ext-mb.kicad_pcb) · [Gerbers and drills](a2ext-mb-gerbers.zip) · [BOM](BOM.csv) · [Assembly drawing](previews/assembly-top.svg) · [Validation](validation/summary.json)

The 45 × 45 mm board supports [both compact carrier J2 options](../a2ext-carrier/README.md#choose-j2). Fit the 2 × 10
female socket (2.54 mm pitch) on the **bottom** at J1. Align its square
pad with carrier J2 pin 1. Use the two 2.7 mm holes for M2.5 supports when stacking.
See the [fabrication notes](../PCB-FABRICATION.md) for the stack and hardware.

Mount the six-pin HiLetgo breakout separately and secure it so plugging
in the stereo cable cannot pull on the wires. Run six short insulated
wires between the matching labels on M1 and the breakout. M1 has 1 mm
plated holes on 2.54 mm centers. Verify the terminal names on your module
before soldering. The PCB provides no mechanical support for the DAC.
Check the capacitor lead spacing in the BOM and allow clearance above C1.

![Component side from exported Gerbers](previews/gerber-top.png)

[HiLetgo board photo, header and straps](https://github.com/pschatzmann/arduino-audio-tools/wiki/External-DAC#hiletgo-pcm5102-i2s-iis-lossless-digital-audio-dac-decoder)

## Wiring

| HiLetgo terminal | Carrier J2 contact | Connection |
|---|---|---|
| SCK | 16 or 20 | Ground for the DAC's internal PLL |
| BCK | 3 | GPIO37, I²S bit clock |
| DIN | 5 | GPIO39, serial data |
| LCK | 4 | GPIO38, left/right word clock |
| GND | 16 or 20 | Common ground, including the divider return |
| VIN | 19 | Fused slot-derived +5V_DB |

**Fit both sense resistors.** IDC19 (`+5V_DB`) feeds both M1 VIN and R1. Connect R1 (2.2 kΩ) from IDC19 to IDC6 and R2 (3.3 kΩ) from IDC6 to ground. IDC6 carries `VIN_SENSE` back to RP2350B GPIO40, a 3.3 V input. With 5 V on IDC19, expect about 3.0 V on IDC6 even if the DAC module is absent. With the divider disconnected the firmware keeps the audio pins high-impedance. Leave IDC17 (+3V3) open. The [wiring sheet](a2ext-mb.pdf) and [editable schematic](a2ext-mb.kicad_sch) show every connection.

## Rear jumper settings

**Check all four selectors before first power-up.** On the purple GY
board shown in the [HiLetgo manual](https://manuals.plus/asin/B07Q9K5MT8)
(section 4.2, figure 3), the jack is on the left and the six-pin header
on the right when viewed from the back. The upper row is 2, 1 and the
lower row is 4, 3. Identify each selector by its label.

| Selector | Signal | Bridge center pad to | Function |
|---|---|---|---|
| H1L | FLT | L | Normal latency |
| H2L | DEMP | L | De-emphasis off |
| H3L | XSMT | H | Unmuted |
| H4L | FMT | L | I²S |

With power disconnected, check continuity before soldering. Keep any
correct factory bridges. Connect the center pad to **one side only**.
Bridging H to L can short the module supply. H is the breakout's local
3.3 V rail. Use GND for L. Check the signal names and traces on other
board revisions before applying this numbering. SCK needs its own
connection to GND as shown above. [Board schematic](https://macsbug.wordpress.com/wp-content/uploads/2021/02/pcm5102a_dac_schematic.pdf)
and [PCM5102A pin functions, page 5](https://www.ti.com/lit/ds/symlink/pcm5102a.pdf)

Connect the jack to a line input or powered speakers with power off.
Use a headphone amplifier for passive headphones. The DAC specifies
a minimum load of 1 kΩ per channel. Leave the plug in place while testing.

### Supply capacitors

Connect C1 (47 µF electrolytic, rated at least 10 V) and C2 (100 nF
ceramic, marked 104) in parallel directly across M1 VIN and GND.
Connect C1's positive lead to VIN (`+5V_DB`) and its negative lead to
GND. Keep both capacitors off IDC6 (`VIN_SENSE`). Their independent
effect on startup noise remains unconfirmed.

## First power and stereo check

1. Assemble with power off. Locate pin 1 on carrier J2 and check ground, VIN and the divider for continuity before applying power.
2. Flash the [prototype firmware](../../fw/a2ext-mb/README.md) with USB BOOTSEL outside the host. Disconnect USB. USB-only power leaves IDC19 off.
3. For the standalone test, leave the card outside the Apple II. Hold the WeAct **KEY** button while applying current-limited 5 V to carrier slot contact 25, with return on 26. Release KEY after the LED lights. BOOTSEL is only for flashing.
4. Check VIN near 5 V and IDC6 near 3.0 V. Expect approximately 1.4112 MHz on BCK and 44.1 kHz on LCK. Listen at low volume for 440 Hz on the left and 880 Hz on the right. The tone mode leaves the Apple II data bus released.
5. Power off. For the slot test, install the carrier in a powered-off Apple II/II+ or IIe, leave USB disconnected, and start with KEY released. Use the [AppleSoft checkout](../../fw/a2ext-mb/checkout.bas) and the timing checks in the firmware guide.

During USB-only flashing outside the host, check that breakout VIN stays off.
To check the 10 ms restart delay, use the standalone tone setup in step 3.
Insert a switch between IDC19 and the junction feeding breakout VIN and R1.
Scope VIN sense and BCK while opening and closing the switch. Clock output
should resume only after VIN sense has been continuously high for at least 10 ms.

The [slot 4 checkout record](../../docs/VERIFICATION.md#mockingboard-prototype) covers the wired prototype and its jumper correction. Physical fit and audio
performance of this PCB remain unverified. Repeat cold-start playback and
speech checks on each assembly.
