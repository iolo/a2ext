# RP2350B resource and timing contract

Pin assignments originate in `hw/pinout.json`; run `python3 tools/pinout.py`
to check the generated firmware header. Use Pico SDK 2.2.0 (commit
`a1438dff1d38bd9c65dbd693f0e5db4b9ae91779`) for the initial implementation.

## Resource allocation

| Function | PIO/base | State machines | Program words per block | DMA channels |
|---|---|---|---|---|
| Passive paired capture | PIO0 / 0 and PIO2 / 16 | SM0 in each | 3 of 32 | 4 (two alternating blocks per lane) |
| VGA (exclusive with DVI) | PIO1 / 16 | SM0-2 | 28 of 32 | 1 |
| DVI (exclusive with VGA) | PIO1 / 16 | SM0-2 | 2 shared words | 6 |
| Demo and video ROM responder | PIO0 / 0 and PIO2 / 16 | SM0 in each | 5 and 32 respectively | CPU FIFO service |
| Mockingboard slot | PIO0 / 0 and PIO2 / 16 | SM0 in each | 3 and 32 respectively | CPU FIFO service |
| Mockingboard audio | PIO1 / 16 | SM0 TX, optional SM1 RX | 14 TX plus 9 for diagnostics | 1 TX, plus 1 RX for v25/v26 |
| Generic response/observer | PIO0 / 0 and PIO2 / 16 | SM0 in each | 27 | CPU FIFO service |
| Active delayed paired sample | Same two blocks | SM1 in each | 3 additional | CPU FIFO service |

Passive and active bus modes are mutually exclusive. PIO1 is independent of
both; the largest DMA budget is 10 of the RP2350's 16 channels (capture plus
DVI). Claim channels through the SDK. Video uses DMA IRQ0 on core 0; capture
uses DMA IRQ1 on core 1. Renderer work, UART and deferred callbacks run on
core 0; passive capture and shadow updates run on core 1. The VGA and DVI setup ROMs
use core 1 for slot replies and queue video events for core 0 to apply
before rendering. Neither uses paired capture DMA.

Set GPIO bases before adding programs. The SDK relocates the program's physical
`wait gpio 22` for base 16; pass physical pin numbers to the SDK configuration
helpers. PIO0 observes GPIO0-31 and PIO2 observes GPIO16-47. Only PIO2's response
SM owns the eight data outputs, GPIO26-33. The lower response SM has OUT count
zero and receives no TX requests, so KEY/LED and other observer pins are not
configured as PIO outputs. GPIO23 remains KEY input and GPIO25 LED output.

Video uses GPIO37-47 in PIO1's window; use 64-bit masks for high pins. DVI clock
GPIO44/45 shares a PWM slice. HSTX is not used. UART0 uses GPIO0/1 on the stock
U7-absent module; retained R14 does not select a populated memory device.

## Paired capture timing and capacity

Both capture SMs wait for PHI0 low then high and execute `in pins, 32` after
29 delay cycles. With a 126 MHz SM clock, the sample remains approximately
254 ns after the external edge, including input synchronization. DVI uses
84 MHz instead, placing the sample 357 ns after the observed rising edge,
before accounting for synchronization and clock phase. Both dividers
and SMs start together using `pio_enable_sm_multi_mask_in_sync` (PIO2 and its
next block PIO0). Recovery stops and resets both lanes, clears FIFOs and DMA
state, then restarts them together. Keep input synchronizers enabled.

The low word is GPIO0-31; the high word is GPIO16-47. Decode address from low
bits 2-17, RWB/selects from 18-21, /RES from 24, and data from high bits 10-17.
Compare low bits 16-31 with high bits 0-15 before publishing a cycle. KEY and
LED occur in this overlap but are excluded from bus decoding. The overlap is
a consistency check, not a unique cycle tag: equal static bus values can repeat.
Alignment comes from synchronized hardware sampling and treating every FIFO
stall/drop as loss of BOTH streams, never silently dropping one lane's word.

Four DMA channels fill two 1024-word blocks per lane (16 KiB). A block becomes
readable only when both lanes finish; duplicate, skipped or overwritten block
completion is a fault. At 1.1 million cycles/s, capture writes 8.8 MB/s and each
block spans about 0.93 ms. Each joined RX FIFO holds eight samples (~7.3 us).
DMA chains without CPU rearm gaps. Overlap mismatch, either RXSTALL or unread
buffer reuse advances the epoch, discards both streams and invalidates shadow
knowledge. Read-cycle data remains observational, not a guaranteed CPU value.

