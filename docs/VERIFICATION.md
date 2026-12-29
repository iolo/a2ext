# P3 stock-module verification

Revision **PCB-P3-STOCK**. The original October checks were software-only.

## JP2 firmware

The earlier selectable console and blink probe were tested separately.
See the [dual CDC test procedure](JP2-TESTS.md).
Clean IIe and II+ software checks passed. Host tests cover JP2 sampling,
LED handoff, idle data ports, SSC transfers, partial writes, backpressure,
reset and debug isolation. IIe SSC, loopback and forced-UART data builds
also compiled. Descriptor checks found two CDC ports on every tested image.

### Clock-qualified IIe images

The user reported that the host-clock builds passed on slot power alone.
VGA and DVI refreshed and served their ROMs with the LED off. Mockingboard
passed the two-VIA BASIC probe and mb-audit with the LED off.

With the module powered first from PC USB, Mockingboard worked. Both video
builds went from waiting to a reported five flashes, a frozen
screen and no ROM response after Apple II power-up. Module RST restored
refresh, initially showing inverse @. The LED count alone did not establish the fault type.
These observations do not qualify the power path.
The subsequent video-tag builds add bounded retries and Apple reset
recovery for tag faults only.

After Ctrl-Reset failed to restore VGA, three live CDC1 queries on the
video-tag build returned `bus=overlap slot=0 expansion=0 missed=0`
and `tags=0 retry=0 rearm=0`. That build latched overlap faults until
module reset. The differing pins were not recorded. The video-overlap
build adds fault details and extends recovery to overlap faults.
The user confirmed that both revised video images worked in the USB-first
retest. No final counter snapshot was recorded. Whether startup needed
a retry, which signals differed on VGA and whether DVI had the same
fault remain unknown. The original slot-power checks above used the
earlier host-clock video builds. Continue to follow the
[carrier power procedure](../hw/a2ext-carrier/POWER-VALIDATION.md).

Local IIe test images at session close

| Image | UF2 SHA-256 |
|---|---|
| a2ext-vga-rom.uf2 | `5f520246469cd35aa28a620746773c0835e33774d645a8abeb0d4d89645451eb` |
| a2ext-dvi-rom.uf2 | `d1db28f667a4af30352091f2823efc94d057c6c03d6413fa80975cc45a2e9690` |
| a2ext-mb.uf2 | `bf073348e370f2f824d0e1b80242913a2b4b3af061d01f76c68159eedbfa1b55` |

## Compact carrier and Mockingboard PCB

