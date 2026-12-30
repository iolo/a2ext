# a2ext-ssc AT-5

[KiCad project](a2ext-ssc.kicad_pro) · [Schematic PDF](a2ext-ssc.pdf) · [PCB](a2ext-ssc.kicad_pcb) · [BOM](BOM.csv) · [Assembly](previews/assembly-top.svg) · [Gerbers and drills](a2ext-ssc-gerbers.zip) · [Checks](validation/summary.json)

A 45 × 45 mm stacking daughterboard for the P3 carrier and a socketed ESP32-C3
SuperMini. The Apple sends AT commands directly through the existing
[SSC UART firmware](../../fw/a2ext-ssc/README.md). Stock ESP-AT handles
Wi-Fi. Apple software must issue the commands and handle replies.

**AT-5 prototype. Physical fit and Wi-Fi power tests are pending.** The
[P3 BOM](../a2ext-carrier/BOM.csv) specifies F2 at 100 mA hold on IDC19,
downstream of the shared 500 mA F1. A PTC hold rating does not guarantee
usable burst current or voltage. Espressif recommends a
[3.3 V supply capable of at least 500 mA](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/schematic-checklist.html)
at the chip. That is a supply design target, not a measured 5 V draw.
Before using an Apple, bench-test the actual fused carrier path with
the RP2350 running. Scope the module's 5 V and 3.3 V rails during startup,
association and sustained transmit. Check for resets and voltage droop as
the fuses warm. If the rails cannot hold, stop and review carrier power.
Keep both fuses intact.

[Top Gerber preview](previews/gerber-top.png) · [Bottom Gerber preview](previews/gerber-bottom.png)

## Assembly

Fit a 2×10 female socket J1 on the **underside**. Use a straight
unshrouded male header at [carrier J2](../a2ext-carrier/README.md#choose-j2).
Align the square pin 1 pads. The right-angle ribbon header cannot stack.

Fit two M2.5 spacers and matching fasteners through H1 and H2. The
2.7 mm non-plated holes are 37 mm apart, 10 mm right of J1 pin 1,
6 mm above and 31 mm below it respectively. Match spacer length to the
fully seated connector gap. Check clearance for the 23.665 mm overhang
past the carrier's right edge and the module in the adjacent slot.

Fit two 1×8 female socket strips on top. Use 2.54 mm pitch with 15.24 mm between socket rows. Check the
[SuperMini drawing, page 2](https://www.th3dstudio.com/wp-content/uploads/2024/05/ESP32-C3-SuperMini-datasheet.pdf#page=2)
against the actual board. With USB at the top and the antenna above
the edge cutout, the left row starts with 5V, GND, 3V3 and the right
row starts with 5, 6, 7. The square M1 pad is 5V.

With power off and M1 removed, check pin 1 orientation, continuity and isolation.

| IDC | P3 signal | SuperMini header |
|---|---|---|
| 1 | GPIO0 TX → | GPIO6 UART1 RX |
| 2 | GPIO1 RX ← | GPIO7 UART1 TX |
| 19 | +5V_DB | 5V |
| 20 | Ground | GND |

Leave IDC3–18 and M1 3V3 open. UART levels are 3.3 V.
[Espressif's default ESP-AT port](https://docs.espressif.com/projects/esp-at/en/latest/esp32c3/Get_Started/Hardware_connection.html)
uses UART1 at 115200 8N1. GPIO20/21 carry download and log traffic.

## Bench headers

Fit J2 (male) and J3 (female) on top. Both are straight 1×4 connectors
with 2.54 mm pitch and 6 mm between rows. They are wired in parallel.
With the board title upright, start at the **bottom square pad** and read
upward. TX and RX follow the P3 host labels.

| Pin | Silk | ESP32-C3 | USB-to-UART adapter for standalone testing |
|---|---|---|---|
| 1 | 5V | 5V | Leave disconnected when using SuperMini USB power |
| 2 | GND | GND | GND |
| 3 | TX | GPIO6 RX | TX (3.3 V logic) |
| 4 | RX | GPIO7 TX | RX (3.3 V logic) |

For a standalone test, unplug the daughterboard from the carrier first.
The SuperMini can stay socketed on the detached board. With both USB
cables unplugged, connect GND, TX and RX to either J2 or J3 as shown.
Insulate the adapter VCC lead. Power the SuperMini from its USB port
and connect the adapter to the PC.
Both 5V pins share the module supply and IDC19 without isolation. Use one
power source only. Disconnect the adapter and USB before stacking. A
second transmitter would drive the same line as the carrier.

## Existing AT-3 boards

The builder reported successful operation with barely visible RX/TX
indicators. AT-5 omits both LED branches and adds the two bench headers.
The mounting holes, J1 and M1 retain their AT-3 positions and pinouts. An assembled AT-3 can stay in service
as built. To disconnect the indicators, remove R1 and R2 with power off.
Leave both resistor positions open. No jumpers or firmware changes are needed.

## First command

1. Flash the carrier with the ordinary non-loopback SSC build off-host
   with the daughterboard detached. Use a stock ESP32-C3 ESP-AT image
   matching the SuperMini hardware and flash size.
2. Test the detached AT-5 using the [bench headers](#bench-headers).
   At 115200 8N1 with flow control disabled, send `AT` followed by CR
   and LF and expect `OK`. Unplug both USB cables and remove the adapter
   leads. After power qualification, stack the boards with power off,
   close carrier JP2 for UART0 and leave USB disconnected. Power up and
   wait for the C3 to boot.
3. From local Applesoft with the card in slot 2, run this short test.
   Control byte zero selects 115200 and eight data bits in this firmware.
   The test drains startup text, sends ASCII AT plus CR and LF, then
   prints reply bytes as decimal numbers.

```basic
10 D = 49320 : S = D + 1 : POKE D + 3,0
20 FOR I = 1 TO 100 : V = PEEK(S)
30 IF V = 8 OR V = 24 THEN X = PEEK(D)
40 NEXT I
50 FOR I = 1 TO 4 : READ X : POKE D,X : NEXT I
60 DATA 65,84,13,10
70 FOR I = 1 TO 500 : V = PEEK(S)
80 IF V = 8 OR V = 24 THEN PRINT PEEK(D);" ";
90 NEXT I : PRINT
```

Look for **79 75 13 10** (OK followed by CRLF), possibly after an echo.
This test has not yet been run on hardware.

## Regenerate and check

From the repository root with KiCad 10 installed, run the following.
The last command requires Gerbv and Pillow.

```sh
python3 tools/schematics.py ssc
/usr/bin/python3 tools/pcbs.py a2ext-ssc
python3 tools/check_schematics.py a2ext-ssc
/usr/bin/python3 tools/check_pcbs.py a2ext-ssc --export
kicad-cli sch export pdf -o hw/a2ext-ssc/a2ext-ssc.pdf hw/a2ext-ssc/a2ext-ssc.kicad_sch
python3 tools/render_pcbs.py --board a2ext-ssc
```
