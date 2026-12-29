# RP2350B resource and timing contract

Pin assignments originate in `hw/pinout.json`; run `python3 tools/pinout.py`
to check the generated firmware header. See the [build record](VERIFICATION.md#reproduce)
for SDK and toolchain versions.

## Resource allocation

| Function | PIO/base | State machines | Program words per block | DMA channels |
|---|---|---|---|---|
| Passive paired capture | PIO0 / 0 and PIO2 / 16 | SM0 in each | 3 of 32 | 4 (two alternating blocks per lane) |
| VGA (exclusive with DVI) | PIO1 / 16 | SM0-2 | 28 of 32 | 1 |
| DVI (exclusive with VGA) | PIO1 / 16 | SM0-2 | 2 shared words | 6 |
| Demo and video ROM responder | PIO0 / 0 and PIO2 / 16 | SM0 in each | 5 and 32 respectively | CPU FIFO service |
| Mockingboard slot | PIO0 / 0 and PIO2 / 16 | SM0 in each | 3 and 32 respectively | CPU FIFO service |
| Mockingboard audio | PIO1 / 16 | SM0 TX | 14 | 1 TX |
| Generic response/observer | PIO0 / 0 and PIO2 / 16 | SM0 in each | 27 | CPU FIFO service |
| Active delayed paired sample | Same two blocks | SM1 in each | 3 additional | CPU FIFO service |

The passive debugger uses paired capture DMA on core 1 with IRQ1. Both
video images use core 1 for slot replies and queue video events for core 0
to apply before rendering. Core 0 handles video DMA IRQ0, TinyUSB and deferred
callbacks. DVI has the largest DMA budget at six of the RP2350's 16 channels.
Claim channels through the SDK.

Set GPIO bases before adding programs. The SDK relocates the program's physical
`wait gpio 22` for base 16; pass physical pin numbers to the SDK configuration
helpers. PIO0 observes GPIO0-31 and PIO2 observes GPIO16-47. Only PIO2's response
SM owns the eight data outputs, GPIO26-33. The lower response SM has OUT count
zero and receives no TX requests, so KEY/LED and other observer pins are not
configured as PIO outputs. GPIO23 remains the KEY input. GPIO25 drives the LED.
The [JP2 circuit](../hw/a2ext-carrier/README.md#jp2-serial-selection)
shares GPIO25 during startup and requires no extra GPIO or PIO resources.

Video uses GPIO37-47 in PIO1's window; use 64-bit masks for high pins. DVI clock
GPIO44/45 shares a PWM slice. HSTX is not used. UART0 uses GPIO0/1 on the stock
U7-absent module; retained R14 does not select a populated memory device.

## Paired capture timing and capacity

Both capture SMs wait for PHI0 low then high and execute `in pins, 32` after
29 delay cycles. At nominal 126 MHz, the sample occurs approximately
238 ns after the observed rising edge, before accounting for synchronization
and clock phase. Both dividers and SMs start together using `pio_enable_sm_multi_mask_in_sync` (PIO2 and its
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

The main/aux shadow uses 128 KiB of RAM and 16 KiB of validity maps.
Both video ROMs use a 64 KiB event queue, a 16 KiB response table and
48 KiB of frame snapshots. They copy only the pages needed by the selected
mode. All targets follow the [clock policy](clock-policy.md) with no voltage override.

The passive debugger uses the 252 MHz system clock and the capture library's
divide-by-two setting for 126 MHz sampling. It adds an 8 KiB private
block copy and a 96 KiB history (8192 entries of 12 bytes) to the paired
DMA and shadow allocations. The program runs from SRAM.

Sources: bundled VGA/DVI references and the
[RP2350 SDK PIO documentation](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html).

## Mockingboard clocks

The single image uses a 252 MHz system clock with priority for core 1,
nominal 126 MHz bus PIO and 44.1 kHz stereo output. The earlier v18 audit
results apply to that build only. See the [firmware guide](../fw/a2ext-mb/README.md#firmware).

## Implemented clocks and scheduling

[Clock setup](../fw/a2ext-lib/include/a2ext_clock.h) precedes UART and capture.
The shared 252 MHz clock exceeds the rated 150 MHz. Operating margin is unmeasured.
PIO dividers are rounded to the nearest 1/256 of a system clock cycle.

| Output | System MHz | Divider | Calculated average |
|---|---:|---:|---:|
| Standard bus | 252 | 2 | 126 MHz |
| VGA RGB, two ticks per pixel | 252 | 5 | 25.2 MHz pixels |
| VGA sync, eight pixels per tick | 252 | 80 | 3.15 MHz |
| Mockingboard I²S, 256 ticks per frame | 252 | 5714/256 | 44,102.21 frames/s |
| DVI serializer | 252 | 1 | 252 MHz |
| DVI pixel clock (PWM) | 252 | 10 | 25.2 MHz |

VGA derives sync from the RGB divider to preserve the 16:1 ratio.
At 800 × 525 total pixels, both outputs run at a nominal 60 Hz.
Individual I²S PIO ticks vary by one system cycle.

Capture DMA uses high-priority channels and IRQ1 at highest priority on core 1.
Video DMA/IRQ0 and USB/event dispatch stay on core 0. Capture polling, statistics
and shadow-write hot paths reside in SRAM. Frame copies add 48 KiB to the initial
memory budget; renderers operate on these copies without blocking capture.
Video uses `a2ext_debug_report()` to skip a CDC1 status line when the
host is absent or the transmit buffer is full. Both ROMs report missed bus replies.
No video output is synchronized to optional slot-7 SYNC.

`tools/memory_report.py BUILD --size-tool /path/to/arm-none-eabi-size` checks
allocated SRAM sections and a separate DVI runtime-allocation allowance.
P3 default IIe release build with SDK 2.3.1 (bytes, including minimum heap and both stacks):

| Target | Allocated SRAM | Additional runtime allowance | Remaining of 520 KiB |
|---|---:|---:|---:|
| Passive debugger | 305,784 | 0 | 226,696 |
| USB slot ROM demo | 50,916 | 0 | 481,564 |
| VGA ROM | 352,768 | 0 | 179,712 |
| DVI ROM | 371,028 | 31,744 | 129,708 |
| Mockingboard | 78,376 | 0 | 454,104 |

The DVI allowance covers 30,720 bytes of TMDS data plus 1 KiB for queues and
allocation overhead; minimum heap already counted above makes this conservative.
Map sizes vary with toolchain/configuration. Stack high-water marks, worst-case
capture service time and live DMA/render throughput still require measurement.
