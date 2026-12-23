# Mockingboard upstream changes

The firmware and host tests compile the local [upstream/](upstream/)
copy. Edit that copy when changing emulation. The two optional Git
submodules under `ref/` provide unchanged sources for comparison.

| Reference | Pinned revision | Use |
|---|---|---|
| `ref/a2picoMb` | [7e51404](https://github.com/shunkita/a2picoMb/tree/7e514040f546f5ec0573e4e7fc8c6800c52609c4/mb_core) | Original `mb_core/include` and `mb_core/src` |
| `ref/mb-audit` | [v1.60, a397309](https://github.com/tomcw/mb-audit/tree/a397309e03872feddd65c75044255496d05fd736) | Apple II tests behind the recorded Quick Audit and Full Soak results |

[dependencies.json](../dependencies.json) records the full revisions.
The [local CMake target](CMakeLists.txt) lists the same six C sources
as the original core and links them with the P3 firmware. We copied
the repository's [MIT license](upstream/LICENSE) and kept the source
notices. The upstream build scripts and board drivers stay in the reference.

## Changes to the core

Test names below refer to [test_mb_model.c](../../tests/test_mb_model.c).
The [audit history](DIAGNOSTICS.md) describes the failures that motivated
the changes. The [verification record](../../docs/VERIFICATION.md#mockingboard-prototype)
identifies which images actually ran on hardware.

### VIA reads and timers

- **Read side effects** — [via6522.h](upstream/include/via6522.h)
  splits a read into `via6522_peek` and `via6522_finish_read`.
  [bus.c](bus.c) prepares a reply before the final slot selection is
  known. Clearing interrupt flags at that point could acknowledge
  another slot's access or a missed reply. Only a confirmed bus read
  commits the side effects. `via6522_read` keeps the combined operation
  for callers that already know the read completed. See `via_test`,
  `speech_timer_test` and the [PIO tests](../../tests/test_mb_pio.py).
- **Counter loads and reloads** — [via6522.c](upstream/src/via6522.c)
  loads both timers with the latch value directly. P3 samples reads
  before ticking and commits writes afterward, so adding one delayed
  the count by a cycle. Both tick paths use `via6522_tick_t1` in
  `via6522.h`. For a load of N, Timer 1 underflows on tick N+1,
  exposes $FFFF for one cycle and reloads on N+2. A separate reload
  bit distinguishes underflow from a real $FFFF load. Immediate reloads
  were removed from [mb_core.h](upstream/include/mb_core.h) and
  [mb_core.c](upstream/src/mb_core.c). See `timer_probe`, `timer2_probe`
  and `underflow_read_test`.
- **Flag and IRQ ordering** — `mb_core.h` collects simultaneous timer
  events in one pass. The bus loop can acknowledge old flags before
  publishing new underflows on the same cycle. The final IRQ step
  avoids a second poll before the host can read the flags. This protects
  the IFR boundary and four-timer cases in `ifr_boundary_test` and
  `four_timer_test`. The ARM Timer 2 loop still relies on the VIA
  structure layout. Check its offsets when updating the core.
- **Latch retention** — `via6522.c` seeds both Timer 1 latch bytes at
  initialization and preserves them across slot reset. Writing the
  latch high byte clears IFR6 without rearming a one-shot. Writing the
  counter high byte rearms it. See `via_reset_test` and
  `timer1_latch_test` (audit 13:F1 and 11:15:04).

### AY music and SSI-263 speech

- **AY selection** — `mb_core.c` clears the selected register on
  initialization, slot reset and AY reset. Until the next latch command,
  reads return $FF and writes are ignored. This prevents stale writes
  to the previous register or register zero. See `ay_reset_test`
  (audit 21:13:02).
- **Speech requests** — [ssi263.c](upstream/src/ssi263.c) accepts an
  inflection-register write as acknowledgement of a pending request
  while powered up. It restarts the phoneme timer so another CA1 edge
  can occur. A pitch change during a phoneme keeps its deadline.
  See `speech_irq_test` (T263_6).
- **End of speech** — [ssi263_internal.h](upstream/src/ssi263_internal.h)
  shares `ssi263_excited` between the silence check in `ssi263.c` and
  the envelope in [ssi263_synth.c](upstream/src/ssi263_synth.c).
  A timed final /s/ could keep generating hiss indefinitely while the
  amplitude register stayed high. Completion now lets the envelope
  decay. Mode 0 has no timer and stays continuous. See `speech_release_test`.
- **Channel routing** — [ay_audio.c](upstream/src/ay_audio.c) mixes
  speech into the left channel only, retaining the v26 comparison
  setup so the right AY channel can be checked independently. This is
  a local routing choice. It does not establish the cause of analog
  noise. See `channel_test` and `speech_release_test`. An unused
  statistics variable was also removed for the warnings-as-errors build.

`include/ayumi.h` and `include/ssi263.h` match the reference exactly.
`src/ayumi.c` differs only by trailing whitespace. Slot decoding, PIO
timing, reset recovery, KEY controls and I²S output live outside the
vendored core. The rear [DAC jumpers](../../hw/a2ext-mb/README.md#rear-jumper-settings)
are a separate hardware requirement.

## Reviewing an update

From the repository root, initialize the references and inspect both
source directories. Each diff returns 1 when local changes exist.

```sh
git submodule update --init ref/a2picoMb ref/mb-audit
cmp ref/a2picoMb/LICENSE fw/a2ext-mb/upstream/LICENSE
git diff --no-index --ignore-space-at-eol ref/a2picoMb/mb_core/include fw/a2ext-mb/upstream/include
git diff --no-index --ignore-space-at-eol ref/a2picoMb/mb_core/src fw/a2ext-mb/upstream/src
```

Compare the old and proposed upstream revisions first. Keep each local
fix until the new implementation passes its regression test. Update
the Git pins, dependency manifest, notices and this document together.
Run `python3 tools/smoke.py`, rebuild `a2ext-mb` in Release mode and
repeat the [hardware checkout](README.md#checkout) for timing or audio changes.
