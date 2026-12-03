# Remaining hobby bring-up work

P3 replaces the prepared-module design. The implementation now uses a stock
WeAct V1.0 module (primary U6 flash fitted, U7 absent), keeps R16/R19/R14/U2,
exposes KEY/LED on IDC20, and supports USB-powered flashing outside the host.
Hardware, firmware and fabrication checks are recorded in
[VERIFICATION.md](docs/VERIFICATION.md) and [PROGRESS.md](PROGRESS.md).

No assembled card is available in this workspace. These are follow-up bench
checks, not outstanding software deliverables or product-certification gates:

- [ ] Assemble the through-hole boards; verify sockets, diode orientation and continuity.
- [ ] Flash the passive demo using USB/BOOTSEL outside the Apple II, with no fixture; try KEY/LED and UART.
- [ ] Test slot-powered operation with USB disconnected; record actual current, rails and temperature.
- [ ] Compare paired capture with real host traffic, including D6/D7 on GPIO32/33 and induced overflow recovery.
- [ ] Try both video test patterns, then II/II+ and IIe screen modes, reset and redraw.
- [ ] Run capture/video/UART together and record losses or clock/monitor instability.
- [ ] If using active mode, inspect read/release timing and the documented late-enable/reset races.
- [ ] Record observations in `docs/hardware-results.csv`; leave unperformed checks NOT_RUN.

Known practical limits: USB must be disconnected while installed, USB-only
flashing does not power HDMI +5 V, the direct bus lacks power-off isolation,
and 252 MHz DVI/active-demo operation is experimental. Populated U7 module
variants are not supported by this pin map. See the
[bring-up guide](docs/HARDWARE-VALIDATION.md) and
[responder notes](fw/a2ext-lib/README.md).