On 2026-12-24, KiCad 10.0.9 reported zero ERC and DRC violations, unconnected
items or schematic parity issues. The checks also matched footprint links and
all named nets on the carrier (58), VGA (17), DVI (18) and Mockingboard (6).
See the [individual fabrication packages](../hw/PCB-FABRICATION.md#deliverables).

Earlier bench results cover the original carrier and wired audio prototype.
Slot fit, IDC20 access, stacking clearance and audio on the new hardware
still need physical checks.

## Current video images

The default video targets are `a2ext-vga-rom` and `a2ext-dvi-rom`. Both
include the active slot responder. References to
passive VGA, passive DVI and the standalone chart below are historical.

## 200 MHz regression testing

The user reported that the mb-audit 6522 test sometimes passed and sometimes
failed at 200 MHz. Music played even when the test failed. The cause remains
unconfirmed. These trials informed the [252 MHz decision](clock-policy.md).

**VGA ROM has intermittent slot 4 results.** The first 200 MHz report
described no video or ROM operation. In a later sanity check with the new
VGA ROM image, the user could sometimes open the menu with `PR#4` and
sometimes could not. The IIe trial image available then used 200 MHz. The
flashed checksum and UART counters were not confirmed. The cause is open.

The 126 MHz passive rollback displayed video and has no ROM. For a
same-slot comparison, the 252 MHz IIe VGA ROM was rebuilt separately from
`91357c8` after the sanity check. Its 6502 ROM matches the trial byte for
byte and passed host replay in slots 1–7. Hardware comparison is pending.

**The 200 MHz demo failed the ROM read test.** The UART snapshot showed
`rom_reads=942 queued=942 driven=745 missed=197` (20.9% missed), including
`queued8=5 driven8=3`. The responder stayed running with `fault=none` and
`late_xor=00000000`. These counters cannot distinguish late FIFO delivery
from a failed PIO qualification. The most recent /IOSEL was at $C45E,
consistent with slot 4. The last $C732 access had `slot_select=0`.
The 252 MHz demo comparison is deferred.
Avoid executing ROM code while replies are missing.

| Image | SHA-256 |
|---|---|
| VGA ROM IIe 252 MHz rebuild | `b4098f6cad763078853c14988bc12178534b9df8e5fa89bef5e60f8bcf076185` |
| VGA ROM IIe 200 MHz trial | `842a7d97b0eaa84fd89e5497652c0f220af4acd2774de0160eab1316b1c5f49a` |
| Mockingboard 200 MHz trial | `7e95fb4dc14c56ca50480c72171d9b211cac068707f990a26796e81796cc0d69` |
| Mockingboard 252 MHz rollback | `37931f914f5a93b8c98f7f69a43005d332f493cb8505548d7044ae23d5cd00d0` |
| Demo 200 MHz trial | `b469d0897c10c6610d10d6a6db88dd61d5775d2d4f35b9232a5f78b4f51bc5bf` |
| Demo 252 MHz rollback | `be737712e10b0e39cc2c1be181d2ceff303b52d1a829d71791f57e357c97003a` |

## P3 slot 7 bench report (2026-12-15)

The user tested the standalone v2 demo (before the a2ext-diag merge) on an enhanced Apple IIe in 40-column mode
with a stock WeAct RP2350B (R16 and R19 intact). The card started without
pressing Pico RST. Slot reads were stable. A read-only check reported
`rom_reads=15 queued=15 driven=15`, `missed=0` and `fault=none`.
`C7A0G` printed `4132455854204445` and `C700G` displayed the banner and
started the IDC UART terminal. The repeated status snapshot does not
establish a counter delta for the expansion reads.

The [handoff](../HANDOFF.md) records the image hash and test procedure.
Electrical margins, bus timing, IRQ/NMI and other slots remain unverified.

## Combined diagnostics

[Mailbox tests](../tests/test_diag.c) cover capacity, rejection and wrap.
The serial replay uses a simulated responder to exercise the unified commands
and check trace retention across ROM enable and disable. [Monitor replay](../tests/test_debug.c)
covers the three boot titles, partial writes, reset, timeout, capture loss,
manual model selection and returning to automatic detection.
The matrix compares the diagnostic UF2 byte for byte across IIe and II/II+
video settings. The Release diagnostic image allocates 351,232 bytes of SRAM.
The banner credits changed since the archived P3 v2 demo. The
[6502 demo test](../tests/test_demo_rom.py) checks the 40-column banner, two-way terminal traffic,
Escape, IRQ vector restoration and the original expansion probe in slots 1–7.
The terminal test starts with stale Escape, simulates an output routine that
changes X and checks input and output progress under simultaneous traffic.
The [reply tests](../tests/test_diag.c) check the packed PIO candidates over
all addresses, readiness transitions and consumption after driven reads.

### Slot 7 failure before responder timing changes (2026-12-24)

The installed IIe reported 213 selected reads, 213 queued, 171 driven and
42 missed. Both C8xx reads were driven. No status or data accesses were
recorded. The last /IOSEL address was $C7C8. A fresh trace showed reads
around $C27D–$C290 with /IOSEL inactive. Four capture overflows had
already occurred, so this trace cannot reconstruct the first bad fetch.
The snapshot came from USB CDC with VBUS connected. Use the unpowered
UART adapter connection in the [diagnostic guide](../fw/a2ext-diag/README.md)
for installed retests.

The revised worker gives core 1 bus priority, checks TX overflow after
submission and skips mailbox refresh during consecutive ROM fetches.
The 6502 bytes, drive window and PIO select checks are unchanged.
The earlier image lacked a TX occupancy counter. The test below cannot
isolate which change resolved the missed reads.

### Slot 7 UART retest

On 2026-12-24 the combined image detected the Apple IIe automatically.
The Python CLI used `/dev/ttyUSB0` at 115200 8N1 with the terminal already
running in slot 7. The local Release UF2 had SHA-256
`892a45552dd04cdb6d22524b0af92512e7f87be1dc4a4a283f2b034a2ea950f1`.
The board image was not read back.

| Observation | Result |
|---|---|
| `send HELLO FROM CODEX` | All 16 bytes appeared on screen. `data_reads` advanced from 5 to 21. |
| `recv` | Received `HI FROM APPLE` followed by LF, 14 bytes in total. |
| `arm w C0F0` during input, then `trace 3` | The last three selected writes were `4C 45 0A`, matching L, E and Return. |
| Final ROM counters | 110,797,745 reads, queued and driven. All 162 expansion reads at C8xx were driven. |
| Final mailbox counters | 9,232,727 status reads. Both queues empty. No receive drops. |
| Response errors | `missed=0`, `reg_missed=0`, `late_tx=0`, `fault=none`. |

Capture initially reported `lost`. The pre-existing `overflows=1` and
`uart_drops=70096` stayed constant throughout the UART test. The latter
counts dropped events in the shared callback queue. It cannot establish
how many UART bytes were lost. Rearming recovered capture. A final `arm`
restored unfiltered rolling history and the 8192-entry ring filled again.

This confirms two-way traffic while tracing. Repeat from cold start to
locate the earlier losses. Check each entry path, repeated enable/disable,
other slots and II/II+ hardware separately.

## Passive debugger coverage

[Debugger replay](../tests/test_debug.c) feeds paired samples through the
firmware trace and shadow logic. [Serial tests](../tests/test_debug.py)
exercise the same C command handler and Python client over a POSIX
pseudo-terminal using pyserial. Sustained throughput and physical timing
remain open. See the [slot 7 UART retest](#slot-7-uart-retest) for the
installed test with concurrent capture and ROM service.

## Reproduce

Follow the [build guide](../fw/README.md) to configure `build` first.
The unified 252 MHz Release checks used ARM GCC 14.2.1, picotool 2.3.1 and
Pico SDK 2.3.1 (`079c6f39023649b154152db30f1d781e884879bc`). The local
TinyUSB checkout for the demo was `ad7c83db8a11f7f05869eb39c10b0f158c77880b`,
which differs from the SDK's pinned revision. The original P3 SDK reference
remains in [dependencies.json](../fw/dependencies.json).

```sh
python3 tools/smoke.py --erc --firmware-from build
/usr/bin/python3 tools/check_pcbs.py --export
python3 tools/render_pcbs.py --gerbv /path/to/gerbv
```

The build matrix reads dependency paths from `build` and builds each
Apple model in a temporary directory. Logs remain in `build/verification/`.
With both font submodules present, the matrix checks four firmware images
and their SRAM budgets for each model. If the source build specifies
`A2EXT_SSC_ROM`, the matrix also builds both SSC variants and checks
the embedded ROM. With py65 installed, the two
host models exercise menu entry, expansion ROM selection and release,
previews, save and return in slots 1–7. Host tests use undefined-behavior/bounds
sanitizers. References are not modified and tests do not flash hardware.

## Mockingboard prototype

The wired Mockingboard prototype was added on 2026-12-03. Its six schematic nets,
PIO stereo framing, slot selection, timer IRQ and VIA read side effects have
software checks. The physical checkout covers VIN, both analog channels and
Apple II bus timing. Use [mb-audit on the Apple II](../fw/a2ext-mb/README.md#mockingboard-compatibility-with-mb-audit)
as the primary compatibility check.

**Check v18 at 252 MHz passed both mb-audit v1.60 runs** on a 65C02 host in slot 4
(C/C, SP U). Both final screens showed “Reset tests passed” and “All tests
passed”. Quick Audit reported $000373 (883) and Full Soak reported
$03343F (209,983). Speech alternated unpredictably between voice and
noise with no reliable link to boot type. The former 150 MHz default image subsequently reported
“No Mockingboard detected”. The first consolidated 252 MHz image restored detection, but the
user reported persistent mixed noise. With v26, music was clean and
speech was intermittently noisy.

A host test with a final timed /s/ and no power-down command found
nonzero PCM more than a second after the request for the next phoneme.
The revised mixer routes speech left as in v26. Timed phonemes now use
the release envelope at completion. The same test reached silence,
but the connection to the audible noise remains unverified. Repeat music
before and after speech, then Quick Audit and Full Soak on hardware.

With the KEY comparison image and a passive stereo headset, music
and reference tones both had noise. Digital silence was quiet.
The noise cleared during the reference tones and music stayed clean
after switching back. Without KEY, the noise cleared after 33 seconds
of music. After a minute of idle time it still took about 30 seconds
of playback. At −60 dBFS the 45-second startup tone coincided with
startup noise. Music afterward was clean on one run and noisy for
about 15 seconds on another. At −42.1 dBFS, startup noise lasted about
25 seconds on powered speakers and 7 seconds on a passive headset.
Music started cleanly in both cases. With added supply capacitance
and the tone still enabled, music also started cleanly. With the tone
removed, 47 µF and 100 nF across module VIN and GND gave about seven
seconds of noise in one trial. Adding a second 47 µF
did not reliably clear the noise. Power-off times varied.

**The user reported successful playback after correcting the
[rear jumper settings](../hw/a2ext-mb/README.md#rear-jumper-settings).**
The initial module had only one soldered jumper. The specific input
responsible and the effect of extra capacitance remain unconfirmed.
A previous live jack reconnection coincided with a host freeze.
Connect audio before power-up. Repeat cold-start music after an extended
power-off, check speech, then record Quick Audit and Full Soak on this
image. The v18 passes above remain historical.

Earlier slot 4 testing reported failures on
both VIAs in Tune Test v1.5A and an expected $60 versus actual $E0 in
phasor-1 v0.3.

**Check v6 played music on hardware.** Tune Test v1.5A played *Bear A Grudge*
for over 32 seconds on a 65C02 host with the card in slot 4. The display
showed C/C and both AY chips enabled. Use v6 as the playback baseline.

The separate mb-audit v1.60 quick audit identified slot 4 as
C/C with SP U and stopped at 11:04:00 (Timer 2, expected $F1, actual $F2).
The host model reproduced $F2 before the v7 fix and returned $F1 afterwards
on both VIAs.

Check v7 still played music. Quick and soak both failed. The v1.60 soak
screen showed 11:0A:02 (7B), expected $FF, actual $A0. This is the
[Timer 1 underflow read](https://github.com/tomcw/mb-audit/blob/v1.60/chip-6522.a#L2001-L2049).
The host model returns $FF. Check v8 schedules underflow work earlier to
give the next read more time. A missed bus reply is still a hypothesis.
Record the first quick failure and LED pattern before rebooting. Four
short flashes indicate at least one missed mapped read since power-up.

A subsequent v1.60 quick audit in slot 4 reported 11:0F:00, expected
$40 and actual $00. Both Timer 1 flag boundary cases pass in the host
model. Check v9 advanced to 11:14:02 in slot 4. Its $00/$00 timeout
is consistent with losing a one-shot Timer 2 event during an IFR write.
The four-timer host regression failed with v9 event ordering and passed
with v10. The v10 Quick Audit passed that point and stopped at
11:15:04 (expected $00, actual $40). The host model reproduced Timer 1
setting IFR6 again after a high-latch write. The v11 regression passes
on both modeled VIAs. Check v11 advanced past 11:15:04 on hardware.

In slot 4, check v11 passed speech, music and the Timer 2 high-byte soak.
Quick Audit stopped at 11:2F:00 (VIA B) and full soak at 11:0F:00 (30)
(VIA A). Both reported $40 expected and $00 actual for Timer 1 flag
readback. Check v12 prioritizes these reads and compares the sampled
data pins to the IFR value. Hardware verification is pending.

**Check v9 passed the Timer 2 high-byte soak.** In slot 4 on the 65C02
host, phasor-1 v0.3 (option E) reported `6522 T2C_H tested OK`.
Check v10 passed that test again, along with speech playback (C) and
music playback (D). The v10 full soak (B) stopped at 11:0F:00 (4A),
expected $40, actual $00. Quick Audit got past this Timer 1 flag
boundary check on the same build. Track it separately from the
11:15:04 latch-write failure addressed in v11.

A repeat v11 audit reached the AY891x tests and stopped at 21:13:02
(expected $00, actual $42). The host model reproduced the stale AY
register selection after chip reset. The regression passes on both
modeled chips with v13, which includes the v12 IFR changes. On both cold and warm boots, v13 stopped before the AY tests.
The direction-register sweep returned $A0 for both VIAs (50:05:00
expected $2C and 60:01:00 expected $F6). Check v14 restores the v11
bus loop and retains the AY reset fix. Both v14 boot tests failed.
The photographed run reached 11:2F:00 (expected $40, actual $00).
Three short LED flashes followed by a long one confirmed at least one
missed IFR response since power-up. The indicator cannot identify the
exact missed cycle. A brief noise was reported once on v14.

With v15 bus arbitration and IRQ changes, slot 4 reached SSI263
41:01:01 (expected $00, actual $40) with a slow LED blink. A short
noise occurred on both cold and warm starts during the audit. The
preceding test plays “Classic Adventure”. The sound source is unconfirmed.
The v16 host regression covers VIA A timer acknowledgements on speech
reads and preservation on writes. The slot 4 v16 photo shows SSI263
41:06:03 (expected $FF, actual $40), past 41:01. The noise recurred on
both cold and warm starts. The v17 host test verifies four completions,
CA1 acknowledgement alone, register 1 rearming and power-down. Quick Audit
on slot 4 with v17 produced audible speech and reached the reset prompt.
Ctrl+Reset failed 13:F1:02 (expected $34, actual $FF). Esc skipped the
reset check and reached the interactive tone test. The host model reproduced
the mismatch. Check v18 preserves both Timer 1 latch bytes on each VIA
across slot reset. A further Ctrl+Reset during interactive
tones produced an overlaid 43:FF:00 message ($00 expected and actual).
This is consistent with re-entry into mb-audit’s reset handler after
the prompted test had passed.
Check v19 adds local speech replay. With the quiet v20 build, noise
persisted after a long power-off and through several warm restarts.
Speech eventually became recognizable and remained so after a brief
power-off. The user reproduced noisy Quick Audit speech by powering off,
unplugging the audio cable, powering on and then reconnecting the cable.
VIN sense monitors the
slot supply and the I²S monitor samples the RP2350 pads. Neither measures
the analog jack output.

With v21 left-only speech, live playback was noisy while KEY replay
produced clear voice. Three flashes indicated a saved register 0 write
count other than 18. The count alone cannot establish a dropped write.
With v22 Quick Audit and both KEY clips were noisy. One flash indicated
that the sample count was within 10% of the duration predicted by the
saved commands. Both clips depended on those commands.

Check v23 uses fixed Classic Adventure commands for the second clip.
Its host rendering matched the earlier reference across all 52,980
samples. Quick Audit and both KEY clips were noisy, then all three
were clear after a warm boot. The reported long blink could be the
normal heartbeat, so the command comparison result remains uncertain.
The fixed clip can fail independently of the captured command values.

Check v24 repeats the fixed reference three times with an I²S clock
halt before the last clip. After a cold reboot, Quick Audit and all
three KEY clips sounded noisy. Another KEY tap gave three noisy clips.
The LED looked normal. A one-time error was also reported without a
code. Clock interruption did not restore speech in this trial.

Check v25 embeds the host-rendered WAV payload and compares alternate
I²S frames at the RP2350 pads. The compiled binary contained all 52,980
reference samples byte for byte. Slot 4 results in order were

| Boot | Quick Audit | KEY recording | Flashes per group |
| --- | --- | --- | --- |
| Cold | Noise | Noise | 1 |
| First warm | Noise | Voice | 1 |
| Second warm | Voice | Voice | 1 |

All 26,490 sampled stereo frames matched during each KEY playback,
including the noisy one. This comparison excludes Quick Audit itself,
the intervening frames, timing at the DAC and the analog output.
Repeating KEY without rebooting did not restore speech in a later run.
After a warm reboot Quick Audit reported "No Mockingboard detected!"
until a cold boot. After that cold boot Quick Audit sounded noisy and
the KEY recording was clear. No LED report accompanied that sequence.
Elapsed time alone did not consistently restore speech.

Check v26 tests one explanation for persistent loss of detection. A
receive FIFO stall can stop the v25 slot responder until power-off.
The v26 diagnostic reinitializes it after physical reset and qualified
host clocks. No reliable change was observed with v26. Speech returned after the
audio plug was reseated on one occasion. A cable or jack contact issue
is plausible. The cause remains unconfirmed, and slot recovery after a
verified stall has not been demonstrated. See the [checkout guide](../fw/a2ext-mb/README.md#checkout)
and [earlier experiments](../fw/a2ext-mb/DIAGNOSTICS.md).

Slot 4 passed the check v4 digital stereo test. With normal and swapped
routing for the right AY followed by the left AY, MB.TEST sampled the
expected right, left, left, right sequence at the RP2350 I²S pads.
All four windows showed FRAMES 255 (the display cap) and UNDERRUNS 0.
All four tones were audible on a single stereo speaker unit. Analog
left/right separation remains unverified.

## Original P3 results (2026-10-19)

| Check | Result | Evidence and scope |
|---|---|---|
| GPIO/IDC contract | PASS | 48 unique assignments; KEY23/LED25 excluded from host bus/video; data26-33 and video37-47 |
| Schematic ERC/netlists | PASS | Zero findings; carrier/VGA/DVI 58/17/18 named nets and all slot/module/IDC endpoints |
| Firmware matrix | PASS | Three variants times three targets, warnings treated as errors, ELF/UF2/maps and SRAM |
| Paired capture decoding | PASS | All 65,536 addresses, every byte/control combination, GPIO31/32 crossing and KEY/LED independence |
| Paired queue handling | PASS | Both lane completion orders, partial-block withholding, duplicate/skipped completion and unread-block overwrite |
| PIO response logic | PASS | Actual 27-instruction program interpreted; stale/zero tags, enqueue phases, release, wrap; 1024 paired cycles with asymmetric replies |
| PIO resource use | PASS | Two blocks each fit response27 plus delayed capture3; PIO1 remains for video |
| Slot/shadow/load | PASS | C800 ownership/CFFF release, banking/reset/epochs, 1,572,864 decoded writes concurrent with frame copies |
| Renderer replay | PASS | Real VGA and DVI renderers for IIe and II/II+; text geometry, extended modes, output bounds and TMDS decode |
| PCB DRC/parity | PASS | All severities, zero violations/unconnected/parity findings on all three boards |
| Fabrication contract | PASS | Through-hole pads, 93 net endpoint sets, mating pin/hole alignment, slot-contact wiping-area keepouts, DVI output-pair constraints |
| Physical power/capture/active/video | NOT RUN | No assembled module/carrier/host/monitor in this session |

Paired capture correctness depends on synchronous hardware startup, equal SM
clocks and loss detection on both lanes. The 16 shared input bits check sample
consistency but cannot uniquely identify repeated cycles by themselves. The
software tests do not emulate the analog input synchronizers or DMA arbitration.
Active callbacks retain the documented falling-edge/reset race and lack of
6502 acknowledgement. Those limitations need bench observation if active mode
is used; the firmware remains explicitly experimental.

Renderer replay compiles the production renderer files with small host SDK and
output-sink substitutes. Undefined-behavior/bounds sanitizers are enabled; a
violation fails the run. Images are written to `build/replay/{IIE,IIPLUS}/`
as PPM files. Palette/artifact-color differences inherited from the two upstream
projects are allowed; text geometry and page-selection checks are exact.
There is no emulation of PIO synchronization, DMA arbitration or analog video.

Replay exposed and fixed unsigned-shift requirements in DVI double-hires and
II/II+ character-ROM flash semantics. Manual review added IIe IOUDIS gating for
AN3/DHIRES (Apple IIe Technical Reference Manual, table 2-10, p.29). The default
shadow policy retains RAM on reset and reacquires switches from bus accesses.
IIe video assumes 80STORE and RAMWRT off and IOUDIS on at startup and reset.
After capture loss, initialize switches explicitly before redrawing.

## DVI setup ROM v1

On 2026-12-21 the optional [DVI setup ROM](../fw/a2ext-dvi/rom/README.md)
passed clean IIe and II/II+ builds. The linked 6502 code ran under py65
in simulated slots 1–7, including checksum failure, unlock and relock,
previews, save responses, timeout and return. Host tests exercised
settings, palette and font changes, simulated flash readback and fallback.
A follow-up run checked that an intervening register write cancels a
partial unlock and that failed saves and full storage preserve the last
good record. Both models passed the seven-slot menu replay for VGA
and DVI. The VGA menu ROMs matched the versions before the shared
code changes byte for byte. The IIe passive DVI binary differed from
the previous local build only in the build date.

The new active DVI image still needs a physical slot probe, monitor check,
repeat saves and power-cycle reload. The report below concerns passive DVI.

## DVI bench retest

On 2026-12-21 the user reported inverse `@` characters in text mode and
black HGR output. Reset sometimes restored text for a few seconds. Mode
switching still appeared to work. After trying the revised DVI firmware,
the user reported working output with no issues observed so far.

The local Release build of `build/a2ext-dvi.uf2` (IIE, test pattern off)
matched a clean build byte for byte. Its SHA-256 is
`42d7dabd531821aa186c9fd4aebc5e9de58f165091f786905538b77cc1a2a434`.

The revision moves the bus sample later, copies only the selected display
pages and keeps the last observed bytes and bank selection across capture
gaps. [Host replay](../tests/test_render_dvi.c) verifies that text and HGR
writes resume after a simulated gap. Missed writes or bank switches can
still leave stale content. Reinitialize the switches and redraw if needed.

No UART counters or timing measurements accompanied the retest. The
original cause, individual mode coverage and sustained stability remain
open. See the [DVI checks](../fw/a2ext-dvi/README.md#checking-capture-on-the-iie)
for the diagnostic procedure.

## Apple IIe VGA bench results

On 2026-12-16 the user confirmed stable VGA output across the firmware
bring-up sequence, culminating in `a2ext-vga-double.uf2`. The assembled
board displayed 40-column text, native IIe 80-column text, both HGR pages,
mixed HGR, double lores and double hires.

Rapid HGR page flipping passed with the Applesoft program below and again
with lines 70 and 90 deleted. The two pages contain opposite diagonals.
Lines 60 and 80 select page 1 ($C054) and page 2 ($C055), respectively.

```basic
10 HGR
20 HCOLOR=3
30 HPLOT 0,0 TO 279,191
40 HGR2
50 HPLOT 279,0 TO 0,191
60 POKE 49236,0
70 FOR I=0 TO 100:NEXT I
80 POKE 49237,0
90 FOR I=0 TO 100:NEXT I
100 GOTO 60
```

This was a visual check. The maximum switching rate and number of page
changes displayed per second were not measured.

Videx 80-column hardware was untested and the current
VGA firmware does not enable Videx support. These observations cover VGA only.

## Apple IIe VGA setup ROM v2

On 2026-12-16 the user confirmed that the setup menu worked in both
slot 1 and slot 7 with `a2ext-vga-rom-v2.uf2`. The first ROM build had
halted before showing the menu in both slots. The exact cause was not isolated.

The IIe build output `build/a2ext-vga-rom.uf2` matched the v2 test image
byte for byte. Its SHA-256 is
`428521b605bd7bdb7e3ad404530ad97984c01aa1f41787ed7b314205d2d5c6fc`.

The user confirmed that saving and loading settings worked. With two monitors
connected, the triangle preview appeared on VGA while built-in composite
continued to show the text menu, as designed. The preview uses card-local RAM.
The user also confirmed that COLOR BARS and VIEW CHARACTERS appeared on
both monitors. These previews use host screen memory.

Persistence across a full power cycle, original configuration disk operation
and bus timing margins have not been separately confirmed.

## Apple IIe VGA setup ROM v3

On 2026-12-18 the user confirmed that repeat saves worked with
`a2ext-vga-rom-v3.uf2`. The rebuilt IIe image matched the tested UF2
byte for byte. Its SHA-256 is
`2f5b147b32f838db4259ca43664492cc1406878e8008e64adce7ade3199f6010`.

With v2, a later save failed almost immediately. A host test reproduced
this with one unrelated byte in the second sector. The physical flash
contents were not inspected. The [v3 storage policy](../fw/a2ext-vga/rom/README.md)
keeps the current save and tries two additional sectors when necessary.

Host tests cover six successive saves with a blocked sector, selection of
the last spare, protection of another model's settings, exhausted space
and failed programming. The 6502 tests check each error message and timeout.
Power-cycle retention still needs a separate hardware check.

## Tools and artifacts

The original checks used Pico SDK 2.2.0. The December matrix used SDK
2.3.1 with TinyUSB. Its Release IIe demo matched the archived UF2 byte for
byte. SDK 2.2.0 also built the demo with TinyUSB supplied separately and
the other three targets without TinyUSB. ARM GCC 14.2.1/newlib and ca65/ld65
build the firmware; installed picotool 2.3.1 generates UF2 files (binary hash
recorded in `fw/dependencies.json`). The current demo requires TinyUSB for its USB console.
BOOTSEL USB support is in ROM. Dependency revisions remain in
`fw/dependencies.json`.

KiCad 10.0.7 checks schematic/PCB agreement and exports fabrication files.
Freerouting 2.5.0 rerouted the P3 carrier; the daughterboard signal order and
reviewed DVI output geometry are retained. `validation/summary.json`,
`drc.json`, `erc.json`, drill reports and `sha256.json` accompany each board.
Gerber/drill ZIPs, schematic PDFs and layer/assembly previews are regenerated.
Gerbv rendering uses temporary X2-stripped viewer copies and slot overlays;
the actual fabrication files retain their original metadata and drill commands.

Physical worksheet entries remain NOT_RUN. The stock module has no component
removal instructions: use U7 absent, keep R16/R19/R14/U2, flash by USB outside
the host and disconnect USB before installing. See
[bring-up notes](HARDWARE-VALIDATION.md) and
[fabrication/assembly instructions](../hw/PCB-FABRICATION.md).

## SSC v1

2026-12-25 · [Build, wiring and checkout](../fw/a2ext-ssc/README.md).
Initial software checks are listed first. The following sections cover
enhanced IIe slot 2 tests, UART troubleshooting and the ADTPro retest.

- `PYTHONPATH=$PWD/build/rom-test-deps python3 tools/smoke.py --firmware-from build`
  passed with py65. Clean IIe and II/II+ builds produced the four default
  images without a ROM path. Enabling SSC in the IIe build produced distinct
  UART and loopback images containing the verified 2 KiB ROM. Separate
  configure attempts rejected a missing file, a five-byte file and an
  incorrect 2,048-byte file.
- Synthetic-ROM C replay checked all seven slot windows, expansion ownership,
  release, switch values, register widths, reset, wraparound, full queues
  and missed reads. Shared PIO replay tested select gating, tag rollover,
  stale replies and 1,024 consecutive reads.
- py65 ran the slot 2 checkout against the C register model. Both internal
  echo and the Python PC verifier passed 32 KiB in each direction. Mismatch
  and timeout paths passed. File transfers passed at 1, 128, 257 and
  32,768 bytes each way. The PC port was simulated. This exercise bypasses
  the Apple ROM, physical UART, multicore scheduling and PIO timing.
- a2kit 4.5.0 catalogued CHECKOUT on the nonbootable ProDOS data disk as
  BIN, 307 bytes at $0C00. Extracted bytes matched the linker output.

Original fixed-rate Release images at 252 MHz, SHA-256

| Image | Digest |
|---|---|
| UART0 | `0a5adc75ecb482a14da77eecbba9853d790802232fb4513e88142ccf3298298f` |
| Loopback | `703edc5cf4b7be751b947dc529658d6c7c52f303dbf538497b4d08a0a08058e9` |

### SSC slot 2 detection and ROM entry

On an enhanced Apple IIe with a 65C02, the user's photo shows Card Cat
1.95 identifying slot 2 as `Super Serial Card`. The user also reported
that entering `IN#2` in BASIC and pressing Ctrl-I displayed `APPLE SSC:`.
The user confirmed the loopback variant. The flashed image hash is unknown.

### SSC one-byte loopback

The slot 2 Applesoft BASIC test passed on the enhanced IIe. The photo
shows DIP values 238 and 112 at $C0A1 and $C0A2. Status at $C0A9 changed
from 16 (TX space) to 24 (TX space and RX ready) after `POKE 49320,65`.
Reading $C0A8 with `PEEK(49320)` returned 65 (ASCII A).

### SSC checkout retest

The user reported no visible output with the slot 2 loopback UF2 and the
original 307-byte CHECKOUT. The cause remains open. The original program
printed a single letter only at completion or failure.

The revised 507-byte CHECKOUT prints a banner before accessing the card.
The ProDOS disk extraction matched the assembled binary at $0C00. With
monitor output stubbed, py65 reached PASS after 16 dots in 6,641,900
cycles. Tests also covered both timeout messages, a mismatch, return to
the caller and the four file sizes above. The revised program passed the slot 2 hardware retest below.

### SSC Applesoft loopback replay

[LOOP32](../fw/a2ext-ssc/loop32.bas) passed a2kit verification. The
combined ProDOS image returned byte-identical copies of LOOP32 and
CHECKOUT on extraction. A local py65 run used the enhanced IIe Applesoft
ROM from Apple2TS, stubbed monitor input and output, and the C model
from `tests/ssc_bridge.c` in echo mode. It printed `PASS 32768 BYTES`
after 32,768 data writes and 652,540,977 simulated CPU cycles. Separate
runs injected a wrong byte and missing RX-ready bit at block 1, byte 4.
Both stopped at that position and reported the observed value.

### SSC 32 KiB hardware loopback

The user's enhanced IIe ran LOOP32 with the loopback firmware in slot 2.
The photo shows `PASS 32768 BYTES` and the BASIC prompt. LOOP32 checked
status 16 before each write, status 24 before each read and the returned
byte for all 256 values repeated 128 times. This run exercised one byte
at a time.

The follow-up photo shows `BRUN CHECKOUT` after LOOP32 on the same
enhanced IIe. The revised assembly test displayed the slot 2 banner,
progress dots and `PASS`, then returned to BASIC. It sent and verified
256 blocks of 128 bytes each through internal loopback. Neither photo
provides elapsed time or firmware counter readings.

### SSC first UART attempt

On the slot 2 UART run the photo shows `RUN CHECKOUT` rejected as a
file type mismatch, LOOP32 reporting status 16 on the first byte, then
`BRUN CHECKOUT` reporting DATA MISMATCH before the first progress dot.
The cause is unresolved. A simulated serial port passed a clean 32 KiB
exchange. Prefixing an extra zero as sent by LOOP32 reproduced a PC-side
block $00 byte $01 error. The helper then withheld the echo, so that
extra zero alone does not explain the Apple-side mismatch.

The PC photo shows PuTTY on `/dev/ttyUSB0` displaying printable bytes
consistent with the first pattern block. This confirms Apple-to-PC
traffic. The block contains ENQ ($05), which normally triggers PuTTY's
[answerback](https://the.earth.li/~sgtatham/putty/0.85/htmldoc/Chapter4.html#config-answerback).
A reply of `PuTTY` would give $50 instead of $00 at byte zero. The
actual reply was not captured. Close PuTTY before using the PC helper.

The 708-byte CHECKOUT detects pending input before the pattern and reports
mismatch offsets and values. py65 replay passed the clean tests and
identified injected stale input and corrupt replies. The hardware retest below used the earlier 507-byte binary.

### SSC slot 2 UART retest

The first user-run helper verified and echoed block $00 before the
Apple reported DATA MISMATCH. During a later coordinated test, the PC
received $41 from `POKE 49320,65`. Sending $42 back produced the Apple
status, data and status sequence 24, 66, 16.

The enhanced IIe in slot 2 ran the 507-byte CHECKOUT on the UART UF2.
The PC used a Prolific 067B:2303 adapter at 115200 8N1 on
`/dev/ttyUSB0`. With a 1 ms delay after each byte returned by the PC
(`--paced`), all 256 blocks passed. The PC verified 32,768 bytes each
way and received the final acknowledgement. The Apple displayed PASS.
Firmware counters and the flashed UF2 hash were not captured.

A second run with no added delay returned each verified 128-byte
block in a single write. The PC verified another 32,768 bytes each way
and received the Apple acknowledgement. The IIe displayed PASS again.
The initial mismatch did not recur, so this comparison does not establish
a pacing requirement.

### SSC ADTPro compatibility

The user confirmed a successful ADTPro disk image transfer with a2ext-ssc
following the slot 2 UART tests. The transfer direction and ADTPro version
were not recorded. The subsequent serial bootstrap failed with the PC
starting at 9600 and the original card UART fixed at 115200.

The revised [UART build](../fw/a2ext-ssc/README.md#adtpro-bootstrap)
selects the physical baud from the control register. Its UF2 SHA-256 is
`e97c7f7dce04d0dfb62c27941d65adb6d3eedf62e6452e799c233c3a43f14b12`.
The original UF2 is preserved locally as
`build/ssc-local/a2ext-ssc-fixed115200.uf2`.

- ADTPro revision [3580637](https://github.com/ADTPro/adtpro/tree/3580637b53fa6fba64cd0277bdf35404f6c5a4fa)
  offers [2400 or 9600 for bootstrap](https://github.com/ADTPro/adtpro/blob/3580637b53fa6fba64cd0277bdf35404f6c5a4fa/src/org/adtpro/gui/SerialConfig.java#L120-L127).
  Its [ProDOS SSC driver](https://github.com/ADTPro/adtpro/blob/3580637b53fa6fba64cd0277bdf35404f6c5a4fa/src/client/prodos/serial/ssc.asm#L125-L130)
  uses $1F for 19200 and $10 for 115200.
- Host tests covered an RX-only speed change, old-rate queued bytes,
  programmed and physical reset, and CHECKOUT. With the local ROM, py65
  entered $C200 with the slot 2 input vector set and monitor routines
  stubbed. Ctrl-I followed by 10B, 14B or 15B selected 2400, 9600 or 19200.
- In a separate replay, ca65 and ld65 assembled ADTPro's
  `src/client/prodos/serial/grub2/grub2.asm` with `grub2.cfg`. The loader
  was placed directly at $7000. It found slot 2, wrote $10 and sent the
  seven-byte ProDOS request. With simulated input at 115200 8N1 and
  1.023 MHz CPU timing, it received all 17,128 bytes of `PDSpeed.raw`
  intact and reached $2000. This bypassed the initial text download and
  stopped before ProDOS execution.

**Hardware retest passed.** The user confirmed that ADTPro bootstrapped
successfully after the baud-switching update. The earlier disk image
transfer passed on the fixed-rate build. Repeating that transfer on the
new build is still open. The UF2 digest above identifies the local build.
The flashed image was not independently read back.

**Remaining bench checks.** Scope data setup and release on a fixture.
Repeat detection and ROM entry in a second slot. Check two-way text,
polling terminal compatibility, sustained transfers, overload recovery
and a fresh transfer after reset. Record host, slot, terminal version,
driver, pacing, throughput and counter deltas. Require zero unexpected
drops, misses and restarts. Qualify II/II+ separately.
