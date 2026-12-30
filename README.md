# a2ext

Apple II extension-card prototype built around the **WeAct Studio RP2350B Core
Board V1.0**, with interchangeable VGA, DVI, Mockingboard and SSC Wi-Fi daughterboards. It captures the
full 16-bit address bus, shares a main/auxiliary RAM shadow between firmware
backends, and provides diagnostics on USB CDC1.

**Prototype status.** All firmware images share an
[experimental 252 MHz clock](docs/clock-policy.md). Software tests and all
five schematic ERC checks pass. The [IIe startup tests](docs/VERIFICATION.md#clock-qualified-iie-images)
covered VGA and DVI display updates and slot ROMs, plus Mockingboard
register access and mb-audit. [Unified diagnostics](docs/VERIFICATION.md#slot-7-uart-retest)
previously passed a two-way UART test with concurrent tracing on an Apple IIe in slot 7.
The optional [Super Serial Card](fw/a2ext-ssc/README.md) runs on the bare
carrier. Slot 2 tests on an enhanced IIe include 32 KiB loopback and UART
transfers, plus [ADTPro disk imaging and serial bootstrapping](docs/VERIFICATION.md#ssc-adtpro-compatibility).
Power sequencing, bus timing and sustained operation remain open.

## Deliverables

| Component | Files |
|---|---|
| Carrier with direct Apple II bus connections | [KiCad project, PDF, BOM and assembly notes](hw/a2ext-carrier/) |
| RGB333 VGA daughterboard | [KiCad project, PDF, BOM and DAC calculations](hw/a2ext-vga/) |
| DVI over HDMI connector | [KiCad project, PDF, BOM and wiring](hw/a2ext-dvi/) |
| Mockingboard with HiLetgo PCM5102A | [PCB, wiring and jumper settings](hw/a2ext-mb/README.md) and [prototype firmware](fw/a2ext-mb/README.md) |
| Common capture, API and shadow library | [a2ext-lib](fw/a2ext-lib/README.md) |
| Bus capture, slot ROM and text exchange | [a2ext-diag](fw/a2ext-diag/README.md) and [serial CLI](tools/a2ext_debug.py) |
| Optional polling Super Serial Card, bare carrier | [a2ext-ssc](fw/a2ext-ssc/README.md) and [PC transfer tool](tools/ssc_check.py) |
| Optional SSC Wi-Fi adapter, power testing pending | [ESP32-C3 SuperMini with stock ESP-AT](hw/a2ext-ssc/README.md) |
| VGA renderer, slot ROM and configuration disk interface | [a2ext-vga-rom](fw/a2ext-vga/rom/README.md) |
| DVI renderer and native 6502 setup menu | [a2ext-dvi-rom](fw/a2ext-dvi/rom/README.md) |

The carrier uses the **94.695 x 74.74 mm P3 compact outline**;
all four daughterboards are 45 x 45 mm. The Mockingboard PCB connects to a
separate DAC by six short wires. Order the boards individually using the
[carrier Gerbers](hw/a2ext-carrier/a2ext-carrier-gerbers.zip),
[VGA Gerbers](hw/a2ext-vga/a2ext-vga-gerbers.zip),
[DVI Gerbers](hw/a2ext-dvi/a2ext-dvi-gerbers.zip),
[Mockingboard Gerbers](hw/a2ext-mb/a2ext-mb-gerbers.zip), and
[SSC AT-5 Gerbers](hw/a2ext-ssc/a2ext-ssc-gerbers.zip). The
[V-score panel](hw/a2ext-panel/README.md) excludes SSC.

Editable boards, layer previews,
and validation reports are alongside each schematic. Read the
[fabrication and assembly notes](hw/PCB-FABRICATION.md) for finishes, connector
selection, socket orientation, and remaining physical tests.

[PRD](PRD.md), [implementation plan](PLAN.md), and [progress record](PROGRESS.md)
describe the scope and per-step commits. [GPIO/IDC assignments](hw/pinout.json)
are the shared hardware/firmware pin contract.

## Build and verify

Use Pico SDK 2.2.0 or newer, picotool 2.3.1, ARM GCC/newlib and CMake. All ROMs require
ca65, ld65 and Python 3. All builds require the SDK TinyUSB submodule. See [firmware build instructions](fw/README.md) for dependency
revisions, configuration options and flashing. The debugger CLI and serial replay
tests require pyserial.

```sh
git submodule update --init ref/AppleII-VGA ref/A2DVI-Firmware
cmake -S . -B build -DPICO_SDK_PATH=/path/to/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/path/to/arm-toolchain -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
python3 tools/smoke.py
python3 tools/smoke.py --erc --firmware-from build
```

Use `build/` for all firmware images. The default build produces `a2ext-diag`, `a2ext-vga-rom`,
`a2ext-dvi-rom` and `a2ext-mb` at the build root.
CMake skips targets whose dependencies are missing. Both video images
actively respond to slot reads and include diskless setup. Check the slot
bytes and expansion probe before entering the menu. [Diagnostics](fw/a2ext-diag/README.md) start with
passive capture. Use `rom on` to enable the slot ROM while tracing. No KEY
press or restart is needed.

Both video outputs target 640×480 at 60 Hz. Use `A2EXT_APPLE_MODEL=IIPLUS`
for II/II+ video. The same diagnostic UF2 works across both builds and
identifies the host from [boot text](fw/a2ext-diag/README.md#automatic-model-detection).

The [verification record](docs/VERIFICATION.md) separates host replay, clean
builds and ERC from unperformed physical tests. Renderer replay writes images
to `build/replay`. [Resource accounting](docs/resources.md) covers PIO, DMA,
clocking, scheduling and SRAM; no full output framebuffer is allocated.

## Hardware preparation and first use

Use a **stock WeAct V1.0 primary-flash-only module**: U6 is the firmware
flash, and the optional U7 memory footprint must be empty. Leave R16, R19,
R14, U2 and all other factory-fitted components intact. There is no module
rework or SMD soldering. Solder the through-hole carrier/daughterboard parts,
then plug the module into two correctly oriented 2x15 sockets. See the
[carrier assembly notes](hw/a2ext-carrier/README.md).

P3 reserves GPIO23 for KEY input and GPIO25 for the status LED on IDC
14/15. The [P3-JP2 carrier](hw/a2ext-carrier/README.md#jp2-serial-selection)
selects application data on CDC0 (open) or UART0 (closed) at module startup.
Both USB ports enumerate in either position. CDC1 always carries debug.
Use `-DA2EXT_JP2=OFF` on unpatched P3 boards to force UART0 for data.
See the [JP2 tests](docs/JP2-TESTS.md). Apple II data uses GPIO26-33; video uses GPIO37-47. Firmware samples
PIO0 and PIO2 together and checks the paired captures. Use P3 firmware and
boards together; no old-pinout compatibility mode is provided.

For normal use, the Apple II slot supplies the card through F1/D1 into the
module's **5V (H1.2)** input, named VSYS. The bus is directly connected, with
no power-off isolation. Keep USB disconnected while the card is installed.
For flashing, turn off the host, remove the card, hold BOOTSEL and connect USB;
USB powers the stock module. Copy the UF2, then unplug USB before reinstalling.
No slot-power fixture is needed to flash. Do not hot-plug the card.

Choose a [right-angle ribbon header or straight stacking header](hw/a2ext-carrier/README.md#choose-j2) before soldering J2.
For [SSC AT-5](hw/a2ext-ssc/README.md), fit a straight header at carrier J2
and close carrier JP2. Leave the [SSC bench headers](hw/a2ext-ssc/README.md#bench-headers)
disconnected when stacked. Verify the 100 mA F2 branch under Wi-Fi load
before installation. Remove the
daughterboard before flashing the carrier. HDMI +5 V comes from the fused slot
branch, so USB-only flashing does not power that rail. See the
[hobby bring-up checks](docs/HARDWARE-VALIDATION.md) for first use. See the
[slot 7 bench report](docs/VERIFICATION.md) for the tested setup.

UART0 defaults to 115200 8N1, 3.3 V, on IDC pins 1 (TX) and 2 (RX), with ground on 16/20.
The [SSC control register](fw/a2ext-ssc/README.md#adtpro-bootstrap) can change the UART rate.
Send `?` on CDC1 off-host for video diagnostics. Missing slot-7 SYNC does not gate video.
The video ROMs queue display writes and switch accesses. They cannot
reconstruct earlier RAM writes. IIe video assumes 80STORE and RAMWRT off
and IOUDIS on at startup and reset. RESET preserves observed RAM.
If the LED lights or blinks, stop executing slot code and follow the bring-up guide.
The [bring-up guide](docs/HARDWARE-VALIDATION.md#video-and-slot-roms)
covers read-only checks and redraw.

## Compatibility scope

| Host/output | Implemented software | Validation |
|---|---|---|
| Apple II / II+ | 40-column normal/inverse/flashing text, lores, hires, mixed, pages 1/2 | Host replay and builds; physical not run |
| Apple IIe | Above plus main/aux banking, 80-column, alternate charset, double lores/hires, 80STORE and IOUDIS | [VGA bench results](docs/VERIFICATION.md#apple-iie-vga-bench-results) confirm native 40/80-column text, rapid flipping between HGR pages 1 and 2, mixed HGR, double lores and double hires |
| Diagnostics | Universal UF2, automatic model detection, tracing and optional terminal ROM | [IIe slot 7](docs/VERIFICATION.md#slot-7-uart-retest) confirmed both directions with zero missed ROM or register reads |
| VGA ROM | RGB333, 640×480/60, active slot ROM | [Menu confirmed on IIe in slots 1 and 7](docs/VERIFICATION.md#apple-iie-vga-setup-rom-v2) and [repeat saves confirmed with v3](docs/VERIFICATION.md#apple-iie-vga-setup-rom-v3). Slot 4 retest pending |
| DVI ROM | TMDS via PIO1/PWM, 640×480/60, active slot ROM | 6502 replay in slots 1–7. Hardware test pending. The [earlier monitor test](docs/VERIFICATION.md#dvi-bench-retest) used retired passive firmware |
| Mockingboard | Two VIAs, two AYs, SSI-263 model, stereo I²S to PCM5102A | [252 MHz check v18 passed Quick Audit and Full Soak](docs/VERIFICATION.md#mockingboard-prototype). The previous 252 MHz build played clean audio with corrected jumpers. [Intermittent 6522 checks at 200 MHz](docs/VERIFICATION.md#200-mhz-regression-testing) |

US enhanced IIe and US II/II+ fonts are bundled. Unenhanced IIe-specific font,
PAL color emulation, Videx/Video7 interfaces, IIc/IIgs, language-card/RamWorks
shadowing, HDMI audio, CEC and EDID negotiation are outside the validated scope.
The two video renderers retain their upstream artifact-color palettes.

## Upstream work

This project adapts [a2pico](https://github.com/oliverschmidt/a2pico),
[AppleII-VGA](https://github.com/markadev/AppleII-VGA) through the
[rallepalaveev fork](https://github.com/rallepalaveev/AppleII-VGA), and
[A2DVI-Firmware](https://github.com/ThorstenBr/A2DVI-Firmware), including libdvi.
Original MIT notices are retained alongside the ports. See
[attribution and revisions](docs/ATTRIBUTION.md). The setup ROMs use fonts from the AppleII-VGA and A2DVI-Firmware submodules.
