# VGA firmware

For a diskless setup menu and AppleII-VGA configuration disk commands,
see the separate experimental [a2ext-vga-rom build](rom/README.md).

Port of the bundled rallepalaveev AppleII-VGA renderer (MIT, see LICENSE).
Uses shared passive capture/shadow on core 1 and frame snapshots/rendering on
core 0. PIO1 base 16 generates RGB333 and sync; DMA IRQ0 feeds eight scanline
buffers. Capture uses paired PIO0/PIO2 and DMA IRQ1. No full RGB framebuffer is allocated.

Default output is 640x480 at 60 Hz, centered 560x384 Apple content. Supports
40-column text, lores, hires, mixed mode and page selection; IIe adds 80-column,
alternate charset, double lores and double hires. Defaults to enhanced US IIe
font; `A2EXT_APPLE_MODEL=IIPLUS` selects II/II+ font and bank behavior. Videx,
Video7 control extensions and PAL color emulation are not enabled.

Core 0 queues the VSYNC wait and top border before copying the selected
display pages. A 40-column frame reads 1 KiB of main RAM. Mixed double
hires reads up to 18 KiB across both banks. Unknown bytes still render as zero.

`A2EXT_VIDEO_TEST_PATTERN=ON` renders the upstream test chart while capture
continues and skips the RAM snapshot. Core 1 consumes validated blocks of
1,024 cycles. GPIO25 lights for half a second after each detected stream loss
while frames are running. UART `?` reports cumulative losses and known switches.

At startup and observed reset, IIe video assumes 80STORE and RAMWRT are
off and IOUDIS on until their respective switches are observed. This lets
$C05E/$C05F select double graphics before any observed $C07E write.
An explicit $C07F write disables that behavior. These assumptions do not
set UART `known` bits. Starting capture mid-program with auxiliary writes
enabled can misroute writes until the switches are set again. A capture loss
discards these assumptions and requires switch initialization and a redraw.

Inverse @ characters or black graphics can mean unknown bytes. On a IIe at
a main-memory Applesoft prompt, try `POKE 49152,0:POKE 49156,0:POKE 49236,0:TEXT:HOME:PRINT "VGA OK"`
to select main-memory writes and page 1, then redraw. See the
[bench guide](../../docs/HARDWARE-VALIDATION.md) for full initialization.
[Apple IIe bench results](../../docs/VERIFICATION.md#apple-iie-vga-bench-results)
cover text, graphics and rapid page flipping. Physical timing, DAC levels
and sustained capture throughput remain unqualified.

Port changes: GPIO37-47 mapping/base 16, RGB channel bit reversal at DMA
submission (including precomputed hires patterns), valid OUT count for nine
pins, 8 mA DAC drive, shared shadow snapshots and finite frame entry point.

## Standalone VGA check

From a configured build tree, run `cmake --build build --target a2ext-vga-check`.
The separate `a2ext-vga-check.uf2` always draws the chart. It uses the same
PIO and DMA path, skips capture and snapshots, and has no UART or USB console.
On the stock P3, power off and remove the card from the Apple II before USB
flashing. Disconnect USB before reinstalling. Never hot-plug the daughterboard.

Before applying power, isolate the daughterboard from the carrier and cable.
Check the bottom socket orientation and measure through to the actual DE-15
contacts. Use resistance mode for the series resistors.

| Path | Expected resistance | Expected running signal |
| --- | --- | --- |
| J1 16 and 20 to J2 10 | Near zero | Ground |
| J1 12 via R10 to J2 13 | 47 Ω | HSYNC, 31.5 kHz, low for 3.81 µs |
| J1 13 via R11 to J2 14 | 47 Ω | VSYNC, 60 Hz, low for 63.5 µs |

GPIO25 starts high and toggles every 30 submitted frames (about twice per
second). A steady blink indicates queue progress. It cannot verify pin routing.
If the display reports no signal, compare sync at both ends of R10 and R11
relative to ground. If the monitor locks but stays black, check J2 pins 1/2/3
for RGB activity (nominal peak 0.69 V with a 75 Ω monitor load).
