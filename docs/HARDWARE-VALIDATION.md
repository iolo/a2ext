# Hobby prototype bring-up

The earlier [slot 7 UART retest](VERIFICATION.md#slot-7-uart-retest) covers the
unified terminal and tracing on an Apple IIe. The electrical and sustained
operation checks in `hardware-results.csv` remain open.
The steps below are practical first-use/debugging guidance, not a product
certification program or a prerequisite for downloading/building the project.

## Assemble and flash

1. Use a stock WeAct V1.0 module with U6 flash fitted and U7 absent. Leave
   R16/R19/R14/U2 and all other factory parts intact. Solder only the custom
   boards' through-hole components and headers/sockets.
2. With power off, check diode band/pad 1, module/socket orientation, supply
   shorts, ground continuity and IDC pin 1. Leave JP1 open for normal use.
3. Keep the card outside the host. Hold BOOTSEL, attach USB, release BOOTSEL,
   and copy `a2ext-diag.uf2`. USB supplies power; no fixture is needed.
4. Open CDC1 with DTR and press Ctrl-T. Check `"rom":"off"` in the reply.
5. Repeat the [dual CDC checks](JP2-TESTS.md) for both JP2 positions.
   Unplug USB before installing in the powered-off Apple II. The new
   diagnostics have no IDC console. Live status and trace tests in the host
   require separate USB power qualification. In that setup, check passive
   capture and host model on CDC1 with Ctrl-T after a cold start.
   Do not hot-plug or attach USB while installed. For a video test outside
   the host, use 5 V/GND at slot pins 25/26 with USB disconnected; USB alone
   does not power HDMI +5 V. See [power checks](../hw/a2ext-carrier/POWER-VALIDATION.md).

Record the module/board revision, host model/slot, firmware build, monitor and
any unexpected resets or heating. A DMM is useful for supply checks. The module
regulator and actual load are not characterized by the software tests.

## Video and slot ROMs

Follow the [VGA](../fw/a2ext-vga/rom/README.md) or
[DVI](../fw/a2ext-dvi/rom/README.md) read-only checks before executing
slot code. Send `?` on CDC1 only with a power-qualified setup. Check for `bus=running` and
`missed=0`. Stop on a steady or blinking LED. Both targets drive selected reads.
Record monitor lock, sparkles and unexpected resets
at 640×480/60 Hz with the experimental 252 MHz system clock.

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
Verify reset and redraw. A stopped responder requires a restart. Missing
optional slot-7 SYNC must not stop either video backend.

## Diagnostic slot ROM

Use [a2ext-diag](../fw/a2ext-diag/README.md) to arm a watch on the local
slot page, then send `rom on`. Check `"rom":"running"` before testing reads.
Compare trace samples with the known ROM, check that `missed`, `reg_missed`,
`late_tx` and `overflows` stay flat, and verify `send` and `recv` while tracing. Exit with Apple Escape
before `rom off`. Repeat enable and disable while checking capture continuity.
It runs from SRAM at 252 MHz. Exercise ROM/register reads, writes, C800 ownership
and CFFF release; verify that unrelated slots and ordinary RAM keep working.
Use `irq on` or `nmi on` for explicit assertions. Register offset 1 releases both.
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
- In the passive debugger, delay consumption to provoke overflow. Both streams
  must restart, the epoch
  must advance and old shadow validity must be cleared.
- Probe active read setup/release and stale/reset/overflow cases. Investigate
  contention before continuing active experiments on a host.
- Check VGA full white (~0.686 V ideal into 75 ohms), sync, and channel order;
  inspect DVI clock/polarity/+5 V and sustained monitor behavior.
- Exercise both video ROMs with slot reads, screen updates and CDC1 traffic on a power-qualified setup.
  Record missed replies, faults, monitor stability and temperature over time.

The existing worksheet offers places to record these observations. Leave
unperformed tests NOT_RUN; do not substitute host replay or ERC for measurements.
