# Slot ROM demo

One image provides USB CDC stdio, the 6502 slot ROM and expansion ROM,
terminal registers, IRQ/NMI and the selection LED. The responder starts
without waiting for a USB terminal. The bus core waits for 32 PHI0 edges
with /RES high before enabling PIO. The console remains available while it waits. It runs from SRAM at an experimental
252 MHz, above the RP2350 rating. Review the [bus timing limitations](../a2ext-lib/README.md)
and [hardware checks](../../docs/HARDWARE-VALIDATION.md) before host use.

## Build and flash

With the [firmware dependencies](../README.md) installed, including ca65,
ld65 and the SDK's TinyUSB submodule, run from the repository root

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target a2ext-demo -j4
```

Power off the Apple II and remove the card before connecting USB. Flash
`build/a2ext-demo.uf2` via BOOTSEL. Open the USB serial port with DTR
enabled to see `a2ext demo (slot ROM v2, Ctrl-T for status)`. Press Ctrl-T for status without Enter.

**Disconnect USB before installing the card.** The stock module's power
isolation is unverified. For installed operation the same firmware mirrors
the terminal on IDC UART at 3.3 V, 115200 8N1. Connect adapter RX to pin 1,
TX to pin 2 and ground to pin 16. Leave adapter power disconnected.

## Slot 7 monitor test

With slot ROM mapped in, enter each command separately.

| Command | User LED | Expected response |
|---|---|---|
| `CFFF` | Off | Card releases expansion ROM |
| `C700` | On | `A9` |
| `C700.C707` | On | `A9 F0 A2 FD 85 36 86 37` |
| `C710.C712` | On | `20 72 C7` (JSR to the slot-local banner routine) |
| `CFFF` | Off | Card releases expansion ROM |

The LED shows selection. Check the bytes separately to confirm delivery.
The latch stays set across other slot-page accesses until $CFFF, reset or
responder shutdown. Always access `$CFFF` before selecting a new expansion ROM.
A continuously blinking LED means the responder shut down. The console
reports the fault automatically. Use Ctrl-T in PuTTY over USB or UART for a fresh status line.
The demo consumes Ctrl-T locally. The demo ignores KEY. The LED shows only selection and faults.
On P3, SW3 connects through R16 to GPIO23. The earlier P2 layout used
GPIO23 for D5 and GPIO25 for D7 and is incompatible with this firmware.

### Cold start and expansion ROM check

Use the IDC UART described above. Cold-start the IIe without pressing Pico
RST, then press Ctrl-T. Check for `bus=running` and advancing `cycles`.
Start with read-only dumps. Compare Ctrl-T before and after repeating
`C7A0.C7AD`. Expect the following bytes every time.

```text
C7A0- A9 C7 8D F8 07 2C FF CF
C7A8- AD 00 C8 20 DA FD
```

If the bytes vary, `missed` increases, or a fault appears, stop at the
read-only test. The old probe has `A2 07` at C7A8 and can unbalance the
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
of the reply counters below. `res_n=0` means host reset is asserted.
Pico RST clears all counters.

### Slot-page counters

Compare status before and after `C700.C707` in the Monitor, without cycling power.
The second line of Ctrl-T shows delayed observations from the slot pages. A normal eight-byte dump adds eight or more C7xx cycles and
slot selects. If only `c7` rises, check slot ROM mapping and the /IOSEL
path (J1 pin 1 to M1 H1.26). If only `iosel` rises, inspect `last_iosel`
for an unexpected address. Ignore last-sample fields for zero counters.

| Field | Meaning |
|---|---|
| `cycles` | Completed paired bus samples. A stationary count with no fault warrants checking PHI0 (GPIO22). |
| `c7`, `iosel` | Counts of C700–C7FF cycles and /IOSEL on C100–C7FF outside reset. |
| `last_iosel` | Address on the most recent /IOSEL assertion. |
| `last_c7`, `read`, `reset`, `slot_select` | Latest C7xx address and control signals. A selected read should show 1, 0, 1 respectively. |
| `rom_reads` | Selected reads at the delayed sample. If cycles advance but this stays flat, check slot mapping, /IOSEL (GPIO20), R/W and /RES. |
| `queued` | Selected ROM reads for which core 1 submitted a tagged candidate. |
| `driven` | PIO enabled output for the ROM byte, reported in the same cycle. This cannot confirm CPU sampling. |
| `missed` | Selected ROM reads without a PIO drive result. |
| `late_xor` | Last nonzero difference between the two late samples. Bit n is GPIO n. Differences on unused inputs are recorded without stopping. |
| `selected` | Current C800 ownership. |
| `fault` | Startup failure, overflow, mismatched samples or `none`. |

Off-host USB verifies the console. Unconnected bus pins can float,
so off-host counts and faults do not diagnose installed operation.

## Terminal

The 4096-byte image contains seven slot pages and shared banner data at
`$C800`. All executable demo code stays in the selected slot page. Before
each banner read, the demo accesses `$CFFF` and fetches its next instruction
from the slot page to reselect expansion ROM. This lets COUT return to
the demo even if the IIe changes the expansion mapping. On an enhanced
IIe, `A5 25 8D FB 05 A4 24 CC` at `$C850` identifies internal firmware.

After checking ROM reads, use `C700G` in the Monitor or `PR#7` from BASIC.
Press Escape on the Apple II keyboard to return. Register offset 0 transfers a byte.
Offset 1 reports RX-ready in bit 6 and TX-ready in bit 7. Poll the corresponding
ready bit before each transfer. An empty read can discard a byte arriving
during the same cycle. Writing offset 1 releases IRQ/NMI. Serial ESC asserts IRQ and Ctrl-N asserts NMI. Install
appropriate interrupt handlers before sending either. Reset releases both
lines and C800 ownership. The inter-core FIFOs and USB console can drop
bytes under load.

`firmware.S` and `firmware.cfg` derive from Oliver Schmidt's a2pico demo.
The original MIT notices are preserved and the banner is adapted to a2ext.
