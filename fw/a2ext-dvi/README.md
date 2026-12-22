# DVI firmware

For the diskless Apple II setup menu, see the optional
[active DVI setup ROM](rom/README.md). This page covers passive `a2ext-dvi.uf2`.

Port of the bundled A2DVI-Firmware renderer and its libdvi serializer. Original
MIT notices remain in the source, LICENSE, and libdvi/LICENSE. Text, lores,
hires, mixed, page switching, 80-column, double-lores and double-hires paths
consume frame copies from the common main/aux shadow model.

PIO1 base 16 drives the three TMDS data pairs, PWM GPIO44/45 drives the clock,
and six DMA channels feed the serializer through DMA IRQ0 on core 0. Core 1
owns passive bus capture. Output is 640x480 at 60 Hz, with 560x384 Apple content
and 48-line top/bottom borders. Eight 3840-byte TMDS buffers are allocated;
there is no full RGB framebuffer. No SYNC input or EDID negotiation is needed.

252 MHz is experimental and above the RP2350's rated frequency. Firmware does
not raise core voltage. Build success is not evidence of physical stability,
monitor lock, or reliable capture under rendering load. Qualification requires
the carrier power gate, timing measurements and sustained host/monitor tests.

`A2EXT_APPLE_MODEL=IIE` (default) uses an enhanced US font and IIe banking;
`IIPLUS` uses II/II+ behavior. `A2EXT_VIDEO_TEST_PATTERN=ON` produces color bars
while capture continues. UART `?` reports capture status. Menus, Videx, Video7,
IIgs, buttons/LEDs, custom configuration registers and alternate video timings
from the reference are outside this port's supported interface.

Adaptations: high-GPIO 64-bit masks, PIO base 16, carrier pair polarity, normal
Pico SDK RAM sections instead of the upstream custom linker-copy scheme,
384-line content window, fixed configuration, common capture/shadow, and
finite-frame entry point. TMDS patterns retain the upstream color choices;
VGA and DVI artifact colors need not be numerically identical.

## Checking capture on the IIe

DVI samples both lanes 30 ticks after observing PHI0 high at 84 MHz
(about 357 ns). This later sample is experimental. A mismatch anywhere
in the shared pins still discards the block and restarts both lanes.

A gap clears shadow validity and switch knowledge. DVI keeps the last
observed bytes on screen and assumes the previous bank settings until
the host selects them again. This lets ordinary writes resume without
Reset. A missed write can leave stale pixels, and a missed bank switch
can misroute writes. Reinitialize banking and redraw to resynchronize.
The card cannot read back RAM that was written before capture started.

Send `?` over IDC UART (115200 8N1) at startup and after the following
Applesoft checks. Leave the text and graphics visible for at least 30
seconds each. Expect stable text and a white diagonal in mixed HGR.

```basic
TEXT:HOME:PRINT "DVI TEST"
HGR:HCOLOR=3:HPLOT 0,0 TO 279,159
```

Compare the replies. `overflow` counts all stream recoveries, including
the subset `mismatch` caused by inconsistent paired samples. `flags`
shows the active switch values and `known` marks observed switches.
`video_errors` counts missed scanlines independently of bus capture.
