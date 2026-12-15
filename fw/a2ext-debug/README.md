# a2ext-debug

Passive bus recorder for the P3 carrier and stock WeAct RP2350B. The Apple II
keeps running. All Apple bus pins stay inputs. This firmware replaces the
demo while installed, so it supplies no slot ROM, IRQ, NMI or CPU control.
Use it to inspect accesses by the host or another card. There is no stepping,
breakpoint, register inspection or active memory access.

## Build and connect

From the repository root with the [firmware toolchain](../README.md) installed,
set `PICO_SDK_PATH` and use a Release build. Select `-DA2EXT_APPLE_MODEL=IIPLUS`
for an Apple II or II+. The default is IIe. The debugger needs neither ca65
nor TinyUSB.

```sh
cmake -S . -B build/live -DCMAKE_BUILD_TYPE=Release
cmake --build build/live --target a2ext-debug -j4
```

Turn off the Apple II and remove the card before connecting USB for BOOTSEL.
Copy `build/live/a2ext-debug.uf2` to the boot drive. Disconnect USB before
reinstalling the card. Never hot-plug. With power off connect a 3.3 V TTL
UART adapter to IDC pin 1 (adapter RX), pin 2 (adapter TX) and 16 or 20
(GND). Leave adapter power disconnected. Use 115200 8N1 without flow control.
The console uses only IDC UART, with no KEY button or USB CDC dependency.

## First session on an enhanced IIe in slot 7

In PuTTY, enable local echo if desired. Send one command per line, waiting for
`{"end":true}` before the next one. Ctrl+T also gives status. Alternatively,
close PuTTY and use Python 3 with pyserial on the machine attached to the
adapter. Run `python3 -m serial.tools.list_ports -v` to identify its port.
Set `A2EXT_PORT` or pass `--port` each time. Use the actual adapter path.

```sh
export A2EXT_PORT=/dev/ttyUSB0
python3 tools/a2ext_debug.py status
python3 tools/a2ext_debug.py pins
python3 tools/a2ext_debug.py watch r C700 C7FF
```

At the Apple Monitor enter `C700.C707`. Check the trace for a final read
at C700 with `iosel=1` if slot ROM is selected. Ignore the displayed byte
values on an empty or passive slot. **Do not run C700G or C7A0G with the
debugger installed.** There is no executable ROM on this card.

```sh
python3 tools/a2ext_debug.py status
python3 tools/a2ext_debug.py trace 16
```

To see just the selected address range across a longer session, issue
`arm r C700 C7FF`, repeat the Monitor command, then issue `trace 8`. To
wait automatically for a write, start the following command before the host
performs it. A timeout leaves the device watch in place until it triggers,
loses continuity or is replaced.

```sh
python3 tools/a2ext_debug.py --wait 30 --rows 16 watch w 0400 07FF
python3 tools/a2ext_debug.py dump main 0400 16
```

## Commands

Addresses are hexadecimal without prefixes. Counts are decimal. Matching
is inclusive. Use `r`, `w` or `rw`. Commands ignore case.

| Command | Result |
|---|---|
| `help` | Short syntax list |
| `status` | State, filter, cycle and block counters, epoch, overflows, resets, dropped callback events, switch masks and retained count |
| `pins` | Instantaneous GPIO levels, independent of PHI0. Fields ending in `_n` are active low. Slot 7 SYNC is composite sync |
| `arm` or `arm r C000 C0FF` | Clear history and start rolling over all samples or only matches. Omit the last address for one address |
| `watch rw CFFF` | Clear history and collect all cycles through the first matching non-reset cycle. The match is the final entry. Accepts a range like `arm` |
| `trace 32` | Freeze a rolling history and return its newest N entries in chronological order. Default 32, maximum 8192. A pending watch stays armed. Frozen results can be read repeatedly |
| `dump aux 0300 16` | Snapshot 1–64 shadow bytes in main or aux below C000. Unknown bytes appear as `??`. II/II+ supports main only |

The CLI prints one JSON object on success. A trace includes a `trace` array.
Protocol errors and timeouts exit nonzero. The default reply timeout is five
seconds. Allow about 100 seconds for a full UART transfer with
`python3 tools/a2ext_debug.py --timeout 100 trace 8192`. Let outstanding
transfers finish before reconnecting. The client sends `ping` with eight
random hex digits and checks the version 1 echo before issuing a command.
On the wire, replies are newline-separated JSON objects, with a header,
the declared number of trace rows if any and a final `{"end":true}`.

## Interpreting the evidence

- Core 1 validates paired PIO0/PIO2 DMA blocks of 1024 cycles. Commands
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
  pseudo-terminal test of the C console and Python client. Actual DMA
  throughput, signal timing and installed UART operation need a bench test.
