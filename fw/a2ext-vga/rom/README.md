# A2EXT VGA setup ROM

This optional firmware combines the VGA renderer with a native 6502 port of
[AppleII-VGA STARTUP.bas](../../../ref/AppleII-VGA/config-disk/STARTUP.bas)
by Mark Aikens and David Kuder (see [MIT license](../LICENSE)). It starts
without a disk or Applesoft program storage. It also accepts the original
disk's configuration writes. Videx terminal emulation is unavailable. The
II+ Videx lowercase options are fonts only.

## Build and first run

Use the [firmware prerequisites](../../README.md), ca65, ld65, Python 3
and the checked-out `ref/AppleII-VGA` font submodule. From the repository root

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DA2EXT_APPLE_MODEL=IIE
cmake --build build --target a2ext-vga-rom -j4
```

Use `IIPLUS` for II/II+. The optional target ignores the passive video test
pattern option. Core 1 runs the demo's tagged PIO responder with precomputed
ROM replies and queues video events. Core 0 updates the shadow in order
before each frame and renders VGA. The system clock is **252 MHz**
(experimental overclock), with a 126 MHz responder clock and 25.2 MHz pixel
clock. This image actively drives selected reads. The [v2 menu passed on an
Apple IIe in slots 1 and 7](../../../docs/VERIFICATION.md#apple-iie-vga-setup-rom-v2).
[Repeat saves passed with v3](../../../docs/VERIFICATION.md#apple-iie-vga-setup-rom-v3).
Bus timing during saves remains unverified. The normal `a2ext-vga`
image remains passive at 126 MHz.

1. Power down, remove the carrier, and flash `build/a2ext-vga-rom.uf2`
   with BOOTSEL. Disconnect USB before reinstalling.
2. With external slot ROM visible, check the bytes below in the Monitor
   (`CALL -151` from BASIC). Example for slot 7, one command per line.

   ```text
   CFFF
   C700.C707
   C7A0.C7A7
   CFFF
   ```

   Expect `08 78 D8 48 8A 48 98 48` then `08 78 D8 20 5D C7 20 AF`.
   For slot 1 use C100 and C1A0 and expect C1 in place of C7.
   A steady user LED means at least one selected response was missed.
   Blinking means the bus responder stopped on a fault. If the bytes differ
   or the LED signals a problem, avoid executing the ROM and restore the
   passive image. Otherwise run `C7A0G` in the Monitor. It should print
   `C8 OK` after reading the shared pages as data. Stop on `C8 FAIL`,
   a halt, or any LED warning. The checksum cannot detect all errors.

   For diagnostics, send `?` via IDC UART (115200 8N1, 3.3 V). Compare
   `bus`, `slot`, `expansion`, `missed`, and the first missed address
   before and after the probe. A reported drive is not proof of CPU sampling.

3. From a main-memory 40-column prompt run `PR#7`, or use `C700G` from the
   Monitor. Substitute the real slot number 1–7. IIe slot 3 normally maps
   internal firmware. Use an externally visible slot such as 7.
4. Try **1** and **2** for scanlines, **3–5** for foreground and **9**
   to apply the tint to text. **F** takes one hex font digit, **V** shows
   the character set and **P** shows lores bars. Both previews write to Apple
   II screen memory and appear on composite and VGA. **T** shows triangles
   on VGA while composite keeps the text menu. Compare the diagonal edges
   with **H** (SMOOTH, emulated artifact color) and **R** (SHARP, RGB).
   Press another key to return. The card
   draws into its own snapshot so the Apple II's HGR memory stays intact.
   To compare the same HGR picture on both monitors, exit setup and draw it
   from Applesoft or run the original configuration disk's smoothing test.
5. **D** restores defaults, **L** reloads saved settings, **Q** or Escape
   leaves current changes active in RAM. **S** then **Y** saves and exits
   after verification. A failed save or timeout returns to the menu after a
   keypress. Check persistence after power cycling.

## Mapping and side effects

Each 256-byte slot page includes a bootstrap and a Monitor probe. Entry saves registers,
flags, $06–$0C and $07F8, sets MSLOT, reads $CFFF, and reselects its own
ROM by fetching the next instruction at $Cn60. Before running the menu,
it verifies the first opcode and the additive checksum of $C800–$CDFF
against $CnF0. The IIe menu occupies $C800–$CDE8.
It polls the keyboard and writes screen RAM directly with interrupts masked.
No Monitor output call can switch away the expansion ROM during the menu.
After restoring the saved state, five bytes at $02F8–$02FC in the Monitor
input buffer execute BIT $CFFF, PLP, RTS. Fetching the final instructions
from RAM prevents another $Cnxx fetch from reclaiming the shared area.

The utility takes over text page 1, uses 40-column main memory and leaves
the standard screen output vector at $FDF0. Use between applications.
Neither DOS nor an incoming 80-column output hook is restored.

## Configuration protocol

The slot base is $C080 + 16 × slot. Writes require the card's /DEVSEL.
The original utility also writes $C021 and $C02A directly.

| Offset | Operation |
| --- | --- |
| +0 | 1 scanlines on, 2 off. Videx bits ignored |
| +1 | Foreground 1/2/3, background $10/$20/$30, text tint $40 always or $80 mono only |
| +2, +3 | Set character index, then write successive font bytes with wrap |
| +4 | 0 defaults, 1 load, 2 save, $10–$1F built-in font |
| +5 | Read save status, $80 pending, 1 verified, 2 no space, 3 verify failed, 4 command lost, 0 idle |
| +6, +7 | Bit 7 controls monochrome and HGR smoothing, aliases for $C021 and $C02A |
| +8 | Local triangle preview on/off |

Core 0 consumes queued writes between frames. A save can briefly interrupt
video. On the stock 16 MiB module, v3 first tries the v2 settings sectors
at $FFE000 and $FFF000, then $FFD000 and $FFC000. It skips the current
record and sectors occupied by unknown data or another model. Startup
selects the newest valid checksummed record, including its 2 KiB font.
Downgrading to v2 can load older settings because v2 only sees the first pair.

If a save fails, note the message and press any key to return.

- **NO SAVE SPACE** means no safe alternate sector was available. The
  current save is preserved. Avoid erasing the module to troubleshoot.
- **VERIFY FAILED** means flash readback differed from the requested data.
- **COMMAND LOST** means the command queue overflowed. Press **L** to
  reload the last save before reapplying changes.
- **SAVE TIMEOUT** means no final status arrived before the menu stopped
  polling. Check UART `?` for the latest `save` value.

To test repeat saves, turn scanlines on with **1**, save with **S Y**,
reopen setup and save again with **2 S Y**. Reopen setup, press **1**
then **L** and check that scanlines turn off again.

The original disk sends save directly and cannot check the new status byte.
These records are specific to a2ext. Do not use this layout on smaller flash.

## Software verification

`python3 tools/smoke.py` checks register selection, command effects, glyph
address wrapping, simulated flash corruption and the shared tagged PIO.
With py65 installed, run the linked menu for all seven simulated slots

```sh
python3 tests/test_vga_rom.py build/fw/a2ext-vga/rom/vga-IIE.rom
```

Replace IIE with IIPLUS for the corresponding build. This test starts at
the slot entry point and checks expansion ownership, key sequences, previews,
save acknowledgements and return. It does not emulate DOS, the motherboard
ROM, RP2350 timing or physical flash.
