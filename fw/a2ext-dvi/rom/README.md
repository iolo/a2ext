# A2EXT DVI setup ROM

The Apple II runs a native 6502 menu from the slot's expansion ROM. No
disk, DOS or Applesoft program space is required. The RP2350 serves the
ROM bytes, renders the display and stores settings. The regular
`a2ext-dvi.uf2` is still passive and contains no menu.

The [original A2DVI utility](https://github.com/ThorstenBr/A2DVI-Firmware/tree/master/configutil)
forwards keystrokes to a menu on the card. Here the Apple II draws the
menu directly on text page 1, so it also appears on composite. The ROM
shares the [VGA bootstrap and responder](../../a2ext-vga/rom/README.md)
and uses A2DVI's unlock sequence, fonts and palettes. The original disk's
key forwarding and custom font uploader are unsupported.

## Build

Use the [firmware prerequisites](../../README.md), ca65, ld65, Python 3
and the A2DVI-Firmware font submodule.

```sh
git submodule update --init ref/A2DVI-Firmware
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DA2EXT_APPLE_MODEL=IIE
cmake --build build --target a2ext-dvi-rom -j4
```

Use `IIPLUS` for the II/II+. The output `build/a2ext-dvi-rom.uf2` embeds
the 4096-byte `build/fw/a2ext-dvi/rom/dvi-IIE.rom` or `dvi-IIPLUS.rom`.
The ROM file indexes $C000–$CFFF. Slot pages $C100–$C7FF contain the
entry and probe for each slot. The menu occupies the checksummed region
$C800–$CDFF. The image ignores the passive video test pattern option.

## First run in slot 7

This experimental 252 MHz build actively drives selected bus reads.
It needs a separate hardware test even if passive DVI works.

1. Power down, remove the carrier, flash the ROM-enabled UF2 using
   BOOTSEL, then disconnect USB before reinstalling the carrier.
2. At a 40-column main-memory prompt enter `CALL -151`. Check the slot
   page in the Monitor, one line at a time.

   ```text
   CFFF
   C700.C707
   C7A0.C7A7
   CFFF
   ```

   Expect `08 78 D8 48 8A 48 98 48` and `08 78 D8 20 5D C7 20 AF`.
   For slot 1 substitute C1 for C7 throughout. Use an externally visible
   slot. IIe slot 3 normally maps internal firmware.
3. Stop if bytes differ or the user LED lights. A steady LED indicates
   missed reads and blinking indicates a stopped responder. Otherwise
   enter `C7A0G` to verify the expansion pages as data. Proceed only on
   `C8 OK` with no LED warning. The additive checksum can miss errors.
4. Enter `C700G` in the Monitor or `PR#7` from BASIC. The menu uses
   40-column text page 1 and returns to standard screen output. It
   overwrites $02F8–$02FC for the exit stub and leaves DOS and 80-column
   output hooks disconnected. Run it between applications.

Send `?` over the 3.3 V IDC UART at 115200 8N1. Expect `DVI ROM v1`,
`bus=running`, increasing slot and expansion read counts during the
probe and `missed=0`. A drive report cannot prove the CPU sampled the
byte correctly. Restore the passive image if the probe fails.

## Controls

| Keys | Effect |
| --- | --- |
| 1 / 2 | Enable / disable scanlines |
| M / C | Monochrome / color graphics |
| 3 / 4 / 5 | White / green / amber for full text and monochrome graphics |
| 6 / 7 / 8 | Default / original / improved lores and double-hires palette |
| F then 0–F | Select a built-in font. Unassigned digits restore US |
| V / P | View all 256 characters / lores bars. Press a key to return |
| I | Credits |
| D / L | Restore defaults / reload last save |
| Q / Escape | Exit with live changes until reload or power-off |
| S then Y | Save, verify and exit. Any other confirmation key cancels |

Try **4** then **V**, return with Space, and press **C**, **8**, **P**
to compare the palette. Test **S Y** only after the probe and previews
work. Reenter the menu, change a setting and use **L** to check reload.
Check persistence again after power cycling. The image may briefly blank
during a save.

## Implementation

Core 1 uses the tagged 126 MHz PIO responder and queues video events for
core 0. Core 0 services DVI DMA from SRAM during flash operations. The
settings records use a separate magic and four sectors at $FF8000–$FFBFFF
on the 16 MiB module, below the VGA area. Each includes a 2 KiB font and
a checksum. Saves skip the current record and unrelated occupied sectors.

Writes require /DEVSEL at $C080 + 16 × slot. Write decimal 11 then 22
to offset +15 with no intervening register write to unlock. Write 0 to lock. Reset locks the registers.
The menu uses +0 for scanlines (1 on, 2 off), +1 for phosphor (0–2),
+6 for monochrome (bit 7) and +7 for palette (0–2). Offset +4 selects
defaults (0), reload (1), save (2) or a font ($10–$1F). Read +5 for save
status (0 idle, $80 busy, 1 verified, 2 no space, 3 verify failed,
4 command lost). On error the menu waits for a key and stays open.

With py65 installed, run the linked 6502 program in all seven simulated slots.

```sh
python3 tests/test_vga_rom.py build/fw/a2ext-dvi/rom/dvi-IIE.rom --dvi
```
