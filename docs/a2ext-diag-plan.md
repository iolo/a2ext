# a2ext-diag — Cooperative Apple II debug bridge

Discussion draft · 2026-12-24

## Starting point for the next session

The a2pico chat demo has served its purpose. Retire the chat interface and
use the slot ROM to let the Apple II CPU perform diagnostic operations for
the Pico. Keep the bidirectional mailbox concept. The existing `send` and
`recv` commands and their wire format need no compatibility guarantee.

The [slot 7 UART retest](VERIFICATION.md#slot-7-uart-retest) confirmed
two-way text on an Apple IIe after responder timing changes. Keep this
working terminal as a baseline while discussing the replacement. Use
the same register trace and miss counters to check the first transaction.

This is a proposal for discussion. No agent commands have been implemented.

## Division of work

| Component | Responsibility |
|---|---|
| PC terminal or [Python CLI](../tools/a2ext_debug.py) | Issue commands, display results and eventually transfer files |
| RP2350 | Parse commands, serve ROM, manage transactions and timeouts, capture bus activity and maintain shadow memory |
| 6502 slot ROM | Identify itself, execute a small set of operations through the host CPU, return results and handle Escape |

Keep one universal UF2 and one console. Capture starts immediately, the
ROM defaults to off, and KEY is unnecessary. Preserve automatic model
detection and manual override. Keep `CnA0G` as an independent expansion
ROM probe that can run before the agent or mailbox works.

The agent is cooperative. It only services requests while the Apple II is
running its code. A watch records a bus access without stopping the CPU.
Arbitrary suspension, transparent breakpoints and single-stepping are
outside this plan.

## Proposed session

1. On the Pico console, issue `rom on`. Verify stable slot reads and the
   expansion probe on new hardware. Use the actual slot number for `n`.
2. Enter `Cn00G` in the Apple Monitor or `PR#n` from BASIC. The Apple II
   displays the slot, agent version and Escape instructions.
3. Check `status`. Report ROM availability and agent readiness separately.
   A running responder alone cannot establish that the 6502 is listening.
4. Arm a write watch on a known scratch byte, write through the agent,
   inspect the trace, and compare a CPU read with the shadow. Restore the
   original byte. This is the first end-to-end diagnostic demonstration.
5. Issue `exit` or press Escape on the Apple II. Confirm return to the
   caller before disabling the ROM. Never withdraw code under execution.

## Roadmap

### 1. Establish reliable communication

Start with a minimal 6502 loop and one request at a time. Define the
mailbox register layout, ready flags, protocol version, request identifier,
length, completion status and reset behavior. Keep text parsing on the
Pico. Use a bounded handshake and a known byte pattern in both directions.

Trace the actual slot fetches and register accesses. Separate a failed
entry from a missing request, stale reply or missed read. Check the
responder's drive and miss counters alongside capture overflows.

**Done when** both entry paths establish a fresh session, repeated transfers
preserve byte order, and Escape, host reset and a missing agent leave the
Pico console responsive. A late reply must never complete a newer request.

### 2. Read and write memory

| Proposed command | Meaning |
|---|---|
| `peek 0300` | Read one byte through the Apple II CPU |
| `poke 0300 FF` | Write a byte through the CPU |
| `read 0800 100` | Read a range, with a decimal byte count |
| `write 0300 A9 00 60` | Write a sequence of hexadecimal bytes |
| `dump main 0300 1` | Existing passive lookup of observed writes, available without the agent |

Start with explicitly reserved scratch RAM. Define which bank is visible
and which addresses the agent uses before allowing wider access. Exclude
I/O and ROM initially. Reads of soft switches can change machine state.
Reject wraparound and partial requests. Never silently replay a write
after a timeout.

**Done when** a known pattern can be written, read back and restored, and
the trace identifies the expected accesses. Compare shadow bytes only
when capture is continuous and bank selection is known.

### 3. Save entry state and control execution

- `regs` reports the state saved on agent entry. Document which registers
  and flags are meaningful for Monitor and BASIC entry separately.
- `call 0300` invokes a returning subroutine with a defined calling convention.
- `go 0803` transfers control and ends the agent session.
- `exit` restores the caller's state and returns, as does local Escape.

Define ownership of zero page, stack space, vectors, soft switches and
C800 selection. A nonreturning call can leave the agent unavailable.
The Pico must still accept passive commands and report the timeout.

**Done when** a test routine returns a known result, both exit paths restore
the expected caller state, and an intentional transfer ends readiness
without losing the debugger.

### 4. Transfer binaries and automate diagnostics

Add bounded upload and download operations to the CLI, with explicit load
address, length, progress and readback verification. Build repeatable tests
for mailbox traffic, memory round trips and shadow comparisons. Defer BASIC
program handling until raw binary transfer is reliable.

**Done when** a test binary makes a byte-identical round trip and interrupted
transfers report the last confirmed range without executing incomplete code.

## Decisions for discussion

1. Can the first handshake fit entirely in each 256-byte slot page, leaving
   expansion ROM mapping out of the initial diagnosis?
2. Should the agent poll the existing data and status registers or use
   additional slot offsets for command and completion signals?
3. Which RAM locations and bank mappings can the agent safely borrow on
   II/II+ and IIe, and how should it restore them?
4. How should `rom off` behave while the agent is busy or unreachable?
   A timeout alone does not prove the CPU has left the ROM.

## Verification and references

Run [6502 emulation](../tests/test_demo_rom.py) for slots 1–7, protocol
replay and [software checks](../tools/smoke.py). Validate the same UF2 on
II+ and IIe hardware with concurrent capture, a non-7 slot, repeated entry
and exit, and a reset during a request. Record hardware evidence separately
from simulation.

Start with the [current console](../fw/a2ext-diag/README.md),
[6502 ROM](../fw/a2ext-diag/firmware.S), [responder](../fw/a2ext-diag/bus.c),
[mailboxes](../fw/a2ext-diag/mailbox.h) and
[bench notes](VERIFICATION.md#combined-diagnostics).
