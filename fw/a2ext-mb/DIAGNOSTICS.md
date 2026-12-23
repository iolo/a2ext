# Mockingboard diagnostic history

Use the [single firmware build](README.md) for current hardware.
The commands, register maps and LED codes below describe retired
experiments at commit `fa281c8`. Their targets are no longer built.

| Profile | Former CMake target | Test |
| --- | --- | --- |
| v19 | `a2ext-mb-check` | Startup tones and speech replay |
| v20 | `a2ext-mb-check-quiet` | Quiet startup |
| v21 | `a2ext-mb-check-left` | Left-only speech |
| v22 | `a2ext-mb-check-compare` | Captured PCM and register replay |
| v23 | `a2ext-mb-check-reference` | Fixed speech commands |
| v24 | `a2ext-mb-check-clock` | Clock halt trial |
| v25 | `a2ext-mb-check-pad` | [Prerecorded speech and pin capture](#key-playback-and-pin-check) |
| v26 | `a2ext-mb-check-recover` | [Slot recovery](#slot-recovery) |

## Original checkout without a serial adapter

Build with `cmake --build build --target a2ext-mb-check -j4`. The optional
`build/fw/a2ext-mb/a2ext-mb-check.uf2` uses the experimental 252 MHz clock
from the slot ROM builds, above the rated 150 MHz. The bus PIO stays at
126 MHz. Core 1 waits for PHI0 activity with reset released before starting.
The standard image retains its 150 MHz clock and KEY behavior.

With KEY released at power-up the original check image plays 440 Hz on the left
for two seconds, then 880 Hz on the right for two seconds, then normal
slot audio. These initial tones bypass the AY model. With KEY held at
startup both tones continue and the slot responder stays disabled.
The user LED starts lit. After four seconds read one group every two seconds.

| LED | Meaning |
| --- | --- |
| One short flash | Startup samples observed, waiting for a mapped write |
| Two short flashes | VIN sense has not qualified the audio outputs |
| Three short flashes | Waiting for host clock/reset or latched bus fault |
| Four short flashes | At least one mapped read missed the drive window |
| Three short flashes then one long (v9 and later) | At least one missed read was a VIA interrupt flag register (IFR) read |
| Two short flashes then one long (v12–v13 only) | PIO drove an IFR reply but its data pin sample differed from the intended byte |
| Five short flashes | No audio block consumed for over 50 ms |
| Six short flashes | Too few frames observed on the BCK and LCK pins during startup |
| Seven short flashes | Clock activity but missing expected stereo data during startup |
| One second on, one second off | Mapped write seen or continuous KEY tone mode |

The check image uses PIO1 SM1 to read GPIO37–39 at the RP2350 pads
during the first four seconds. It checks for at least 256 frames and
64 samples of each polarity on each channel. A pass cannot establish
continuity to the DAC, its mute state or analog output. Restart after
fixing a connection to repeat the test. The LED shows one condition at a time. A mapped write alone cannot prove
successful readback. For slot 4, try these Monitor lines with KEY released
before running the full checkout. Replace C4 with the actual slot page.
Expect 55 then AA from the left and right VIA data direction registers.

```text
C403:55
C403
C483:AA
C483
C403:00
C483:00
```

Neither firmware image provides a USB serial port. For PuTTY use an
external 3.3 V TTL adapter on the IDC UART with adapter power disconnected.
Keep the WeAct USB cable disconnected while the card is installed.

### Live stereo trace (check v6 through v21)

After the two boot tones, run [trace.bas](trace.bas) as `RUN MB.TEST`.
It plays the right AY first, then the left. Each plays normally and with
the outputs exchanged. Press a key to advance. Finish all four steps to
silence the chips and restore normal routing. Reset also clears the swap.

- SYNTH reports the audio core's R0, R1, R7 and R8 after queue delivery.
  Expect 73 0 62 12 for right and 145 0 62 12 for left.
- PCM reports left/right peak levels before routing. PINS reports levels
  from the PIO receiver after routing. Values are magnitudes divided by
  128 and saturated at 255. A right-only tone should show PCM 0/N and
  PINS 0/N, then PCM 0/N and PINS N/0 when swapped. Peaks can differ.
- FRAMES counts sampled frames in a 64-block window, capped at 255.
  Zero means there is no usable pin observation. Pin sampling is intermittent
  and cannot verify analog audio.
- With check v4 and later, UNDERRUNS combines a cumulative DMA underrun count (capped
  at 127) with 128 added if the VIN-sense falling-edge handler ran during
  the window. A reading of 128 means the drivers were disabled at least
  once with zero DMA underruns. Check v3 reported only underruns up to 255.

The v4 experiment separates BCK falling, LCK changes and DIN updates by
one PIO tick each (about 118 ns), keeping 16-bit slots at 44.1 kHz. The
check build also selects 2 mA drive for these outputs. The VIN interlock
and 10 ms restart delay remain active.

Use the v6 trace disk with check v6 through v21. The older disk used $Cn90, which
now mirrors the right VIA for [mb-audit test $12](https://github.com/tomcw/mb-audit/blob/v1.61/chip-6522.a#L2682-L2714).
Only the diagnostic build maps $CnA0–$CnAF. Each eight-byte group starts
with the four synth registers, source peak and pin peak. $CnA6 reads
swap state, $CnA7 reads $A6, and $CnAE/F read frames and underruns.
Write 1 to $CnA0 to swap or 0 to restore. These extra addresses are
outside the two VIA windows. Use the standard image for compatibility tests.

### Reading Tune Test failures

For Tune Test v1.5A (BEARAGRUDGE at $6000 on the
[mb-audit v1.61 disk](https://github.com/tomcw/mb-audit/releases/tag/v1.61)),
press a key after the failure screen, then F at the menu to quit to BASIC.
Before loading another program, enter `CALL -151` and then `70AE.70C9`.
This is the music test's working memory, specific to this binary. With
one detected card and both VIAs failing, read these hex bytes:

| Field | 6522A | 6522B |
|---|---|---|
| Failure flag | $70AE | $70AF |
| Failed step | $70B1 | $70B6 |
| Expected / observed | $70B3 / $70B4 | $70B8 / $70B9 |

The test runs B first. Steps 00/04 (B/A) check direction register patterns,
01/05 sweep all byte values, 02/06 check several registers including the
Timer 1 latch and IER, and 03/07 test Timer 1 interrupts. For the interrupt
step, 40/00 is a generic failure code. $70C8/9 hold the last interrupt
handler's IFR samples for A/B, cleared before each interrupt test.

### Phasor-1 v0.3 test 10:02:00

An expected $60 and actual $E0 on the interrupt enable register can
indicate that the [MegaAudio timing probe](https://github.com/tomcw/mb-audit/blob/main/chip-6522.a#L100-L154)
observed a late Timer 1 interrupt. The standard VIA reads bit 7 high.
Check v5 loads N directly, underflows on tick N+1 and reloads on N+2.
For N=6 the model raises IRQ on tick 7. Retest on hardware to verify
when the host samples /IRQ. The v4 audio diagnostics remain available.

### mb-audit v1.60 test 11:04:00

[Timer 2 write test](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L1336-L1463)
subtest 00 loads $00FF and samples the low byte on the fifteenth cycle.
Fourteen decrements precede the read, so the expected value is $F1.
Check v7 removes the extra count on a Timer 2 high-byte write. Rerun
the quick audit on the same disk to compare results.

### mb-audit v1.60 tests 11:0F:00 and 11:2F:00

[The IFR boundary test](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L2448-L2505)
reads bit 6 on cycle 17 after loading Timer 1. It expects the bit clear
for $0010 and set for $000F. Check v9 prepares IRQ changes during the
high phase on cycles without a mapped read and still waits for the late
reset sample before driving IRQ. Run the quick audit first after power-up.
The missed-read LED indication persists until the RP2350 restarts and
cannot identify which individual instruction missed.

The same check runs on VIA A ($0F) and VIA B ($2F). Checks v12 and v13 give
IFR reads a direct reply path and compare the existing late pin sample
with the pre-update flags. A missed IFR reply takes LED priority over
a mismatch. Both indications persist until power-up. The RP2350 pin
sample cannot establish the byte seen by the 65C02 at its sampling edge.

### mb-audit v1.60 test 11:14:02

[The four-timer test](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L2835-L3069)
reports $00/$00 on timeout. Subtest 02 runs both Timer 1 counters with
zero latches and loads each Timer 2 with $0011. Check v10 acknowledges
old IFR bits before applying same-cycle timer events. The host regression
also checks that an earlier Timer 2 event ($0010 load) is still cleared.

### mb-audit v1.60 test 11:15:04

[Timer 1 flag clearing](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L3076-L3152)
checks that writing the high latch ($07) clears IFR bit 6. Check v11
preserves the current one-shot state on that write. A high counter
write ($05) still reloads and rearms the timer.

### mb-audit v1.60 test 21:13:02

[The AY latch test](https://github.com/tomcw/mb-audit/blob/v1.60/chip-ay8913.a#L1132-L1208)
selects R2, resets the chip and writes $42 without selecting a register
again. Check v13 invalidates the selection on reset. Until the next
latch command, writes leave the registers and audio queue untouched
and the VIA reads $FF with port A configured as input.

### mb-audit v1.60 tests 50:05:00 and 60:01:00

[The direction-register sweep](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L441-L503)
checks complementary DDRB and DDRA values on each VIA. Check v14 uses
the v11 bus loop again, including the missed-read LED indicators, with
the v13 AY reset fix. The IFR pin mismatch indicator is absent in v14.

### Check v15 bus timing

The check build gives core 1 priority on the RP2350 bus in slot mode.
Both builds update the open-drain IRQ output enable directly during
normal operation and end the timer step after resolving IRQ. The PIO
read deadline, release timing and timer counts are unchanged.

Run Quick Audit first after power-up and record the LED pattern before
rebooting. Three short flashes followed by one long indicate a missed IFR
reply. Repeat the music test to check playback under the new arbitration
setting. The v6 trace disk can also report DMA underruns or VIN falls.

### Check v16 speech and timer interaction

[mb-audit v1.60 test 41:01](https://github.com/tomcw/mb-audit/blob/v1.60/chip-ssi263.a#L412-L581)
checks whether indexed stores acknowledge pending VIA A timers. A completed
read at $Cn44 or $Cn48 (and their 16-byte mirrors in the speech window)
returns SSI263 status and clears the corresponding VIA A timer flag.
The write itself leaves the flags alone. This preserves the distinction
between absolute indexed stores and 65C02 STA (zp),Y.

Run Quick Audit after power-up and again after a warm restart. Listen for
“Classic Adventure” during 41:00 and compare with standalone speech (C).
Record the first failure and LED pattern before rebooting.

### Check v17 speech interrupts

[mb-audit 41:06](https://github.com/tomcw/mb-audit/blob/v1.60/chip-ssi263.a#L1173-L1396)
waits for repeated completions of the same phoneme. Clearing VIA B CA1
alone leaves the speech request pending. Writing SSI263 register 1
acknowledges a pending request and starts another period. The separate
[41:0A mapping test](https://github.com/tomcw/mb-audit/blob/v1.60/chip-ssi263.a#L1968-L2014)
also exercises speech writes with A7 high. Check v17 accepts these writes
while retaining the previous read mapping.

### Check v18 Ctrl+Reset

[mb-audit 13:F1:02](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L4133-L4274)
loads $0234 before Ctrl+Reset and reads both Timer 1 latch bytes afterward.
Each VIA retains its own latch on slot reset. Power-up still initializes
both latches to $FFFF.

Press Ctrl+Reset at the Quick Audit prompt. Esc skips this check even if
the next screen says “Reset tests passed”. At the tone screen, keys 1–3
toggle the three channels on AY A and 4–6 toggle those on AY B.
Use Esc to leave the tone screen. Another Ctrl+Reset there can return to
[the saved reset loop](https://github.com/tomcw/mb-audit/blob/v1.60/mb-audit.a#L426-L447)
and produce [test $FF](https://github.com/tomcw/mb-audit/blob/v1.60/mb-audit.a#L514-L562)
over the tone display.

### Check v19 speech replay

Power up with KEY released and run Quick Audit first. At the Ctrl+Reset
prompt, tap the WeAct KEY once and count blue flashes per group. The
pattern repeats twice over four seconds. Wait until replay ends before
pressing Ctrl+Reset. Replay also works after slot reset.

| Flashes | Longest saved phrase |
|---|---|
| 1 | 18 phonemes in 1.10–1.35 s |
| 2 | 18 phonemes outside that time range |
| 3 | A different count |
| 4 | No completed phrase available |

These ranges are diagnostic estimates for “Classic Adventure”. Core 0
saves up to 64 powered register 0 writes with their speech settings
until power-down. Replay uses a separate synthesizer at nominal phoneme
durations and temporarily replaces the stereo mix. The LED cannot verify
register contents or sound quality. Power-cycle to clear the recording
before comparing another run. Holding KEY at power-up still selects tones.

### Check v20 quiet startup

Build with `cmake --build build --target a2ext-mb-check-quiet -j4`.
With KEY released, this v19 variant sends slot audio from the first
rendered block. It skips the automatic tones and their startup sample
checks (LED codes 6 and 7). The four-second LED interval, speech replay
and KEY-held continuous tone mode remain available.

In the regular check build the four seconds of test tones replace the
slot mix while speech events and timers continue. Apple II Ctrl+Reset
does not restart this interval. Compare Quick Audit with v19 and v20
using the same launch timing. If speech sounds wrong, tap KEY at the
reset prompt to compare the replay before pressing Ctrl+Reset.

### Check v21 left-only speech

Build with `cmake --build build --target a2ext-mb-check-left -j4`.
This quiet-start variant sends live SSI263 speech and KEY replay to
the left channel only at the original per-channel level. AY routing
is unchanged. Use the default channel order for this test.

Compare with v20 using the same speaker, cable, volume and connection
timing. At the Quick Audit reset prompt, tap KEY once to compare live
speech with replay. If only v21 gives clear speech, investigate the
stereo return connection and speaker input for cancellation. The
comparison alone cannot establish a ground fault.

### Check v22 live audio comparison

Build with `cmake --build build --target a2ext-mb-check-compare -j4`.
Run Quick Audit first with KEY released. At the reset prompt tap KEY
once. Listen for the original left mix immediately, then the speech
rebuilt from the same saved register sequence two seconds after the tap.
Both play on the left only. The first recording holds up to 1.6 seconds
of PCM before DMA. It includes left AY audio but cannot capture DMA gaps,
DAC output or speaker behavior. The second uses nominal phoneme durations.

For v22 only, count flashes in one group. One means the recorded sample
count is within 10% of the nominal count. Two means shorter, three longer,
and four no saved phrase. The comparison is approximate because recording
starts and stops on audio block boundaries and long recordings are capped.

### Check v23 fixed speech reference

Build with `cmake --build build --target a2ext-mb-check-reference -j4`.
At the Quick Audit CTRL+RESET prompt, tap KEY once. The first clip is
the saved left mix as in v22. Two seconds after the tap, an isolated
synth plays [Classic Adventure from mb-audit v1.60](https://github.com/tomcw/mb-audit/blob/v1.60/chip-ssi263.a#L2908-L2929)
using fixed register values and nominal timing. Both clips use the same
left output. Leave the cable connected and the volume unchanged.

Count blue flashes in either of the two groups after tapping KEY.

* 1 means the saved starting mode and all 18 five-byte snapshots match.
* 2 means a different number of snapshots.
* 3 means 18 snapshots with a different starting mode or register data.
* 4 means no phrase was saved. Only the fixed clip will play.

The longest completed phrase wins, with ties going to the latest.
A mismatch can mean a different phrase was saved. Tap again after
four seconds to repeat the comparison without rebooting.

### Check v24 clock halt trial

Build with `cmake --build build --target a2ext-mb-check-clock -j4`.
At the Quick Audit reset prompt, leave the cabling and volume alone.
Tap KEY once. The same fixed left-only Classic Adventure phrase plays
at 0, 2 and 4 seconds. The blue LED is off for the first two clips
and on for the third. Normal status returns at 6 seconds.

The first repeat is a control. At 3.5 seconds the firmware freezes
the I²S transmitter for 200 ms during silence, then allows 300 ms of
clocks before the third clip. The slot processor and VIN protection
remain active. The [PCM5102A data sheet](https://www.ti.com/lit/ds/symlink/pcm5102a.pdf)
describes automatic standby on clock halt. This trial cannot measure
the DAC state directly. Record the three results in order, then repeat
without rebooting to see whether any change persists.

## Archived v26 checkout


Use v26 for troubleshooting. It runs at an experimental 252 MHz with
the bus PIO at 126 MHz. Keep the standard 150 MHz image for normal use.
From the repository root, using the build directory configured above, run

```sh
cmake --build build/mb-prototype --target a2ext-mb-check-recover -j4
```

Flash `build/mb-prototype/fw/a2ext-mb/a2ext-mb-check-recover.uf2`
using the same out-of-host procedure. Keep USB disconnected in the slot.
Start with KEY released for quiet slot operation. Holding KEY at power-up
selects continuous test tones and disables the slot responder.

After the first four seconds, observe one two-second LED group outside
the KEY playback window. Speech uses the left channel only.

| LED | Status |
| --- | --- |
| One second on, one off | Mapped write seen or standalone tones active |
| One short | Waiting for a mapped write |
| Two short | VIN sense has not qualified audio |
| Three short | Waiting for host clocks or slot responder stopped |
| Four short, last stretched for IFR | Missed a mapped read |
| Two half-second pulses | Slot recovery attempted since power-up |
| Five short | No audio block consumed for over 50 ms |
| Six or seven short | Standalone tone check lacks frames or expected samples |

### KEY playback and pin check

This target uses the host C compiler (`cc`) to render the v23 fixed
phrase at build time. At Quick Audit’s reset prompt tap KEY once.
One left-only recording plays. Two seconds after the tap the blue LED
shows three groups of short flashes, then resumes normal status.
Wait eight seconds between taps.

* 1 means all 26,490 sampled stereo frames matched the reference.
* 2 means the capture completed but did not match.
* 3 means the capture did not complete in time.
* 4 means VIN fell or the playback DMA ran out of queued audio.

The existing receiver resynchronizes on alternate frames. A separate
DMA channel collects 30,000 words, including queued audio before the
clip. The comparison allows either parity and a variable start offset.
A match does not verify the intervening frames, clock timing, signal
quality at the DAC, or analog output. A mismatch may also reflect a
receiver or alignment issue. Compare results on noisy and clear runs.

### Slot recovery

If Quick Audit reports
"No Mockingboard detected!", note the LED before touching KEY, then
press Apple II Ctrl+Reset and rerun Quick Audit.

In this target only, a receive FIFO stall releases the bus and IRQ and
waits for physical /RES assertion and 32 PHI0 transitions with /RES
released. Both slot state machines then clear their FIFOs, reload their
starting state and resume together. A software reboot alone cannot
trigger this recovery. Two half-second pulses per two seconds indicate
a restart after a stall since power-up. This replaces the ordinary
running status until power-off or another stall. It confirms a restart
attempt, not successful detection. KEY results take priority for eight
seconds. Healthy resets retain the usual VIA reset behavior.
