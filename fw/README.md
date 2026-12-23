# Firmware build and flashing

Five default targets share `a2ext-lib`, covering the USB slot ROM demo,
[passive debugger](a2ext-debug/README.md), VGA,
DVI and the [Mockingboard I²S prototype](a2ext-mb/README.md).
See [verification](../docs/VERIFICATION.md)
and the open [physical gate](../docs/HARDWARE-VALIDATION.md).

## Dependencies

- Pico SDK **2.2.0 or newer**. The reference build uses 2.2.0 at commit `a1438dff1d38bd9c65dbd693f0e5db4b9ae91779`.
- picotool 2.3.1 for UF2 generation; the verified binary hash is in `dependencies.json`.
- CMake >=3.20, Make or Ninja, ARM GCC/newlib. Validation used GCC 14.2.1.
- ca65/ld65 and the SDK TinyUSB submodule for the demo, Python 3 for ROM embedding and checks.
- Host C11 compiler/pthreads and Python 3 with pyserial (POSIX pseudo-terminal) for tests; KiCad CLI 10 for schematic checks.

Use the dependency revisions and verified tool versions
in [dependencies.json](dependencies.json) for reproduction. PIO assembly
uses the matching SDK tool. Supply an installed picotool CMake package via
`-Dpicotool_DIR=/path/to/picotool`; otherwise the SDK may download/build its
matching tool. UART0 belongs to the a2ext library. Only the demo enables USB stdio.
The default builds are self-contained. Mockingboard uses a local copy of the
core. Its [upstream change log](a2ext-mb/UPSTREAM.md) explains how to compare
the optional `ref/a2picoMb` and `ref/mb-audit` checkouts.

For either optional setup ROM, install
ca65/ld65 and Python 3. Before configuring CMake, initialize the font
submodule with `git submodule update --init ref/AppleII-VGA` for VGA or
`git submodule update --init ref/A2DVI-Firmware` for DVI.

```sh
cmake -S . -B build/local -DPICO_SDK_PATH=/path/to/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/path/to/arm-toolchain \
  -Dpicotool_DIR=/path/to/picotool -DCMAKE_BUILD_TYPE=Release
cmake --build build/local -j4
```

Build each optional image separately from the repository root.

```sh
cmake --build build/local --target a2ext-vga-check -j4
cmake --build build/local --target a2ext-vga-rom -j4
cmake --build build/local --target a2ext-dvi-rom -j4
```

The check image displays a standalone chart without bus capture. The
[VGA](a2ext-vga/rom/README.md) and [DVI](a2ext-dvi/rom/README.md)
setup ROMs respond to slot reads and provide diskless menus. All three
optional UF2 files appear at the build root.

Run at repository root. The toolchain directory contains `bin/arm-none-eabi-gcc`
and its newlib installation. If the compiler is already on PATH, the explicit
toolchain argument can be omitted. Choose a fresh build directory when changing
SDK/toolchain paths. The demo, debug, VGA and DVI targets write ELF, UF2 and map files
at the build root. The Mockingboard target writes its files under `fw/a2ext-mb/`
in the build directory.

For this workspace's restored toolchain, the verified configuration is:

```sh
cmake -S . -B build/resumed -DPICO_SDK_PATH=/home/iolo/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/home/iolo/workspace/retro/a2ext/.cache/arm-toolchain/usr \
  -Dpicotool_DIR=/home/iolo/pico-sdk/picotool -DCMAKE_BUILD_TYPE=Release
cmake --build build/resumed -j4
```

## Configuration

| CMake option | Default | Meaning |
|---|---|---|
| `A2EXT_APPLE_MODEL` | `IIE` | `IIE` or `IIPLUS` (also original Apple II); selects banking/font behavior |
| `A2EXT_VIDEO_TEST_PATTERN` | `OFF` | VGA test chart / DVI color bars while passive capture continues |

Passive VGA uses 126 MHz. The optional [VGA setup ROM](a2ext-vga/rom/README.md) uses 252 MHz. The demo runs from SRAM at 252 MHz. DVI uses 252 MHz to serialize 25.2 MHz pixels;
this exceeds the RP2350 rating and remains unqualified. Firmware does not alter
core voltage. Both video outputs default to 640x480/60 Hz with centered Apple
content. Models are selected explicitly, not auto-detected. See each target's
README for supported features and limitations.

The P3 board definition targets RP2350B/ARM and 16 MiB firmware flash on an
unmodified WeAct V1.0 module with U7 absent. GPIO23 is KEY input; GPIO25 is LED
output. SPI/I2C defaults are omitted because they overlap bus signals. Use this
project's definition for its pin map. `tools/pinout.py` validates the generated
header against `hw/pinout.json`. Old board/firmware combinations are unsupported.

The workspace SDK at `/home/iolo/pico-sdk` may change independently. For the P3
verification, the pinned 2.2.0 checkout is `.cache/pico-sdk-2.2.0` and the build
folder is `build/stock`. Initialize TinyUSB for the demo with
`git -C "$PICO_SDK_PATH" submodule update --init lib/tinyusb`.
CMake warns and skips the demo if its tools or TinyUSB are missing.
The other targets remain available. The full verification matrix requires
the demo dependencies. The chip's boot ROM provides BOOTSEL flashing independently.

## Verification

```sh
python3 tools/smoke.py
python3 tools/smoke.py --erc --firmware-from build/local
python3 tools/memory_report.py build/local --size-tool /path/to/arm-none-eabi-size
```

The matrix uses fresh build directories and saves logs. Both Apple models
include the standalone chart and, when fonts are present, the setup ROM.
Install `py65` to execute the menu tests in the matrix. It also exercises the
actual renderers on desktop traces, with PPM output under `build/replay`. Tests
never flash the module. UF2 generation is not evidence of hardware operation.

## Flashing procedure

1. Turn off the Apple II and remove the card. Leave the module components intact.
2. Hold BOOTSEL while connecting an ordinary USB cable to the module, then release
   BOOTSEL. USB supplies power through the stock on-module U2; no fixture is needed.
3. Copy the selected `.uf2` to the RP2350 boot drive.
4. Disconnect USB before inserting the card in the powered-off Apple II. Keep USB
   disconnected during installed operation, then turn on the host.

USB-only flashing does not power HDMI +5V_DB, which comes from the slot branch.
For an off-host video test, disconnect USB and supply 5 V/GND at slot pins 25/26.
Use the [demo USB console](a2ext-demo/README.md) off-host. Installed diagnostics use IDC 1/2 at 3.3 V, 115200 8N1.
To recover an unsuitable firmware image, repeat the off-host BOOTSEL procedure.
Apple /RES does not reset the RP2350; module RUN does.
