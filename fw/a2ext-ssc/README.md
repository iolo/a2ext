# a2ext-ssc v1

Polling Super Serial Card for the bare P3 carrier. Start with an Apple IIe
in slot 2. Both variants use the [shared clock](../../docs/clock-policy.md)
and need no daughterboard. [Software results and remaining bench tests](../../docs/VERIFICATION.md#ssc-v1).

## JP2 serial transport

Both USB ports enumerate with JP2 open or closed. Assert DTR on ports
in use. Send `?` to CDC1 (interface 02) for transport, emulated baud,
fault, reset epoch and errors. Debug stays on CDC1 throughout.

- Open selects CDC0 (interface 00) for raw binary data. USB line coding
  does not pace transfers. No banner or newline conversion is applied.
- Closed selects UART0 on J2 for data. Use this for the installed tests
  below and keep module USB disconnected in the Apple II.
- Internal loopback leaves both data paths idle and retains CDC1 debug.

See the [test procedure](../../docs/JP2-TESTS.md).

## Build

The register map, switch defaults, width masks and ROM mapping follow
[Oliver Schmidt's board.c](https://github.com/oliverschmidt/super-serial-card/blob/4ddb4036aafdb6476e06345adfc6f220cf88d5fc/board.c)
at revision `4ddb4036aafdb6476e06345adfc6f220cf88d5fc`. See the
[MIT notice](LICENSE) for the source. The Apple 6502 ROM has separate
provenance. Keep the ROM and firmware containing it local pending resolution
of redistribution rights. CMake checks the local 2,048-byte `341-0065-A.bin`
against SHA-256 `4fa1323ba31f4bd562486838397b7744257c126806766e360876720daca6e2aa`.
Omit the path in a fresh build or pass `-DA2EXT_SSC_ROM=` to skip SSC.

From the repository root with the [firmware dependencies](../README.md)
and PICO_SDK_PATH set, use separate output directories.

```sh
rom="$PWD/build/ssc-local/341-0065-A.bin"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DA2EXT_SSC_ROM="$rom" -DA2EXT_SSC_LOOPBACK=OFF
cmake --build build --target a2ext-ssc -j4
cmake -S . -B build/ssc-loop -DCMAKE_BUILD_TYPE=Release -DA2EXT_SSC_ROM="$rom" -DA2EXT_SSC_LOOPBACK=ON
cmake --build build/ssc-loop --target a2ext-ssc -j4
python3 tools/smoke.py --firmware-from build
```

Install py65 for the optional 6502 execution tests. With ca65 and ld65,
both builds also emit `ssc-checkout.bin`. To make a fresh ProDOS data
disk with a2kit, use an unused output name.

```sh
a2kit mkdsk -o prodos -v SSC -t po -k 5.25in-apple-16 -d build/ssc-checkout.po
a2kit put -d build/ssc-checkout.po -t bin -a 3072 -f CHECKOUT < build/ssc-checkout.bin
a2kit get -d build/ssc-checkout.po -t bin -f CHECKOUT | cmp - build/ssc-checkout.bin
```

## First checkout

1. **Keep module USB disconnected while installed.** Turn off the Apple,
   remove the card and follow the [carrier flashing instructions](../../hw/a2ext-carrier/README.md#power-and-flashing).
   Start with `build/ssc-loop/a2ext-ssc.uf2`. Leave the adapter disconnected.
   Check timing on a fixture before qualifying active reads on the IIe.
2. In slot 2, check `PRINT PEEK(49313),PEEK(49314)` for 238 and 112.
   Start ProDOS BASIC.SYSTEM with local screen and keyboard after a reset.
   Mount the nonbootable data disk and enter `BRUN /SSC/CHECKOUT`.
   Alternatively, `BLOAD /SSC/CHECKOUT` loads the program at $0C00.
   Enter `CALL 3072` to run it. Keep $0C00–$0FFF free.
   Expect `SSC CHECKOUT - SLOT 2` before the first card access, one dot
   per 2 KiB, then `PASS` after 16 dots. Allow about seven seconds at 1 MHz.
   `TX TIMEOUT` means no transmit space, `RX TIMEOUT` means no reply,
   and `DATA MISMATCH` means the reply differed. If the banner is absent,
   check local output with `PRINT "TEST"` and check `PEEK(3072)` for 76
   after BLOAD. Repeat after Ctrl-Reset. For another slot, reassemble with
   `ca65 -D SLOT=7 fw/a2ext-ssc/checkout.s -o build/slot7.o` and
   `ld65 -t none -S 0x0c00 build/slot7.o -o build/slot7.bin`.
3. Flash `build/a2ext-ssc.uf2` off-host. With power off, close JP2 and wire a **3.3 V TTL**
   adapter RX to IDC1, TX to IDC2 and ground to IDC16 or IDC20. Leave
   adapter power disconnected. Use 8N1 and no flow control. UART0
   carries only payload. Disable local echo and newline conversion.
4. For text set the PC terminal to 9600 and try `PR#2`, `IN#2`, Ctrl-I and uppercase `1D` at the
   `APPLE SSC:` prompt. Check text both ways. Close the terminal and
   reset to local I/O before binary tests. Stop PC sends during reset.
5. CHECKOUT selects 115200. Close other serial clients, reset the IIe
   and mount the SSC disk.
   Run `python3 tools/ssc_check.py /dev/ttyUSB0` with pyserial, then
   `BRUN /SSC/CHECKOUT` within 30 seconds. Run only CHECKOUT while the
   helper is listening. Require both PC verification and PASS on the
   Apple. The checkout sets eight-bit mode and exchanges 256 blocks of
   128 bytes, covering every byte value. Repeat after reset.

## ADTPro bootstrap

Close JP2 on the standard build for UART baud switching. The earlier fixed-115200 build
passed a disk image transfer with the client already loaded, but failed
the initial bootstrap. The user confirmed successful bootstrapping on the
revised build. See the [hardware record](../../docs/VERIFICATION.md#ssc-adtpro-compatibility).

1. Close the Python helper and any terminal. In ADTPro select Serial,
   normal speed 115200 and bootstrap speed 9600. Disable hardware flow
   control. Select Bootstrapping → ProDOS → Speediboot.
2. Start the IIe at the BASIC prompt before DOS or ProDOS loads. Type
   `IN#2` and press Return. Use **Ctrl-I** for this firmware's printer-mode
   ROM, even if the server suggests Ctrl-A. At `APPLE SSC:` enter
   `14B` and press Return.
3. Confirm the server dialog. Watch for the initial text, then the
   bootstrapper's slot detection and ProDOS load. Speediboot selects
   115200 itself. Leave the server in control of the port.

| Apple operation | Control byte | UART baud |
|---|---|---:|
| Physical reset or CHECKOUT | $00 | 115200 |
| SSC ROM initialization or `14B` | $1E | 9600 |
| `10B` | $1A | 2400 |
| `15B` | $1F | 19200 |
| ADTPro high-speed driver | $10 | 115200 |

Only the low nibble selects speed. Other selectors retain the original
115200 fallback. Bits 6–5 still determine the payload mask. UART0
stays at 8N1. The PC terminal must match the selected rate. Core 0 drains
queued TX bytes at their original rates before switching the UART, even
when a control write is followed only by incoming data. See the
[ADTPro source and verification notes](../../docs/VERIFICATION.md#ssc-adtpro-compatibility).

## UART troubleshooting

Use the current 708-byte CHECKOUT from the [build steps](#build) for diagnostic output.
`RX BEFORE TEST` means the Apple already had input before sending its
first block. Reset the Apple and restart the helper. A pattern mismatch
reports the first differing byte on the side that detected it. Block
and byte indexes are hexadecimal and start at zero. Save both outputs.
LOOP32 sends a byte before checking status and can disturb an active
UART test. Use LOOP32 only with the internal loopback firmware.

To isolate burst-related problems, try
`python3 tools/ssc_check.py /dev/ttyUSB0 --paced`. It sends the same
verified pattern with a 1 ms pause after each returned byte. A pass in
this mode only establishes operation with pacing. If using the older
507-byte CHECKOUT, immediately after a pattern mismatch and before
reset, `PRINT PEEK(3442),PEEK(3448),PEEK(49321)` reads the zero-based
block number, expected byte and current status in decimal. These RAM
addresses are specific to that binary.

## Applesoft loopback for slot 2

[LOOP32](loop32.bas) extends the single-byte PEEK/POKE test. Use the
loopback UF2 and reset to local keyboard and screen first. No adapter is
needed. Save any BASIC work before loading the test. Either type the
listing into an empty program and enter `RUN`, or mount the ProDOS data
disk `build/ssc-loop32.po` under BASIC.SYSTEM and enter the following command.

```basic
RUN /SSC/LOOP32
```

Expect `SLOT 2 LOOPBACK 32K` followed by one dot per 256 bytes. Each
block sends 0 through 255 one byte at a time. The program checks status
16 before each write and 24 before each read. Allow about five seconds
per dot and eleven minutes for all 128 dots at 1 MHz. Success prints
`PASS 32768 BYTES`. On failure, record the actual status or returned
value and the block and byte numbers. The byte number is the expected
data value. Reset before retrying so the RX queue starts empty.

For the faster 128-byte burst test, use `BRUN /SSC/CHECKOUT` on the
same disk. The two programs test different traffic patterns.

To rebuild the combined disk from a fresh CHECKOUT disk, run these commands.

```sh
a2kit verify -t atxt < fw/a2ext-ssc/loop32.bas
a2kit tokenize -t atxt -a 2049 < fw/a2ext-ssc/loop32.bas > build/loop32.atok
cp build/ssc-checkout.po build/ssc-loop32.po
a2kit put -d build/ssc-loop32.po -t atok -f LOOP32 < build/loop32.atok
a2kit get -d build/ssc-loop32.po -t atok -f LOOP32 | cmp - build/loop32.atok
```

## Binary files

Use a free main RAM range starting at $1000. The maximum is 32 KiB,
through $8FFF. Keep BASIC programs, variables and other live data out of
the program and transfer areas. Load the binary with `BLOAD /SSC/CHECKOUT`
before starting the PC command. Then enter the corresponding Apple call.

| PC command after `python3 tools/ssc_check.py PORT` | Apple call | Result |
|---|---|---|
| `--send input.bin` | `CALL 3078` | Overwrites RAM from $1000 with 1–32768 file bytes |
| `--receive copy.bin --size 32768` | `CALL 3075` | Saves the specified byte count from $1000 to a new PC file |

Use the exact input length on return and compare with `cmp input.bin copy.bin`.
The receiving side echoes each block for comparison. A failed upload may
leave partially changed RAM. Reset both ends before retrying. No file is
automatically executed or written to Apple disk.

## Implementation limits and fault checks

Core 1 uses the diagnostic PIO responder and packed replies. Physical
selects gate the tagged candidate. Only a confirmed read consumes a queued
byte. Slot accesses select the last ROM page, owned $C800–$CFFE reads
use offsets $000–$7FE, and $CFFF releases ownership. Core 0 services CDC, polls UART0
or echoes internally. A reset handshake discards both software queues.
Bytes already committed to UART hardware can finish transmitting.

The device base is $C080 + 16 × slot. +1/+2 read $EE/$70, +8 transfers
data, +9 reports RX available (bit 3) and TX space (bit 4). Writing +9
clears the low five command bits. +A and +B store command and control.
Control bits 6–5 select 8/7/6/5 bits. Empty reads return zero. Full queues
discard excess writes. Pace PC traffic within the two 256-byte queues.
Only the physical UART rate follows the selected codes. There is no
cycle-accurate 6551 pacing, modem, hardware handshake or IRQ in v1.

Inspect `card.missed`, `card.tx_drops`, `a2ext_data_errors()`
and `ssc_restarts` via debugger. Expect zero during normal tests.
Saturate RX separately with an idle Apple reader, check for drops, reset
and rerun checkout. Counters survive host reset. A lit fault LED means
outputs were released. Recover a bus fault with physical reset. A PIO
setup failure requires a new start.
