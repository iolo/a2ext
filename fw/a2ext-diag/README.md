# a2ext-diag

One console controls capture, the slot ROM and text exchange. The card starts
with **capture on and ROM off**. KEY has no function here. No reset or
reflash is needed to enable the ROM. All debugger commands remain available.

## Connect

Open CDC1 (USB interface 02) with DTR asserted in either JP2 position.
Status reports `"serial":"cdc1"`. CDC0 and UART0 stay idle. The legacy
`uart_drops` field counts dropped callback events. See the [bench checks](../../docs/JP2-TESTS.md).

Keep USB disconnected while installed under the current power procedure.
Bus tests that require a live console need a separately power-qualified setup.

Use PuTTY with local echo or the [Python CLI](../../tools/a2ext_debug.py)
with pyserial. Wait for `{"end":true}` before the next command. Press Ctrl-T
for status without Enter. Responses go to the requesting port. The startup
credit line is informational.

## Quick start with power-qualified USB

Slot 4 is the example. Substitute your slot number 1–7 in `Cnxx` addresses
and `PR#n`. On the IIe, slot 3 normally maps internal firmware.

1. Send `status`. Check `capture:true`, advancing `cycles` and the detected
   host. Leave `rom` off for passive observation.
2. Send `rom on` and check `status` for `"rom":"running"`. On a new setup
   [verify slot reads](#slot-rom-check) before executing the ROM.
3. Send `watch r C400` on the console. On the Apple II enter `PR#4` from
   BASIC or `C400G` from the Monitor. Use `trace 8` to inspect the entry read.
4. Send `send Hello Apple` on the console. The Apple II displays the text.
   Type on the Apple II, then enter `recv` on the console to read those keys.
5. Press **Escape on the Apple II** to exit the terminal. Return to the
   Monitor or BASIC **before** issuing `rom off` or resetting the card.
   Removing the ROM during execution can crash the host.

Example CLI commands, one invocation per request:

```sh
export A2EXT_PORT=/dev/ttyACM1
python3 tools/a2ext_debug.py status
python3 tools/a2ext_debug.py rom on
python3 tools/a2ext_debug.py send "Hello Apple"
python3 tools/a2ext_debug.py recv
```

## Build and flash

Follow the [firmware setup](../README.md) for TinyUSB, ca65, ld65, Python 3
and picotool. With `PICO_SDK_PATH` set, build the universal II+/IIe image.
`A2EXT_APPLE_MODEL` affects only the video builds.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target a2ext-diag -j4
```

Power off the Apple II and remove the card before attaching USB. Use
BOOTSEL to flash `build/a2ext-diag.uf2`. Disconnect USB before installation.
The experimental [252 MHz clock](../../docs/clock-policy.md) and concurrent
capture and response need [hardware checks](../../docs/HARDWARE-VALIDATION.md).

## Commands

Addresses are hexadecimal without prefixes. Counts are decimal. Matching
is inclusive. Use `r`, `w` or `rw`. Commands ignore case except for the payload of `send`.
Lines are limited to 79 characters before the line ending.

| Command | Result |
|---|---|
| `help` | Short syntax list |
| `rom` / `rom on` / `rom off` | Inspect, enable or release the responder. Capture and watch state are independent. |
| `send TEXT` | Queue up to 74 printable ASCII bytes for the Apple II. Preserves case and spaces after the first separator. No newline is appended. Requires ROM enabled. |
| `recv` | Read up to 64 buffered Apple bytes in `text`. An empty queue returns `received: 0`. |
| `irq on` / `irq off`, `nmi on` / `nmi off` | Assert or release the interrupt line and report pins. Assertion requires a running ROM and an appropriate host handler. |
| `status` | ROM and queue counters, state, filter, cycle and block counters, epoch, overflows, resets, dropped callback events, switch masks and retained count |
| `model [auto/iie/iiplus]` | [Inspect or override host detection](#manual-override) |
| `pins` | Instantaneous GPIO levels, independent of PHI0. Fields ending in `_n` are active low. Slot 7 SYNC is composite sync |
| `arm` or `arm r C000 C0FF` | Clear history and start rolling over all samples or only matches. Omit the last address for one address |
| `watch rw CFFF` | Clear history and collect all cycles through the first matching non-reset cycle. The match is the final entry. Accepts a range like `arm` |
| `trace 32` | Freeze a rolling history and return its newest N entries in chronological order. Default 32, maximum 8192. A pending watch stays armed. Frozen results can be read repeatedly |
| `dump aux 0300 16` | Snapshot 1–64 shadow bytes in main or aux below C000. Unknown bytes appear as `??`. II/II+ supports main only |

The CLI prints one JSON object on success. A trace includes a `trace` array.
Protocol errors and timeouts exit nonzero. The default reply timeout is five
seconds. For a large trace, increase the timeout with
`python3 tools/a2ext_debug.py --timeout 100 trace 8192`. Let outstanding
transfers finish before reconnecting. The client sends `ping` with eight
random hex digits and checks the version 1 echo before issuing a command.
On the wire, replies are newline-separated JSON objects, with a header,
the declared number of trace rows if any and a final `{"end":true}`.

Each direction holds 256 bytes. A full send queue rejects the entire request.
Check `send_pending`, `recv_pending` and `recv_drops`. Only a driven data
register read consumes a queued byte. Unread Apple output survives `rom off`,
which discards unsent input and releases IRQ/NMI. Serial Escape and Ctrl-N
do not generate interrupts. Register offset 0 transfers data. Offset 1
reports space for an Apple write in bit 7 and data for an Apple read in bit 6.
Writing offset 1 or asserting host reset releases IRQ/NMI.

## Automatic model detection

At cold start the debugger watches raw text writes starting at `$040F`
before the memory bank is known. Check `model` in Ctrl-T, `status` or `dump`.

| Observed title | Reported model | Shadow behavior |
|---|---|---|
| `APPLE ][` | `II+` | Main RAM only, including II with Autostart |
| `Apple ][` | `IIe` | Unenhanced IIe banking |
| `Apple //e` | `IIe` | Enhanced IIe banking |

The detector checks the full high-bit title during the first 2048 capture
blocks (about two seconds). A capture gap discards partial text. While
unidentified, a host reset restarts the window. A match survives host resets and capture gaps until you change the model
setting or restart the RP2350.

If capture started late, the ROM uses a custom title or the machine lacks
Autostart, `model` can stay `unknown`. Trace and watch still work. The
shadow provisionally follows IIe switches, so bank assignments are
unconfirmed and bytes may be missing. Identifying a II+ discards provisional
shadow data and restores the observed title. If the title is missing or misleading, set
the model directly.

## Manual override

The Python CLI accepts the same commands,
for example `python3 tools/a2ext_debug.py model iiplus`.

| Command | Effect |
|---|---|
| `model` | Show status including `model` and `model_source` (`auto` or `manual`) |
| `model iiplus` or `model ii+` | Force II/II+ main RAM rules |
| `model iie` | Force IIe main/aux banking |
| `model auto` | Clear the selection and watch for a fresh boot title |

An override survives Apple II RESET and capture gaps. Restarting the RP2350
restores auto detection. `model auto` reports `unknown` until a new match.
Changing banking rules or restarting detection clears shadow bytes and
switch knowledge. New writes repopulate the shadow. Raw traces, filters,
watches and counters survive model changes.

## Slot ROM check

With `rom on`, check the following in the Monitor. This example uses slot 7.
Replace the slot digit in both the address and expected `C7` operands for
other slots. The LED shows C800 selection. Rapid blinking indicates a
responder fault.

| Command | User LED | Expected response |
|---|---|---|
| `CFFF` | Off | Card releases expansion ROM |
| `C700` | On | `A9` |
| `C700.C707` | On | `A9 F0 A2 FD 85 36 86 37` |
| `C710.C712` | On | `20 80 C7` (JSR to the slot-local banner routine) |
| `CFFF` | Off | Card releases expansion ROM |

Start with read-only dumps. Check `status` before and after repeating
`C7A0.C7AD`. Expect the following bytes every time.

```text
C7A0- A9 C7 8D F8 07 2C FF CF
C7A8- AD 00 C8 20 DA FD
```

If the bytes vary, `missed` or `reg_missed` increases, or a fault appears,
stop at the read-only test. Compare `late_tx` before and after the dump.
An increase means a candidate was still pending after a missed read.
A flat counter alone cannot rule out a timing problem. The old probe has `A2 07` at C7A8 and can unbalance the
stack if a loop instruction is missed. Do not run that version.

With stable bytes and matching read and drive counts, `C7A0G` prints
`4132455854204445`. The new probe sets MSLOT and uses eight independent
BIT $CFFF, LDA and PRBYTE sequences. Each instruction fetch following
$CFFF reselects the slot. No loop or manual stack operations are needed.

Compare Ctrl-T before and after the probe. For eight expansion reads,
`c8`, `iostrb`, `owned8`, `queued8` and `driven8` should each increase by
eight in the absence of other C8xx traffic. `cfff` counts latch releases
by address. `iostrb` counts C8xx reads with /IOSTRB low (J1 pin 20,
H1 pin 27, GPIO21). `owned8` counts C8xx reads with the latch set,
independent of /IOSTRB. `queued8` and `driven8` are the C8xx subsets
of the reply counters below. In `pins`, `res_n=0` means host reset is asserted.
Pico RST clears all counters.

### Checking the terminal

Verify `Cn10.Cn12` reads `20 80 Cn` for this revision. After the banner,
take two `status` snapshots without typing on the Apple II. `status_reads`
should keep increasing. If it stays flat, the terminal has either left the
loop or the card is not seeing register selects. Use `watch r C0F1` for the
slot 7 status register (slot 4 uses `C0C1`).

From an empty queue, `send Hello` should add five `data_reads` as the
Apple II displays the text, leaving `send_pending` at zero. Type `ABC` on
the Apple II. Expect three more `data_writes` and `recv` returning `ABC`.
Return sends a line feed. The Apple II does not locally echo keystrokes.
The ROM clears any latched key on entry. A fresh Escape exits.

### Status counters

The ROM state is `off`, `waiting` for 32 PHI0 edges with reset released,
`running` or `fault`. Check `fault` before using `rom off` to clear a fault
and `rom on` to retry. Responder counters accumulate across enable cycles.
The debugger's `cycles` and `overflows` track capture independently.

| Field | Meaning |
|---|---|
| `rom_cycles` | Completed responder cycles |
| `slot_cycles`, `last_slot` | All C100–C7FF accesses and last address |
| `iosel`, `last_iosel` | Local /IOSEL assertions and last selected address |
| `rom_reads` | Selected reads at the delayed sample. If cycles advance but this stays flat, check slot mapping, /IOSEL (GPIO20), R/W and /RES. |
| `queued` | Selected ROM reads for which core 1 submitted a tagged candidate. |
| `driven` | PIO enabled output for the ROM byte, reported in the same cycle. This cannot confirm CPU sampling. |
| `missed` | Selected ROM reads without a PIO drive result. |
| `status_reads`, `data_reads` | Selected reads of register 1 and 0, including missed replies |
| `data_writes` | Selected Apple II writes to register 0, including drops |
| `reg_missed` | Selected register reads without a drive result, counted separately from ROM misses |
| `late_tx` | Missed ROM or register reads with a nonempty PIO TX FIFO after the drive report. |
| `late_xor` | Last nonzero difference between the two late samples. Bit n is GPIO n. Differences on unused inputs are recorded without stopping. |
| `selected` | Current C800 ownership. |
| `fault` | Startup failure, overflow, mismatched samples or `none`. |

Off-host USB verifies the console. Unconnected bus pins can float,
so off-host counts and faults do not diagnose installed operation.

The 4096-byte image contains seven slot pages and shared banner data at
`$C800`. All executable demo code stays in the selected slot page. Before
each banner read, the demo accesses `$CFFF` and fetches its next instruction
from the slot page to reselect expansion ROM. This lets COUT return to
the demo even if the IIe changes the expansion mapping. On an enhanced
IIe, `A5 25 8D FB 05 A4 24 CC` at `$C850` identifies internal firmware.

`firmware.S` and `firmware.cfg` derive from Oliver Schmidt's a2pico demo.
The original MIT notices are preserved and the banner is adapted to a2ext.

## Interpreting the evidence

- Capture uses SM1 on PIO0 and PIO1 at tick 45 after PHI0 rises. Core 1
  runs the independent SM0 responder on PIO0 and PIO2 only while enabled.
  Only PIO2 drives data. A drive report cannot prove CPU sampling.
- Core 0 validates paired PIO0/PIO1 DMA blocks of 1024 cycles. Commands
  take effect between processed blocks, so the current partial block can
  include cycles before the command arrived. No completed block means no
  new trace. Compare two status replies to check progress.
- The 8192-entry ring overwrites its oldest entries. `cycle` counts all
  accepted samples, including filtered cycles, modulo 2^32. Reset and
  select flags in traces are 1 when asserted. Read data is observational.
  The PHI0 sample can differ from what the CPU reads.
- Core 0 formats only frozen entries. Shadow and cycle counts keep advancing.
  The reply describes the snapshot epoch. Check status again after a long
  transfer. A DMA overrun, stall or paired-sample mismatch increments
  `overflows`, changes `epoch`, invalidates shadow and discards history.
  After `lost`, check for continuing losses and issue a fresh arm or watch.
- Dumps reflect observed writes with known banking since startup or loss.
  On IIe, reset also invalidates bank knowledge and previous shadow bytes.
  Missing switch initialization can leave bytes unknown even after a write.
  The `known` and `switches` masks use [a2ext_shadow.h](../a2ext-lib/include/a2ext_shadow.h).
  A dump reflects the latest processed block, even with a frozen trace.
- Run `python3 tools/smoke.py` for synthetic paired-block replay and a
  pseudo-terminal test of the C console and Python client. The earlier
  [slot 7 UART retest](../../docs/VERIFICATION.md#slot-7-uart-retest)
  confirmed two-way traffic while tracing. Sustained DMA throughput and
  signal timing remain open.
- `uart_drops` counts events dropped by the shared callback queue, including
  reset events. Compare successive snapshots to detect new losses.
