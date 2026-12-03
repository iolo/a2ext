# Hobby prototype bring-up

**Physical results: NOT RUN.** No assembled card, Apple II or monitor is
available in this workspace. Record observations in `hardware-results.csv`.
The steps below are practical first-use/debugging guidance, not a product
certification program or a prerequisite for downloading/building the project.

## Assemble and flash

1. Use a stock WeAct V1.0 module with U6 flash fitted and U7 absent. Leave
   R16/R19/R14/U2 and all other factory parts intact. Solder only the custom
   boards' through-hole components and headers/sockets.
2. With power off, check diode band/pad 1, module/socket orientation, supply
   shorts, ground continuity and IDC pin 1. Leave JP1 open for normal use.
3. Keep the card outside the host. Hold BOOTSEL, attach USB, release BOOTSEL,
   and copy the passive-demo UF2. USB supplies power; no fixture is needed.
4. Press KEY: the demo should light the user LED while it is held. KEY must
   not connect to D5 or any other Apple II bus signal. Check UART diagnostics
   with a 3.3 V adapter if available.
5. Unplug USB, insert the card into the powered-off Apple II, then power on.
   Do not hot-plug or attach USB while installed. For a video test outside
   the host, use 5 V/GND at slot pins 25/26 with USB disconnected; USB alone
   does not power HDMI +5 V. See [power checks](../hw/a2ext-carrier/POWER-VALIDATION.md).

Record the module/board revision, host model/slot, firmware build, monitor and
any unexpected resets or heating. A DMM is useful for supply checks. The module
regulator and actual load are not characterized by the software tests.

## Passive capture and video

Start with passive diagnostics. UART0 is 115200 8N1 on IDC1/2; `?` reports
capture status. Press KEY during capture and verify that the Apple II keeps
running. Load a video test-pattern build to check connector/color/sync wiring,
then the normal VGA or DVI image. Both outputs default to 640x480/60 Hz.
DVI uses experimental 252 MHz clocking; record monitor lock or sparkles/resets
rather than assuming success from a clean build.

Capture cannot recover RAM written before startup or before a lost stream.
RESET preserves observed RAM and reacquires switch state. On IIe, explicitly
initialize video/bank switches at a main-memory Applesoft prompt, then redraw:

```basic
POKE 49152,0:POKE 49154,0:POKE 49156,0:POKE 49160,0
POKE 49164,0:POKE 49166,0:POKE 49278,0:POKE 49247,0
POKE 49236,0:POKE 49238,0:POKE 49234,0:TEXT:HOME
```

This changes display/banking state; use it between applications. For II/II+
use the IIPLUS build and `TEXT:HOME`. Check text, lores/hires, mixed mode, page
switching, and IIe 80-column/double modes with different main/aux content.
Verify that reset and induced capture loss recover after setup/redraw. Missing
optional slot-7 SYNC must not stop either video backend.

## Optional active demo

Enable `A2EXT_DEMO_ACTIVE=ON` only when ready to experiment with slot responses.
It runs from SRAM at 252 MHz. Exercise ROM/register reads, writes, C800 ownership
and CFFF release; verify that unrelated slots and ordinary RAM keep working.
UART ESC asserts IRQ and Ctrl-N asserts NMI; register offset 1 releases them.
Install suitable host interrupt handlers before using those commands.

The PIO checks tags and releases data at the end of the cycle, but a final-
enable race can extend up to four internal cycles after observed falling PHI0,
plus synchronization/propagation. Reset can race an already queued reply, and
callbacks are not acknowledged by the 6502. Avoid debugging pauses while the
card drives a live bus. These are documented limitations of this experimental
feature, not claims of validated bus timing.

## Useful measurements when equipment is available

- Scope slot/3.3 V ramps, brownouts and bus loading; direct bus inputs need
  powered IOVDD and the card has no power-off isolation.
- Compare both captured PIO windows against a controlled bus trace, including
  walking data through GPIO31/32, reads/writes, reset and sustained traffic.
- Delay consumption to provoke overflow: both streams must restart, the epoch
  must advance and old shadow validity must be cleared.
- Probe active read setup/release and stale/reset/overflow cases. Investigate
  contention before continuing active experiments on a host.
- Check VGA full white (~0.686 V ideal into 75 ohms), sync, and channel order;
  inspect DVI clock/polarity/+5 V and sustained monitor behavior.
- Run capture with video and UART traffic for an extended period; record
  overflow/drop/error counters and practical clock/temperature stability.

The existing worksheet offers places to record these observations. Leave
unperformed tests NOT_RUN; do not substitute host replay or ERC for measurements.
