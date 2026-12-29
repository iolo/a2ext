# Dual CDC retest

Flash one UF2 per application. Both jumper settings expose the same two USB
serial ports. JP2 selects only the application data path. The original blink
test and the earlier selectable debug console used different firmware.

| Firmware | CDC0 (interface 00) | CDC1 (interface 02) | UART0 on J2 |
|---|---|---|---|
| Diagnostics, VGA, DVI, Mockingboard | Idle | Debug | Idle |
| SSC, JP2 open | Binary data | Debug | Idle |
| SSC, JP2 closed | Idle | Debug | Binary data |
| SSC internal loopback | Idle | Debug | Idle |

## Bare carrier first

1. Keep the card outside the Apple II. Leave JP1 open. Disconnect the
   daughterboard and UART adapter. Use only the WeAct USB cable to the PC.
   Power down before changing JP2. Apple Ctrl-Reset does not sample JP2.
2. With JP2 open, use BOOTSEL to flash the application. Close other serial
   clients and run the command below from the repository root on Linux.
   It opens both ports on one board, sends commands only to CDC1 and
   checks for unexpected bytes on CDC0. It requires pyserial.

   ```sh
   python3 tools/check_dual_cdc.py
   ```

3. Unplug the USB cable, close JP2, reconnect without BOOTSEL and repeat
   the command. Use the same UF2. Expect two devices and a CDC1 reply
   both times. The helper prints actual port names. Only standard SSC
   should change its reported data transport.
4. Repeat for each row below. With a manual terminal, enable DTR and send
   the indicated command to interface 02. Linux often assigns ttyACM1,
   but use the interface number or the by-id link ending in if02.
   The PL2303 has its own device name independent of JP2.

| Image | Debug command | Expected response |
|---|---|---|
| a2ext-diag | Ctrl-T or `status` + Enter | JSON with `"serial":"cdc1"` and ROM off on startup |
| a2ext-vga-rom | `?` | VGA ROM, `serial=cdc1` |
| a2ext-dvi-rom | `?` | DVI ROM, `serial=cdc1` |
| a2ext-mb | `?` | `mode=slot` with KEY released, `serial=cdc1` |
| a2ext-ssc | `?` | `SSC transport=CDC0` open or `SSC transport=UART0` closed, `serial=cdc1` |
| a2ext-ssc-loopback | `?` | `SSC transport=loopback`, `serial=cdc1` |

Floating bus inputs on a bare carrier can produce spurious cycles, resets
and faults. The bench check validates port routing only. A quiet CDC0
does not establish payload integrity. The standalone LED blink count is
not used in these applications.

## Bus startup checks without USB

A PASS from the helper only checks the USB paths. The slot runs on a
different core. For VGA, DVI and Mockingboard the slot core waits for
four consecutive groups of 16 PHI0 cycles, each lasting 14–18 µs with
/RES high. This rejects isolated edges before the host starts. It cannot
validate the power path or prove the slot is responding.

Use slot power alone. Observe the WeAct LED for several seconds after
boot. Count short pulses in each 2.5-second group. For Mockingboard leave
KEY released and stay in live mode. Record the LED before Ctrl-Reset.

| LED | VGA or DVI | Mockingboard |
|---|---|---|
| Off | Running, no missed reads recorded | Running, no missed reads or restart recorded |
| Steady | Missed read | Bus fault (also used for standalone tone mode) |
| 1 | Waiting for host clock and reset release | Same |
| 2 | PIO setup failure | Missed read |
| 3 | RX stall | Recovered from a stall |
| 4 / 5 | TX full / tag mismatch | — |
| 6 / 7 / 8 | Address mismatch / overlap mismatch / queue full | — |

If video freezes, stop executing slot code and record the LED. In the
video-overlap builds, **five flashes** mean a tag mismatch and **seven**
mean the two PIO units disagreed on signals sampled late in the cycle.
Use CDC1 status when available to confirm the code. The responder
releases the data pins and discards the mismatched cycle. Before the first
slot or video activity it can retry twice within the first 2 ms of startup.
For persistent groups of five or seven, use **Apple Ctrl-Reset** to rearm both
PIO machines. Other faults stay latched until module restart. Once the LED
stays off, redraw with `TEXT:HOME:PRINT "VIDEO OK"` and repeat the ROM
read checks. A fresh RP2350B boot loses the previous screen contents.
Characters written before capture starts can appear as inverse @.

On a separately power-qualified setup, record the CDC1 `?` reply before
and after Ctrl-Reset. `tags` counts mismatches. `want` and `got` are the
last expected and observed nine-bit tags. `at_us` is elapsed time at
fault handling from the last clock qualification before initial setup or
reset rearm, modulo 2³² µs. `retry` counts startup retries and `rearm`
counts hardware reset restarts after either fault.
`overlaps` counts late mismatches with reset released. `xor` identifies
the differing GPIO bits and `addr` is the corresponding Apple address.
`reset_diff` counts disagreements about /RES between late samples.
The firmware discards transfers with /RES asserted in any sample.
RP2350B RST clears
the evidence. A USB helper PASS alone does not confirm bus service.

For a failed Mockingboard
detection in slot 4, try these two VIA shift registers from BASIC before
starting audio. Use only with the Mockingboard firmware in that slot.

```basic
POKE 50186,85:POKE 50314,170
PRINT PEEK(50186),PEEK(50314)
POKE 50186,170:POKE 50314,85
PRINT PEEK(50186),PEEK(50314)
```

Expect 85 and 170, then 170 and 85. This checks independent register
access on both VIAs without involving the DAC or the audit software.
After a stall, try Ctrl-Reset and repeat.

## Apple II regression

Disconnect module USB before installing the card. The current carrier power
procedure leaves USB disconnected in the host. There is **no UART debug
fallback**. In-host CDC diagnostics and end-to-end CDC0 transfers need a
separately power-qualified setup. See [power checks](../hw/a2ext-carrier/POWER-VALIDATION.md).

- **VGA and DVI** — Attach the matching daughterboard with power off.
  Try `TEXT:HOME:PRINT "VIDEO OK"`. Follow the read-only checks for
  [VGA](../fw/a2ext-vga/rom/README.md) or [DVI](../fw/a2ext-dvi/rom/README.md).
  Stop on wrong bytes or a warning LED. Require C8 OK before entering
  the menu. Try T on VGA, then V and P on DVI.
- **Mockingboard** — Follow the [audio setup](../hw/a2ext-mb/README.md).
  With KEY released, run [checkout.bas](../fw/a2ext-mb/checkout.bas) in
  slot 4. Expect left and right tones without register errors. Tap KEY
  to cycle through mute, sine and live.
- **SSC** — For internal loopback, use the loopback image in slot 2
  and run `BRUN /SSC/CHECKOUT` without a PC helper. For UART, flash
  standard SSC, close JP2 and connect the 3.3 V adapter RX to J2.1,
  TX to J2.2 and ground to J2.16 or J2.20. Leave adapter VCC disconnected.
  Close PuTTY and ADTPro. Run `python3 tools/ssc_check.py /dev/ttyUSB0`
  and enter `BRUN /SSC/CHECKOUT` within 30 seconds. Require 16 dots,
  PASS and PC verification. Repeat after Ctrl-Reset. Retest ADTPro
  bootstrap at 9600 and image transfer at 115200.
- **When installed USB is qualified**, test diagnostic capture and the ROM
  over CDC1. Repeat SSC checkout over CDC0 with JP2 open and over UART
  with JP2 closed. In both cases compare results with CDC1 closed and
  with repeated debug queries. Require 32 KiB verified each way.
