# DVI firmware

Send `?` on [CDC1](../../docs/JP2-TESTS.md) with either JP2 setting.
Expect `serial=cdc1`. Both data paths stay idle. Test USB off-host.
Installed debug queries require a separately power-qualified setup.

Build [a2ext-dvi-rom](rom/README.md) for video and the native 6502 menu.
The slot responder is active in every DVI build.

Port of the bundled A2DVI-Firmware renderer and its libdvi serializer. Original
MIT notices remain in the source, LICENSE, and libdvi/LICENSE. Text, lores,
hires, mixed, page switching, 80-column, double-lores and double-hires paths
consume frame copies from the common main/aux shadow model.

PIO1 base 16 drives the three TMDS data pairs, PWM GPIO44/45 drives the clock,
and six DMA channels feed the serializer through DMA IRQ0 on core 0. Core 1
serves slot reads and queues video events for core 0. Output is 640x480 at 60 Hz, with 560x384 Apple content
and 48-line top/bottom borders. Eight 3840-byte TMDS buffers are allocated;
there is no full RGB framebuffer. No SYNC input or EDID negotiation is needed.

252 MHz is experimental and above the RP2350's rated frequency. Firmware does
not raise core voltage. Build success is not evidence of physical stability,
monitor lock, or reliable capture under rendering load. Qualification requires
the carrier power gate, timing measurements and sustained host/monitor tests.

`A2EXT_APPLE_MODEL=IIE` (default) uses an enhanced US font and IIe banking;
`IIPLUS` uses II/II+ behavior.
See the [setup guide](rom/README.md) for settings and CDC1 diagnostics.

## Checking capture on the IIe

The responder samples writes at tick 45 of the 126 MHz bus clock. It
cannot reconstruct writes made before startup. Check the slot ROM and
expansion pages before entering the setup menu.

Send `?` on CDC1 at startup and after the following
Applesoft checks. Leave the text and graphics visible for at least 30
seconds each. Expect stable text and a white diagonal in mixed HGR.

```basic
TEXT:HOME:PRINT "DVI TEST"
HGR:HCOLOR=3:HPLOT 0,0 TO 279,159
```

Check for `bus=running` and `missed=0`. If the LED lights or blinks,
record the CDC1 report if available and stop executing slot code.
