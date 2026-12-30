# a2ext-ssc — From a bare carrier to a network modem

Roadmap · 2026-12-25 · [Discussion memo](docs/a2ext-ssc-memo.md)

**v1 succeeds when an Apple IIe in slot 2 can exchange text and a binary
file with a PC through the stock carrier.** Use an internal loopback for
standalone checkout and UART0 for installed PC tests. Neither requires a daughterboard.
The later milestone is dialing a BBS from an unmodified terminal program.

## v1 status

Implemented on the stock carrier. The enhanced IIe in slot 2 passed
Card Cat identification, SSC ROM entry, 32 KiB loopback and bidirectional
UART tests. ADTPro transferred a disk image with the initial build.
The revised build passed serial bootstrap after adding baud switching.
See [verification](docs/VERIFICATION.md#ssc-v1) for the separate runs and
[open checks](TODO.md) for the remaining qualification work.

These results predate the [dual CDC retest](docs/JP2-TESTS.md).
The shared library now provides CDC1 debug and routes SSC payload via
CDC0 with JP2 open or UART0 with JP2 closed.

## Wi-Fi prototype · 2026-12-30

[AT-5](hw/a2ext-ssc/README.md) connects P3 UART0 directly to a socketed
ESP32-C3 SuperMini running stock ESP-AT. Apple software issues ESP-AT
commands. The SSC firmware stays unchanged. The archived D.2 selector
design remains on `feature/ssc-layout-d2`.

The assembled AT-3 worked in the builder's test, but the UART LEDs were
barely visible. AT-4 removes both indicators and their resistors while
keeping the same connectors, mounting holes and antenna cutout.
AT-5 adds parallel male and female 1×4 headers for standalone UART testing.
Check F2 under Wi-Fi load, module and spacer fit, then the slot 2 AT test.
Steps 6 and 7 below describe an earlier Hayes modem proposal. They are
outside the AT-5 design. A Hayes-compatible BBS session remains unverified.

## What to port

Start from Oliver Schmidt's [Super Serial Card at 4ddb403](https://github.com/oliverschmidt/super-serial-card/tree/4ddb4036aafdb6476e06345adfc6f220cf88d5fc).
Its [board.c](https://github.com/oliverschmidt/super-serial-card/blob/4ddb4036aafdb6476e06345adfc6f220cf88d5fc/board.c)
and original SSC ROM define the first compatibility target. It implements
polling, printer-mode switch defaults and data-width masking. It has no
baud clock, hardware handshake or interrupts. Document these limits in v1.
The a2ext UART implementation extends this behavior with control-register
rate selection for ADTPro. Configure the PC to match the selected rate.

Keep the Apple-facing behavior. Replace the A2Pico bus interface with
a2ext PIO and use the shared binary data channel.
[Carrier power instructions](hw/a2ext-carrier/README.md#power-and-flashing)
require USB disconnected while installed. Use native CDC in the host only after a
separate power-path review and bench qualification. The upstream USB power
switch instruction is specific to A2Pico.

## v1 — No daughterboard

### 1. Freeze the reference and build inputs

- Create `fw/a2ext-ssc/` with a provenance note, MIT notice for reused
  code and an entry in [attribution](docs/ATTRIBUTION.md). Record the pinned
  source revision. Check ROM redistribution separately from the C license.
- Accept a local `341-0065-A.bin` via `A2EXT_SSC_ROM`. Check 2,048 bytes
  and SHA-256 `4fa1323ba31f4bd562486838397b7744257c126806766e360876720daca6e2aa`.
  Until distribution is settled, keep the ROM and containing UF2 local.
- Add an optional CMake target using `a2ext-lib`, the shared clock policy
  and `a2ext_firmware_outputs`. Skip it if no ROM was supplied. Reject an
  explicitly supplied bad image. Keep host tests runnable with synthetic ROM data.

**Pass when** the existing four targets still build without SSC inputs,
a bad image fails clearly and a valid image produces `build/a2ext-ssc.uf2`.

### 2. Test the Apple-facing model on the host

Write portable C and table-driven tests before enabling bus outputs.
For slot n, the device base is $C080 + 16 × n ($C0A0 in slot 2).

| Offset | Read | Write |
|---|---|---|
| +1, +2 | DIP bytes $EE, $70 | Ignore |
| +8 | RX byte | TX byte |
| +9 | Bit 3 RX available, bit 4 TX space | Programmed reset, command &= $E0 |
| +A | Command | Store command |
| +B | Control | Store control, bits 6–5 select 8/7/6/5 bits |
| Other | Leave bus released | Ignore |

- Mask both directions. Test empty reads, full writes, wraparound and
  reset during traffic. Define empty reads as zero and count discarded
  full writes as deliberate edge-case policies. Physical reset clears
  queues, registers and ROM ownership and restores eight bits.
- On selected $CnXX access latch expansion ownership. Return ROM
  $700–$7FF on slot reads and $000–$7FE on owned $C800–$CFFE reads.
  Release on $CFFF read or write without driving it. Exercise slots 2 and 7,
  unrelated selects, reset and another card taking over after release.

**Pass when** host replay covers every offset, both reset paths, all four
widths and the first and last byte of each ROM window.

### 3. Bring up the responder with internal loopback

- Adapt the [Mockingboard responder](fw/a2ext-mb/README.md) cycle
  tagging and late write sampling. Gate replies on physical /DEVSEL,
  /IOSEL or owned /IOSTRB, R/W, PHI0 and /RES. Commit RX consumption
  only after confirmed drive. Release on fault and keep /IRQ released.
- Core 1 owns the bus and registers. Core 0 moves bytes between bounded
  single-producer/single-consumer queues. Start with TX echoed to RX.
  Keep USB, logging, blocking calls and flash writes out of bus service.
- Supply a short Apple-side checkout that polls status with timeouts,
  writes known patterns and checks returned bytes. Include $00 and $FF.
  Count missed replies, queue drops and responder restarts.

**Pass when** fixture checks show timely data drive and release, the IIe
reads the correct ROM and DIP bytes, loopback survives reset and repeated
runs record zero misses or drops. Repeat in a second slot.

### 4. Connect the PC and qualify v1

- Select standard SSC or loopback at build time. Close JP2 for UART0. Dedicate UART0 to payload,
  including control bytes. Use a 3.3 V USB-to-TTL adapter on the PC.
  Wire the adapter with power off. Adapter RX goes to IDC1, TX to IDC2 and ground to IDC16 or 20.
  Leave adapter power disconnected and the module USB port empty.
- Start at 115200 8N1. Follow the [SSC rate selections](fw/a2ext-ssc/README.md#adtpro-bootstrap)
  for ROM commands and ADTPro. With no RTS/CTS, use paced PC sends or an
  acknowledged block protocol. Count UART errors and queue overflow.
  A slow reader must never stall the bus. Test a deliberate overload
  separately and verify recovery. Keep counters accessible via debugger.
- Follow the [upstream smoke test](https://github.com/oliverschmidt/super-serial-card/tree/4ddb4036aafdb6476e06345adfc6f220cf88d5fc#getting-started)
  at 9600 with `PR#2`, `IN#2`, Ctrl-I, then `1D` at the SSC prompt. Check text
  both ways. Restore eight-bit mode for binary tests.
- Try ProTERM with a polling SSC driver if available. Record exact version,
  driver and settings. If it needs IRQ or modem lines, capture the first
  failing access for step 5. Use a polling Apple test program and a PC
  script for repeatable transfers independent of terminal support.

**Pass when** both ends verify the same 32 KiB pattern spanning all byte
values in both directions, with zero unexpected drops, including a fresh
transfer after reset. Add replay to `tools/smoke.py` and record build hash,
host, slot, pacing, throughput and compatibility limits in
[verification](docs/VERIFICATION.md). Qualify II/II+ separately.

## After v1 — Dial a BBS

### 5. Close measured compatibility gaps

Keep the fast polling profile. Add a communications profile based on
terminal traces and a documented 6551 reference. Separate transport queues
from the receive register. Test character pacing, unread-byte overrun,
TX empty timing, DCD/DSR/CTS, DTR hangup and interrupt clearing. Gate
open-drain /IRQ by switch and command settings. Verify release on reset.
Advance when the chosen unmodified terminal can send and receive reliably
and the v1 suite still passes. Add diskless setup only once settings stabilize.

### 6. Prove the modem over UART before designing hardware

Run the Hayes parser on RP2350. Use a small PC helper over UART0 for
open, data, close and connection events with explicit framing. Reuse this
socket interface for either network module. Keep raw v1 UART a separate mode.

Test `AT`, `ATDT host:port`, `CONNECT`, guarded `+++`, `ATO`, `ATH`,
`NO CARRIER`, timeout and remote close against a local TCP server. Verify
literal pluses and binary bytes survive. Add Telnet negotiation and IAC
escaping as an explicit mode. Require a clean redial and a successful
terminal session before committing to a PCB.

### 7. Prototype one network path at a time

| Option | First experiment | Decision criteria |
|---|---|---|
| ESP32-C3 Wi-Fi | Replace the PC helper with a UART socket service | Reuse framing, measure burst current, test provisioning, reconnect and antenna clearance |
| W5500 Ethernet | Implement the same socket operations over SPI | Validate pin mux, chip select, reset, link detection, DHCP/DNS and jack clearance |

Start with ESP32-C3 for the memo's Wi-Fi demo. W5500 can ship independently.
Before wiring either, check [pin assignments](hw/pinout.json), voltage,
power budget, regulator headroom, reset sequencing and mechanical fit.
Reserve UART0 for the C3 when present. Keep credentials out of logs.
Test sustained bursts, blocked receivers, network loss and Apple reset.
Consider a combined board only after both paths pass independently.

**Finish when** the Apple II can dial a controlled BBS, exchange data,
hang up and redial with the PC removed. Record the wiring and power
measurements before laying out the daughterboard. The optional Codex
bridge remains a separate PC application.
