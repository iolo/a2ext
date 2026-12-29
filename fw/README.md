# Firmware build and flashing

Four default targets share `a2ext-lib`, covering [diagnostics](a2ext-diag/README.md)
(bus capture and optional slot ROM), [VGA ROM](a2ext-vga/rom/README.md),
[DVI ROM](a2ext-dvi/rom/README.md) and the [Mockingboard I²S prototype](a2ext-mb/README.md).
[a2ext-ssc](a2ext-ssc/README.md) is an optional fifth target for a bare carrier with a local SSC ROM.
See [verification](../docs/VERIFICATION.md)
and [hardware checks](../docs/HARDWARE-VALIDATION.md).

## Dependencies

- Pico SDK **2.2.0 or newer**. The original P3 reference used 2.2.0. The latest [build checks](../docs/VERIFICATION.md#reproduce) used 2.3.1.
- picotool 2.3.1 for UF2 generation; the verified binary hash is in `dependencies.json`.
- CMake >=3.20, Make or Ninja, ARM GCC/newlib. Validation used GCC 14.2.1.
- ca65, ld65 and Python 3 for the three slot ROMs. All builds need the SDK TinyUSB submodule.
- Host C11 compiler/pthreads and Python 3 with pyserial (POSIX pseudo-terminal) for tests; KiCad CLI 10 for schematic checks.

Use the dependency revisions and verified tool versions
in [dependencies.json](dependencies.json) for reproduction. PIO assembly
uses the matching SDK tool. Supply an installed picotool CMake package via
`-Dpicotool_DIR=/path/to/picotool`; otherwise the SDK may download/build its
matching tool. UART0 belongs to the a2ext library. The library drives TinyUSB directly with USB stdio disabled.
Mockingboard uses a local copy of the core. Its [upstream change log](a2ext-mb/UPSTREAM.md) explains how to compare
the optional `ref/a2picoMb` and `ref/mb-audit` checkouts.

Initialize both font submodules before configuring CMake for the four default targets.
Default builds also need `git -C "$PICO_SDK_PATH" submodule update --init lib/tinyusb`
in a fresh SDK checkout.

```sh
git submodule update --init ref/AppleII-VGA ref/A2DVI-Firmware
cmake -S . -B build -DPICO_SDK_PATH=/path/to/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/path/to/arm-toolchain \
  -Dpicotool_DIR=/path/to/picotool -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

Both video builds include the 6502 setup menu. CMake skips a video target
if the ROM tools or its font submodule are missing. To build one image,
use `cmake --build build --target a2ext-vga-rom` or substitute
`a2ext-dvi-rom`. Check the slot bytes before executing ROM code.

Run at repository root. The toolchain directory contains `bin/arm-none-eabi-gcc`
and its newlib installation. If the compiler is already on PATH, the explicit
toolchain argument can be omitted. Choose a fresh build directory when changing
SDK/toolchain paths. All firmware targets write ELF, UF2 and map files
directly to the build root.

## Configuration

| CMake option | Default | Meaning |
|---|---|---|
| `A2EXT_JP2` | `ON` | Sample the serial jumper. Use `OFF` for forced UART0 data on unpatched P3 carriers |
| `A2EXT_APPLE_MODEL` | `IIE` | `IIE` or `IIPLUS` (also original Apple II); selects VGA/DVI banking and fonts |
| `A2EXT_SSC_ROM` | empty | Path to local 341-0065-A.bin. Enables [a2ext-ssc](a2ext-ssc/README.md#build) |
| `A2EXT_SSC_LOOPBACK` | `OFF` | Echo SSC bytes internally instead of forwarding to the selected port |

The [clock policy](../docs/clock-policy.md) sets 252 MHz for all targets.
This exceeds the RP2350 rating and awaits qualification. Firmware does not alter
core voltage. Both video outputs default to 640x480/60 Hz with centered Apple
content. Diagnostics use one universal UF2 with boot banner detection. See each target's
README for supported features and limitations.

The P3 board definition targets RP2350B/ARM and 16 MiB firmware flash on an
unmodified WeAct V1.0 module with U7 absent. GPIO23 is KEY input; GPIO25 is LED
output. All applications sample the [JP2 serial jumper](../hw/a2ext-carrier/README.md#jp2-serial-selection)
at startup in default builds. JP2 selects CDC0 (open) or UART0 (closed) for
application data. Only standard SSC enables data. Every build exposes both
native CDC ports, including builds with JP2 sampling disabled. CDC1 is debug.
Follow the [per-image test procedure](../docs/JP2-TESTS.md).
SPI/I2C defaults are omitted because they overlap bus signals. Use this
project's definition for its pin map. `tools/pinout.py` validates the generated
header against `hw/pinout.json`. Old board/firmware combinations are unsupported.

Missing ROM tools skip a2ext-diag. The full verification run needs
the diagnostics dependencies and both font submodules.

## Verification

```sh
python3 tools/smoke.py
python3 tools/smoke.py --erc --firmware-from build
python3 tools/memory_report.py build --size-tool /path/to/arm-none-eabi-size
```

The matrix builds both Apple models in temporary directories and keeps
only the build logs under `build/verification/`. Each video ROM requires
its corresponding font submodule.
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
Use the [diagnostic USB console](a2ext-diag/README.md) off-host. IDC 1/2 carry application data only.
To recover an unsuitable firmware image, repeat the off-host BOOTSEL procedure.
Apple /RES does not reset the RP2350; module RUN does.
