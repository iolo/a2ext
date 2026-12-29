# Stock-module power bring-up

Status: **NOT RUN on physical hardware**. P3 is a hobby prototype with a simple
slot supply and direct bus; it does not include automatic source switching or
complete power isolation. These are practical bring-up checks, not certification.

## Intended use

- Installed: slot pin 25 supplies F1/D1/VSYS at module H1.2; USB is disconnected.
- Flashing: remove the card from the host and use ordinary USB/BOOTSEL. U2 is
  intact and USB supplies module power. No external fixture is required.
- Off-host video bench test: supply 5 V/GND at slot 25/26, USB disconnected.
  HDMI +5V_DB is on the slot F1/F2 branch before D1 and is not supplied by USB.
- H1.1/VBUS is NC on the carrier. D1 blocks module-to-slot reverse current;
  it does not prove that the unspecified on-module U2 blocks current toward USB.
  Do not attach USB to an installed card or combine USB with fixture power.
- Do not hot-plug the card or apply a live bus to an unpowered module. Direct
  bus pins require powered IOVDD at 3.3 V; GPIO40-47 remain daughterboard-only.

## Basic checks

With power off, check diode band/pad 1, socket orientation, ground continuity,
and absence of supply shorts. Confirm all stock module parts remain intact and
U7 is absent. A DMM and a current-limited bench supply are useful for first power.

| Check | Expected observation |
|---|---|
| USB BOOTSEL outside the host, no fixture | Boot drive enumerates; module 3.3 V is present |
| USB alone | No slot/HDMI +5 V supplied through D1; no unusual heating |
| Slot/fixture supply alone | Module 3.3 V and daughterboard +5 V are present |
| RUN button | Module resets and recovers |
| KEY/LED demonstration | KEY lights LED without grounding a host data line |
| Normal module/daughterboard load | Reasonable current and temperature; no excessive fuse/diode drop |

If a scope is available, inspect startup/shutdown and brownout behavior along
with representative bus pins. Slot powering alone does not prove timing during
supply ramps. Do not deliberately overvoltage unpowered inputs to test damage.
Investigate resets, excessive heating, unstable rails or unexpected back-feed
before host use. External UART/IDC devices should not drive an unpowered card.

Record actual observations and board/module identity in
[hardware-results.csv](../../docs/hardware-results.csv), PWR-01/PWR-02. All such
results are currently NOT_RUN. A successful ERC/DRC or firmware build is not a
measurement of these behaviors.

## JP2 bench check

The patched prototype passed the standalone blink test. Repeat on the
fabricated P3-JP2 board before treating that layout as verified.

1. With power disconnected and M1 removed, check approximately 4.7 kΩ
   between J2 pins 15 and 16 with JP2 open. Close JP2 and check approximately
   1 kΩ between pins 15 and 17. A direct short requires correction.
2. Fit M1 and use the standalone JP2 blink firmware off-host on USB power
   alone. Disconnect power before changing the shunt.
3. Confirm repeated single flashes open and double flashes closed. Three
   flashes indicate mixed samples. The test takes 64 samples with internal
   pulls off, then drives the LED. It does not exercise either serial port.