The demo and both video ROMs run the address observer on PIO0 and the only output driver on
PIO2. At 126 MHz PIO clock, relative to observing rising PHI0, the address
is sampled at tick 1. Core 1 submits a candidate with an 18-bit tag and
expected control levels. PIO2 samples /RES at tick 26 and selects, PHI0 and
R/W at tick 31. At tick 34 it takes one candidate without waiting. Only an
exact match with PHI0 still high can drive at tick 39. Both PIO blocks
sample at tick 45. The PIO2 report contains nine tag bits, sampled control
levels, a drive bit and late data. Core 1 checks the tag, address, R/W
and relevant overlapping pins. The PIO releases at the falling edge plus
synchronizer and instruction latency. A drive report cannot prove setup
or hold time at the CPU.

The generic responder runs the same 27-word tagged observer/response program on both
blocks plus the 3-word delayed capture, fitting 30/32 words per block. Early
24-bit tags and the full overlap must match across lanes. Only the upper
SM gets replies; the lower SM observes. CPU service combines early address and
data, then paired delayed write samples. Either lane's FIFO loss or mismatched
early/late address stops responses. Existing selected-read/C800 policy and
stale-tag rejection remain. Final-enable/reset races and unacknowledged callback
side effects still need bench observation; this is an experimental hobby feature.

## Memory and clocks

Reserve 128 KiB shadow RAM, 16 KiB validity maps, 16 KiB capture blocks and up to
32 KiB video/TMDS buffers. Passive video adds an 8 KiB block copy. Frame snapshots reserve
48 KiB, with both backends copying only the pages needed for the selected mode. Do not allocate a
full 640x480 RGB framebuffer. Keep the two capture lanes at the same rate. DVI, the VGA ROM and the active
demo retain experimental above-rated clocking with no voltage override.

The passive debugger uses the SDK system clock and the capture library's
fractional divider for nominal 126 MHz sampling. It adds an 8 KiB private
block copy and a 96 KiB history (8192 entries of 12 bytes) to the paired
DMA and shadow allocations. The program runs from SRAM.

Sources: bundled VGA/DVI references and the
[RP2350 SDK PIO documentation](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html).

## Mockingboard clocks

The standard image uses 150 MHz. All diagnostic images use 252 MHz
and give the slot core bus priority. Both target a 126 MHz bus PIO
clock and 44.1 kHz stereo output. Only the diagnostic firmware was
tested with mb-audit on hardware. See the [build comparison](../fw/a2ext-mb/README.md#choosing-an-image).

## Implemented clocks and scheduling

Both backends use a 25.2 MHz pixel clock, 800 pixels/line and 525 lines/frame:
31.5 kHz horizontal and exactly 60 Hz nominal vertical. Passive VGA uses a 126 MHz system and capture
clock. Both setup ROMs run at 252 MHz with 126 MHz bus PIO. RGB PIO runs at 50.4 MHz and sync PIO at 3.15 MHz. DVI system
and serializer run at 252 MHz, PWM divides by 10, and passive DVI capture divides by 3.
All clock changes happen before UART/capture initialization. No voltage override
is used. DVI, both setup ROMs and the demo exceed the rated 150 MHz; their actual
operating margin is unmeasured. PLL lock/build success is not qualification.

Capture DMA uses high-priority channels and IRQ1 at highest priority on core 1.
Video DMA/IRQ0 and UART/event dispatch stay on core 0. Capture polling, statistics
and shadow-write hot paths reside in SRAM. Frame copies add 48 KiB to the initial
memory budget; renderers operate on these copies without blocking capture.
UART status output sends at most 16 immediately writable bytes per frame, so a
slow UART cannot stall the renderer. The DVI status includes missed scanlines.
No video output is synchronized to optional slot-7 SYNC.

`tools/memory_report.py BUILD --size-tool /path/to/arm-none-eabi-size` checks
allocated SRAM sections and a separate DVI runtime-allocation allowance.
P3 default IIe release build with SDK 2.3.1 (bytes, including minimum heap and both stacks):

| Target | Allocated SRAM | Additional runtime allowance | Remaining of 520 KiB |
|---|---:|---:|---:|
| Passive debugger | 304,844 | 0 | 227,636 |
| USB slot ROM demo | 50,852 | 0 | 481,628 |
| Passive VGA | 248,968 | 0 | 283,512 |
| VGA chart | 15,904 | 0 | 516,576 |
| VGA setup ROM | 352,344 | 0 | 180,136 |
| Passive DVI | 273,012 | 31,744 | 227,724 |
| DVI setup ROM | 370,980 | 31,744 | 129,756 |
| Mockingboard standard | 71,164 | 0 | 461,316 |
| Mockingboard check v26 | 302,660 | 0 | 229,820 |

The DVI allowance covers 30,720 bytes of TMDS data plus 1 KiB for queues and
allocation overhead; minimum heap already counted above makes this conservative.
Map sizes vary with toolchain/configuration. Stack high-water marks, worst-case
capture service time and live DMA/render throughput still require measurement.
