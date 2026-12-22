# HiLetgo PCM5102A wired prototype

Use the six-pin HiLetgo breakout with its onboard stereo line jack and a P3 carrier with the stock WeAct module. The prototype uses short point-to-point wires or a through-hole prototyping board. Connect by the printed signal names. Other PCM5102A boards use different headers. [HiLetgo board photo, header and straps](https://github.com/pschatzmann/arduino-audio-tools/wiki/External-DAC#hiletgo-pcm5102-i2s-iis-lossless-digital-audio-dac-decoder)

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

Use the breakout's factory straps first. The expected logic levels are FLT low, DEMP low, XSMT high and FMT low. If the clocks are present but the jack is silent, check XSMT and FMT against the module's own ground and regulated 3.3 V. HiLetgo board variants can have different H/L markings. The onboard jack feeds a line input or powered speakers. [Breakout notes](https://github.com/pschatzmann/arduino-audio-tools/wiki/External-DAC#hiletgo-pcm5102-i2s-iis-lossless-digital-audio-dac-decoder) · [PCM5102A clocking and output specifications](https://www.ti.com/lit/ds/symlink/pcm5102a.pdf)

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

The [slot 4 checkout record](../../docs/VERIFICATION.md#mockingboard-prototype) covers the diagnostic builds. Analog separation and the cause of intermittent speech noise remain open. This revision supplies a wiring schematic and a breakout prototype. Board dimensions and connector clearances for a future fabricated daughterboard need measurements of the actual module.
