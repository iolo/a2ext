# Firmware clock decision

**Use 252 MHz for every A2Ext image, including diagnostics and both video ROMs.**
Keep the SDK default core voltage. This experimental clock exceeds the
[RP2350 rating of 150 MHz](https://www.raspberrypi.com/products/rp2350/).
Hardware qualification remains open.

[Shared clock setup](../fw/a2ext-lib/include/a2ext_clock.h) runs before UART
and bus initialization. Both video images use the 126 MHz slot responder.
The passive debugger also samples at 126 MHz.
See [divider calculations](resources.md#implemented-clocks-and-scheduling).

## Rationale

The platform should support a slot ROM on every daughterboard. One clock
keeps bus timing consistent across both video backends and the demo.
The ROM path has 33 PIO ticks between address capture and FIFO pull. At
252 MHz this gives 66 CPU cycles, up from about 52 at 200 MHz, including
FIFO access and memory delays.

Both video outputs target 640×480 at 60 Hz. Including blanking gives
800 × 525 × 60 = 25.2 million pixels per second. The DVI serializer sends
ten bits per pixel per lane at one bit per system cycle. Its 252 MHz clock
also gives integer dividers for the bus, VGA RGB and VGA sync. Mockingboard
I²S retains a fractional divider.

We tried [A2Pico's 200 MHz setting](../ref/a2pico/demo/main.c).
[Bench results](VERIFICATION.md#200-mhz-regression-testing) included missed
demo reads, intermittent 6522 checks and inconsistent VGA ROM startup.
The evidence does not isolate CPU latency, PIO timing or another cause.
The previous 252 MHz successes apply to specific builds and hosts.
[Diagnostics passed on IIe slot 7](VERIFICATION.md#slot-7-uart-retest)
after responder changes at 252 MHz. The slot 4 VGA ROM comparison remains open.

## Regression checks

Build each target and run the host tests. On hardware, check debug capture
losses, repeated slot and expansion ROM byte comparisons, zero missed replies,
VGA sync and setup saves, DVI output and the Mockingboard cold start, Quick
Audit, music, speech and Full Soak. Record the image and host with each result.
Earlier passes apply to the tested binaries only. Measure complete card current
at the slot separately from processor current.
