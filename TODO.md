# Remaining hobby bring-up work

P3 replaces the prepared-module design. The implementation now uses a stock
WeAct V1.0 module (primary U6 flash fitted, U7 absent), keeps R16/R19/R14/U2,
exposes KEY/LED on IDC20, and supports USB-powered flashing outside the host.
Hardware, firmware and fabrication checks are recorded in
[VERIFICATION.md](docs/VERIFICATION.md) and [PROGRESS.md](PROGRESS.md).

- [x] Confirm P3 demo cold start, slot ROM, expansion probe and IDC UART on an enhanced IIe in slot 7.

- [ ] Check the compact carrier tab fit and right-angle IDC20 plug clearance in the IIe chassis with adjacent slots populated. Check the straight header and spacer fit separately.
- [ ] Verify sockets, diode orientation and continuity on each new assembly.
- [x] Confirm automatic IIe detection, concurrent tracing and `send`/`recv` on [P3 slot 7](docs/VERIFICATION.md#slot-7-uart-retest).
- [ ] Log capture overflows and callback drops from cold start through terminal entry.
- [ ] Check II/II+ detection, other slots, both entry paths, Escape and repeated `rom on/off` on hardware.
- [ ] Check diagnostic Ctrl-T over USB outside the Apple II.
- [ ] Test slot-powered operation with USB disconnected; record actual current, rails and temperature.
- [ ] Compare paired capture with real host traffic, including D6/D7 on GPIO32/33 and induced overflow recovery.
- [ ] Check both video ROMs on II/II+ and IIe, including screen modes, reset and redraw.
- [x] Check [VGA and DVI ROMs and Mockingboard startup](docs/VERIFICATION.md#clock-qualified-iie-images) on the IIe.
- [ ] Record slot 4 video missed replies and monitor stability. On a power-qualified setup, record CDC1 startup counters to distinguish clean startup from recovery.
- [ ] Repeat mb-audit Quick Audit, music, speech and Full Soak after cold and warm starts at 252 MHz.
- [ ] For the diagnostic ROM, inspect read/release timing and the documented late-enable/reset races.
- [ ] Record observations in `docs/hardware-results.csv`; leave unperformed checks NOT_RUN.

## Super Serial Card

- [x] Verify slot 2 ROM entry, loopback and 32 KiB PC transfers on an enhanced IIe.
- [x] Confirm [ADTPro disk imaging and serial bootstrapping](docs/VERIFICATION.md#ssc-adtpro-compatibility) across the two firmware revisions.
- [ ] Repeat disk imaging and CHECKOUT on the baud-switching build after reset. Record rates and counters.
- [ ] Check polling terminal text, overload recovery, a second slot and II/II+ operation. Scope bus timing.

Known practical limits: USB must be disconnected while installed, USB-only
flashing does not power HDMI +5 V, the direct bus lacks power-off isolation,
and the unified 252 MHz clock is experimental. Populated U7 module
variants are not supported by this pin map. See the
[bring-up guide](docs/HARDWARE-VALIDATION.md) and
[responder notes](fw/a2ext-lib/README.md).
