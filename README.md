# a2ext

Apple II extension-card prototype built around the **WeAct Studio RP2350B Core
Board V1.0**, with interchangeable VGA, DVI and Mockingboard daughterboards. It captures the
full 16-bit address bus, shares a main/auxiliary RAM shadow between firmware
backends, and provides UART and a USB stdio slot-ROM demo.

**Status: implemented schematic and firmware prototypes; hardware acceptance is
open.** Software tests and all four schematic ERC checks pass. [Apple IIe bench tests](docs/VERIFICATION.md#apple-iie-vga-bench-results) confirm VGA output and the setup menu.
The [DVI retest](docs/VERIFICATION.md#dvi-bench-retest) also passed. Power sequencing, bus timing and sustained capture throughput remain open.
DVI, the VGA setup ROM and the active demo use experimental 252 MHz clocking, above the RP2350
rating. Two-layer through-hole prototype PCB layouts (PCB-P3-STOCK) and Gerber/drill packages are available;
assembled-board qualification remains open.

## Deliverables

| Component | Files |
|---|---|
| Carrier with direct Apple II bus connections | [KiCad project, PDF, BOM and assembly notes](hw/a2ext-carrier/) |
| RGB333 VGA daughterboard | [KiCad project, PDF, BOM and DAC calculations](hw/a2ext-vga/) |
| DVI over HDMI connector | [KiCad project, PDF, BOM and wiring](hw/a2ext-dvi/) |
| Mockingboard with HiLetgo PCM5102A | [Breakout wiring and jumper settings](hw/a2ext-mb/README.md#rear-jumper-settings) and [prototype firmware](fw/a2ext-mb/README.md) |
| Common capture, API and shadow library | [a2ext-lib](fw/a2ext-lib/README.md) |
| Passive live debugger | [a2ext-debug](fw/a2ext-debug/README.md) and [serial CLI](tools/a2ext_debug.py) |
| USB and slot ROM demo | [a2ext-demo](fw/a2ext-demo/README.md) |
| AppleII-VGA renderer port | [a2ext-vga](fw/a2ext-vga/README.md) |
| Optional VGA setup ROM and configuration disk interface | [a2ext-vga-rom](fw/a2ext-vga/rom/README.md) |
| A2DVI renderer/libdvi port | [a2ext-dvi](fw/a2ext-dvi/README.md) |
| Optional native 6502 DVI setup menu | [a2ext-dvi-rom](fw/a2ext-dvi/rom/README.md) |

The carrier uses the **99.695 x 78.74 mm compact prototyping-card envelope**;
the two video daughterboards are 45 x 45 mm. The Mockingboard prototype is hand-wired. Download the
[carrier Gerbers](hw/a2ext-carrier/a2ext-carrier-gerbers.zip),
[VGA Gerbers](hw/a2ext-vga/a2ext-vga-gerbers.zip), and
[DVI Gerbers](hw/a2ext-dvi/a2ext-dvi-gerbers.zip). Editable boards, layer previews,
and validation reports are alongside each schematic. Read the
[fabrication and assembly notes](hw/PCB-FABRICATION.md) for finishes, connector
selection, socket orientation, and remaining physical tests.

[PRD](PRD.md), [implementation plan](PLAN.md), and [progress record](PROGRESS.md)
describe the scope and per-step commits. [GPIO/IDC assignments](hw/pinout.json)
are the shared hardware/firmware pin contract.

## Build and verify

Use Pico SDK 2.2.0 or newer, picotool 2.3.1, ARM GCC/newlib and CMake. The demo requires
ca65, ld65, Python 3 and the SDK TinyUSB submodule. See [firmware build instructions](fw/README.md) for dependency
revisions, configuration options and flashing. The debugger CLI and serial replay
tests require pyserial.

```sh
cmake -S . -B build/local -DPICO_SDK_PATH=/path/to/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/path/to/arm-toolchain -DCMAKE_BUILD_TYPE=Release
cmake --build build/local -j4
python3 tools/smoke.py
python3 tools/smoke.py --erc --firmware-from build/local
```

Builds produce `a2ext-demo`, `a2ext-debug`, `a2ext-vga` and `a2ext-dvi` ELF/UF2/map files, plus `a2ext-mb` under the build folder’s `fw/a2ext-mb/` directory.
The demo always enables USB stdio and slot ROM emulation. Video targets render host shadow memory at nominal
640x480/60 Hz. `A2EXT_APPLE_MODEL=IIPLUS` selects II/II+ behavior;
`A2EXT_VIDEO_TEST_PATTERN=ON` selects video test patterns.

For a standalone monitor chart, build `a2ext-vga-check`. For diskless setup,
build the optional [VGA ROM](fw/a2ext-vga/rom/README.md) or
[DVI ROM](fw/a2ext-dvi/rom/README.md) with the corresponding font submodule.
Check the slot bytes and expansion probe before running `PR#7` for slot 7.
The default VGA and DVI images remain passive.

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

P3 reserves GPIO23 for KEY input and GPIO25 for LED output, exposed on IDC
14/15. Apple II data uses GPIO26-33; video uses GPIO37-47. Firmware samples
PIO0 and PIO2 together and checks the paired captures. Use P3 firmware and
boards together; no old-pinout compatibility mode is provided.

For normal use, the Apple II slot supplies the card through F1/D1 into the
module's **5V (H1.2)** input, named VSYS. The bus is directly connected, with
no power-off isolation. Keep USB disconnected while the card is installed.
For flashing, turn off the host, remove the card, hold BOOTSEL and connect USB;
USB powers the stock module. Copy the UF2, then unplug USB before reinstalling.
No slot-power fixture is needed to flash. Do not hot-plug the card.

Use direct daughterboard mating first. HDMI +5 V comes from the fused slot
branch, so USB-only flashing does not power that rail. See the
[hobby bring-up checks](docs/HARDWARE-VALIDATION.md) for first use. See the
[slot 7 bench report](docs/VERIFICATION.md) for the tested setup.

UART0 is 115200 8N1, 3.3 V, on IDC pins 1 (TX) and 2 (RX), with ground on 16/20.
Send `?` for video diagnostics. Missing slot-7 SYNC does not gate video.
Capture begins before renderer initialization, but it cannot reconstruct earlier
RAM writes. IIe video assumes 80STORE and RAMWRT off at startup and observed
RESET until the host selects those switches. RESET preserves observed RAM.
After capture loss, initialize the switches and redraw. The bench guide gives
a repeatable IIe initialization sequence. Active response limitations, including
late replies and reset races, are documented in the library and demo guides.

## Compatibility scope

| Host/output | Implemented software | Validation |
|---|---|---|
| Apple II / II+ | 40-column normal/inverse/flashing text, lores, hires, mixed, pages 1/2 | Host replay and builds; physical not run |
| Apple IIe | Above plus main/aux banking, 80-column, alternate charset, double lores/hires, 80STORE and IOUDIS | [VGA bench results](docs/VERIFICATION.md#apple-iie-vga-bench-results) confirm native 40/80-column text, rapid flipping between HGR pages 1 and 2, mixed HGR, double lores and double hires |
| VGA | RGB333, 640x480/60, 126 MHz system clock | Stable monitor output reported on IIe. DAC levels remain unverified |
| VGA setup ROM | Optional active slot ROM, 252 MHz system clock | [Menu confirmed on IIe in slots 1 and 7](docs/VERIFICATION.md#apple-iie-vga-setup-rom-v2) and [repeat saves confirmed with v3](docs/VERIFICATION.md#apple-iie-vga-setup-rom-v3) |
| DVI | TMDS via PIO1/PWM, 640x480/60, experimental 252 MHz | [User confirmed working output](docs/VERIFICATION.md#dvi-bench-retest) with the revised IIe build. Signal margins and sustained operation remain unverified |
| DVI setup ROM | Optional active slot ROM, 252 MHz system clock | 6502 replay in slots 1–7. Hardware test pending |
| Active demo | Slot registers/ROM, C800 ownership, USB CDC, UART, IRQ/NMI | IIe slot 7 cold start, ROM and UART confirmed by user. Timing and interrupts unverified |
| Mockingboard | Two VIAs, two AYs, SSI-263 model, stereo I²S to PCM5102A | [252 MHz check v18 passed Quick Audit and Full Soak](docs/VERIFICATION.md#mockingboard-prototype). Current 252 MHz build (overclocked) plays audio with corrected jumpers. Full audit pending |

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
