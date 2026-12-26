# a2ext-SSC — A wormhole from 1981 to 2026

Discussion memo · 2026-12-16

The fun part would be dialing a BBS from an unmodified Apple II terminal
program over Wi-Fi. As far as the program knows, it's talking to an Apple
Super Serial Card (SSC) and a modem.

## Why this fits a2ext

We got a2ext-vga into daily use without revising either PCB. The carrier
handles the Apple II interface, the daughterboard provides the physical
connections a particular firmware needs, and firmware supplies the behavior.
An SSC would put that split to work with data flowing in both directions.

The idea is to emulate the SSC interface that Apple II software sees and
skip the physical RS-232 port, level shifter and bulky cable. The dozen
MAX3242s can stay in the parts drawer.

## Ideas from the conversation

- **Apple II side.** Share the 6551 ACIA register emulation, status and IRQ
  behavior, DIP switch settings and slot ROM across transports. The VGA
  diskless setup menu might be useful here too.
- **PC connection.** USB CDC could give the host a virtual serial port for
  terminal sessions and file transfers. The PC would be the USB host.
  This is separate from the earlier idea of attaching a USB keyboard to
  the Apple II, with its extra IDC26 cable and 16-pin socket connection.
- **Network connection.** A W5500 over SPI for Ethernet or an ESP32 over
  UART or SPI for Wi-Fi could carry TCP or Telnet sessions. A Hayes-style
  virtual modem could translate a dial command into a network connection.
- **Shared firmware.** Buffer incoming and outgoing bytes and handle flow
  control so the Apple II can talk at serial speeds while the backend
  delivers data in bursts.

An imaginary session on the Apple II

```text
AT
OK
ATDTbbs.example.com:23
CONNECT 9600
```

## The Codex joke that might actually work

What if you could dial `ATDT CODEX` and ask for a hi-res sine wave demo
from the Apple II keyboard? A bridge on the PC could run Codex and send
back an Applesoft BASIC listing. For 6502 assembly, the PC could assemble
the source with ca65/ld65 and transfer the binary for the user to run on
the real Apple II. The Apple II would be both the terminal and the machine
running the resulting program.

## Still open

Which existing programs would make good SSC compatibility checks? How
should a fast network sender interact with 6551 receive timing and overrun
behavior? Can the carrier's native USB connection be used with the Apple II
powered and a PC attached, given the power paths on the stock module?

No transport, daughterboard design or implementation order was chosen.
