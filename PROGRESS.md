# a2ext progress

Follow [PLAN.md](PLAN.md). Update this file and commit after every numbered step.
Only mark a step complete when its stated checks pass. Separate documentary,
automated, and physical validation.

## Current status — P3 stock module

- Adopted the no-module-rework requirement, with no old-pinout compatibility.
- Current pin contract reserves KEY/LED, uses data GPIO26-33 and video GPIO37-47.
- Four default targets and optional `a2ext-ssc` share the [252 MHz clock policy](docs/clock-policy.md). Both
  video images include a slot ROM. `a2ext-diag` captures continuously and enables slot replies on `rom on`.
- Clean builds cover IIe and II/II+. Host tests cover capture and response,
  video event queues, renderer replay and Mockingboard audio.
- Schematics, carrier routing, daughterboard revision, BOMs, fabrication
  packages and documentation updated. ERC/DRC/netlist/mating checks pass.
- Simple slot power retained; stock U2 supports USB-powered off-host flashing.
  No extra supply isolation or SMD module modifications are required.
- [Bench results](docs/VERIFICATION.md) cover specific images. Current
  firmware still needs the [follow-up checks](TODO.md).

The dated entries below preserve implementation history; older module-removal
and pin-map descriptions are superseded by the current PRD and P3 files.

## Work log

### Super Serial Card v1

- Added a [bare-carrier SSC](fw/a2ext-ssc/README.md), 6502 and Applesoft
  checkout programs, PC transfer helper and host replay tests.
- Verified slot 2 detection, ROM entry, 32 KiB loopback and UART transfers
  on an enhanced IIe. ADTPro imaging passed on the original build.
  [Bootstrapping passed](docs/VERIFICATION.md#ssc-adtpro-compatibility)
  after UART speed selection was added.

### 2026-12-24 — Compact carrier and Mockingboard PCB

- Reduced the carrier to 94.695 × 74.74 mm and narrowed the slot tab by
  0.508 mm to 65.532 mm. Retained the P3 pinout and stacking holes and
  moved the right-angle IDC20 header inward for chassis clearance.
- Added the 45 × 45 mm Mockingboard PCB with 47 µF and 100 nF across VIN
  and six wires to the DAC. Keep individual fabrication packages as the
  default and the V-score panel as an optional reference.
- Corrected footprint links on all four boards. Automated checks passed.
  [Physical checks](docs/VERIFICATION.md#compact-carrier-and-mockingboard-pcb) remain open.

### 2026-12-24 — Unified diagnostics

- Merged the debugger and demo into one universal `a2ext-diag` image.
  The console controls the ROM independently of capture. Boot text selects
  the host model and `model` allows a manual override.
- Shortened the response path after 42 missed reads in 213. Added
  `late_tx` and separate mailbox counters. The [IIe slot 7 retest](docs/VERIFICATION.md#slot-7-uart-retest)
  confirmed two-way text and tracing with zero missed replies.
- Clean builds for both video models produced identical diagnostic UF2s.
  The 6502 replay covered slots 1–7. The [debug bridge](docs/a2ext-diag-plan.md)
  remains a proposal.

### Unified firmware builds

- Replaced the 200 MHz trial with a common 252 MHz system clock and
  126 MHz bus PIO. The default core voltage is unchanged.
- Retired passive video and test images. All five targets write one UF2
  each at the build root. The clean build checks use temporary directories
  and keep their logs in `build/verification/`.
- The remaining bench work includes slot 4 ROM reliability, Mockingboard
  audits, active DVI and power measurements.

### Mockingboard breakout prototype — 2026-12-03

- Added the P3 IDC20 wiring schematic and BOM for the HiLetgo PCM5102A module. A two-resistor VIN divider lets the firmware release its three I²S outputs when slot power is absent.
- Review tightened slot write qualification and made a falling VIN edge restart the 10 ms delay before enabling I²S. The clean build matrix checks the Mockingboard SRAM budget as well as its ELF, UF2 and map.
- Added the 150 MHz RP2350B firmware with 44.1 kHz stereo DMA output, the upstream two-VIA/two-AY and SSI-263 models, a tagged slot responder, and a standalone KEY-at-startup tone test. The linked Arduino wiki supplied the breakout pinout. The firmware drives PIO and DMA with the Pico SDK.
- Built the UF2, checked the wiring netlist and ERC, tokenized the AppleSoft checkout, and exercised stereo synthesis, timer IRQs, read side effects and PIO framing on the host. Physical slot timing, audio and current measurements remain NOT_RUN. See the [breakout wiring](hw/a2ext-mb/README.md) and [firmware checkout](fw/a2ext-mb/README.md).

### Carrier schematic and fabrication review — 2026-12-03

- KiCad 10.0.8 reported zero ERC, DRC, unconnected-item and schematic-parity findings on the P3 carrier. All 58 named nets matched the contract. The copper Gerber pin and net attributes matched the exported schematic on all 146 physical pads, including the intentional no-connects.
- Checked the slot and IDC20 assignments, stock WeAct header orientation, F1/D1 path to H1.2 and F2 branch to IDC19. Both faces have 25 mask openings matching the edge fingers. The profile measures 99.695 × 78.740 mm. All 20 connector positions and both spacer holes align with each daughterboard.
- All 14 SHA-256 entries matched. The 12 ZIP members matched the loose fabrication files byte for byte. A fresh export in a temporary copy differed only in KiCad version and timestamp metadata.
- The fabrication table omits two exceptions. The nominal 0.50 mm power routes narrow to 0.30 mm for 2.51 mm on +5V_SLOT and 0.375 mm for 5.88 mm on VSYS. One +5V_SLOT via uses a 0.60 mm pad with a 0.40 mm finished drill, giving a nominal 0.10 mm annular ring. The other 43 vias use 0.30 mm drills.
- The Gerber job records revision `rev?` and finish `None`. The fabrication instructions supply the selective hard-gold and insertion-edge bevel requirements. Physical fit, continuity and powered bring-up remain NOT_RUN.

### P3 stock-module implementation — 2026-10-19

- Replaced the prepared-module pin contract across hardware and firmware. All
  48 GPIOs remain assigned; KEY23 and LED25 now occupy IDC14/15, video37-47
  occupies IDC3-13, and the complete data byte uses GPIO26-33. Stock U7-absent
  modules retain R16/R19/R14/U2 and need no SMD work.
- Implemented synchronized 32-bit capture windows on PIO0/base0 and PIO2/base16,
  four DMA channels, paired block completion, overlap checking and joint loss
  recovery. Active mode uses paired early tags/late samples, with only PIO2
  driving data. Each block uses 30 instruction words in active mode. PIO1 is
  still available for video; demo KEY presses light the onboard LED.
- Kept the simple slot fuse/diode circuit. USB/BOOTSEL powers flashing outside
  the host without a fixture; USB stays disconnected during installed use.
  Added no supply supervisors or isolation ICs.
- Regenerated all schematics/BOMs/PDFs, rerouted the carrier with Freerouting
  2.5.0, updated board markings and exported fabrication packages and manifests.
  Retained the daughterboard electrical order and DVI output-pair geometry.
  Visual review caught routing around the insertion ends of card fingers; added
  track/via keepouts and router access strips, rerouted and checked that all
  connections enter the board-side ends of the contacts.
- Clean nine-build matrix, host regressions and all three ERC/DRC/parity/
  through-hole/net endpoint/mating checks pass. See docs/VERIFICATION.md and
  build/last-verification.json for scope and artifacts. The pinned SDK 2.2.0
  checkout and actual picotool 2.3.1 binary/hash are recorded; the globally
  updated SDK was not used. Physical results remain
  NOT_RUN; no host/monitor/flashing claims are made.
- Rewrote current PRD/PLAN, assembly/flashing, resource and bring-up guidance for
  the hobby workflow. Removed obsolete preparation instructions from current
  documentation. Old dated log entries below are historical only.


### Stock-module assembly requirement — 2026-10-19

- Recorded the user's priority: ease of assembly outweighs preserving current
  circuits, pin assignments, PCB layouts, and firmware. R16/R19/R14/U2 must
  remain as supplied in the next supported stock-module configuration.
- Checked the current pin contract and PIO programs. Proposed a complete
  48-pin allocation retaining KEY/LED and contiguous data/video groups, with
  synchronized capture across two PIO blocks. This is not a timing proof.
- Added stock memory-population and intact-U2 power design tasks, including
  USB-powered flashing outside the host without the current power fixture.
- Marked existing fabrication artifacts as still requiring module preparation.
  No schematic, PCB, fabrication output, or firmware was changed by this
  requirement update. Physical checks remain unperformed.

### All schematics — larger type and A4 landscape — 2026-09-18

- Reflowed carrier, VGA, and DVI onto one A4 landscape sheet each. Increased
  pin names/net labels/values from 1.0 to 1.524 mm, pin numbers to 1.27 mm,
  references and notes to 1.778 mm, and headings to 2.032 mm.
- Moved carrier IDC20 below the module, grouped its power components, and
  compacted the daughterboard resistor grids. Labels face outward on all
  sheets; notes fit clear of the drawing borders and title blocks.
- Regenerated schematics, local libraries, and PDFs (carrier 0.5, VGA/DVI 0.2).
  Compared every named net's endpoints with the pre-layout snapshot: all
  58/17/18 nets and electrical connections are unchanged.
- Validation: all three ERC/connectivity checks pass with zero violations;
  PDF page dimensions confirm A4 landscape (841.896 x 595.296 points), and
  rendered pages were visually reviewed. `git diff --check` passes. No firmware
  changes or physical tests were required for this presentation update.

### Carrier revision 0.4 — readable wire labels — 2026-09-17

- Replaced GP-only carrier nets with Apple II signal names, UART_TX/UART_RX,
  and IDCnn_GPIOxx daughterboard labels. Retained `_N` for active-low signals
  and documented UART direction. M1 preserves physical GPIO/header numbering;
  power pins clarify 5V/VSYS and USB VBUS. J2 now shows contact functions.
- Placed carrier net labels outward from symbols to avoid pin-number overlap,
  and regenerated the schematic, local symbols, PDF, and connectivity contract.
- Validation: compared net endpoint sets against revision 0.3; all 58 net
  connections are unchanged. Carrier ERC and connectivity checks pass with
  zero violations. Visually reviewed the PDF; no firmware change or new
  physical measurements.

### Carrier revision 0.3 — slot-only power — 2026-09-17

- User specified slot power into VSYS and no USB power, retaining D1 as
  protection. Verified the WeAct reference: H1.2 is marked 5V and feeds its
  regulator input (the VSYS function); H1.1 is USB VBUS.
- Existing slot input was already on H1.2. Renamed that rail VSYS, removed
  carrier D2, and left H1.1 NC. Retained F1/D1 and on-module U2 removal so
  USB cannot supply the module. F2 still feeds the daughterboard before D1.
- Regenerated schematic/PDF/BOM/net contract and updated power/flashing docs:
  off-host flashing uses a 5 V fixture at slot pins 25/26 plus USB data.
- Added independent netlist checks for slot/F1/D1/VSYS routing, D1 polarity,
  disconnected VBUS, and absence of D2. Physical power and USB enumeration
  tests remain NOT_RUN; firmware and GPIO assignments are unchanged.
- Validation: carrier ERC has zero violations, all 58 named-net checks and
  the GPIO pin-contract check pass, and `git diff --check` passes. Reviewed
  the exported schematic PDF against the vendor power/header drawing.

### Carrier revision 0.2 — direct bus — 2026-09-17

- User requested removal of the CB3T switches and their supporting circuit,
  superseding the isolation design recorded in steps 7-8 below.
- Removed carrier U1-U7, Q1, R1-R3, C1-C7, and BUS_GOOD/BUS_OE_N. All 33
  host signals now connect directly to GPIO2-34, retaining the optional SYNC
  jumper. R4, the existing power paths, and firmware pin assignments remain.
- Regenerated schematic, PDF, BOM, local symbols, and net contract. Compacted
  the carrier from A2 to A3 and updated independent slot/module connectivity
  checks, project documentation, and TODO.md.
- Updated operating assumptions to installed slot power and USB flashing/power
  only with the card removed from the host. Replaced switch-specific power
  tests with direct-bus supply-transition checks; physical results stay NOT_RUN.
- Validation: `python3 tools/smoke.py --erc` passes, including host regressions,
  both renderer replays/models, all three ERCs (zero violations), and direct
  connectivity checks (carrier 59 named nets). `git diff --check` passes.
  Firmware code/pin mapping did not change; the clean build matrix passed in
  the preceding status review. No new flashing or physical measurements.

### Planning baseline — 2026-09-17

- Saved the agreed 21-step implementation plan, including the per-step progress
  update and commit rule.
- Confirmed the WeAct reference module is present and KiCad CLI/CMake are
  installed. ARM GCC and Ninja are not on PATH; investigate before step 11.
- The user's staged `.gitmodules` and WeAct submodule addition predate this work;
  preserve those changes and exclude them from task commits unless requested.
- Validation: inspected repository status and local module reference paths.
- Blockers: none for starting documentation; hardware power sequencing and
  physical qualification remain explicit later gates.

### Step 1 — module and connector contract

- Updated PRD to target WeAct RP2350B Core Board V1.0, two 2x15 headers,
  60 contacts, and the module's 41.4 x 41.1 mm outline.
- Recorded II/II+/IIe compatibility and schematic-only hardware deliverables.
- Validation: compared the supplied schematic, pinout image, and dimension PDF;
  confirmed both headers number 1-30. No hardware measurements performed.
- Blockers: none for this step; physical module revision must match the reference.

### Step 2 — PRD corrections and complete deliverable list

- Corrected IDC RX, TMDS spelling, the data return type, UART description, and
  DVI rendering description. Numbered all seven outputs and included the demo.
- Validation: inspected the PRD diff; `git diff --check` passes.
- Blockers: none.

### Step 3 — WeAct module preparation

- Added powered-off preparation and continuity checks for R16 (KEY/D5), R19
  (LED/D7), and the optional secondary-memory branch on GPIO0.
- Also require R14 removal when fitted, avoiding the unused FLASH2_SS branch
  and its optional pull-up on UART TX. Keep U7/R13/C23 unpopulated.
- Validation: visually inspected the rendered vendor schematic, not only text
  extraction; R16/R19/R14 connections match the documented preparation.
- Physical module revision and resistor removal are not verified in this
  session; these are assembly prerequisites, not claimed physical work.

### Step 4 — GPIO contract

- Filled all Apple II GPIO assignments and added PHI0 to the required signals.
- Added `hw/pinout.json` as the pin-allocation source and a generated firmware
  header. `tools/pinout.py` checks uniqueness, slot/address/data ordering,
  PIO range, open-drain interrupt declarations, and exclusion of ADC pads
  from the 5 V bus.
- Validation: generator and subsequent read-only check pass; 33 bus + 2 UART +
  13 daughterboard GPIOs cover GPIO0-47 exactly; `git diff --check` passes.
- Blockers: electrical qualification remains pending; this is a logical map.

### Step 5 — daughterboard connector contract

- Assigned all IDC20 contacts, both video mappings, a second ground, 3.3 V,
  protected 5 V, and RUN. Distinguished module reset from Apple II reset.
- Extended the source pin map and generated header with VGA/DVI pins. Validate
  all 20 IDC contacts and adjacent TMDS pairs; the clock uses an even/odd pair
  to share a PWM slice with the reference serializer.
- Validation: regeneration, pin-contract check, and whitespace check pass.
- Blockers: protected power implementation and physical interface validation
  remain for hardware steps; no daughterboard has been tested.

### Step 6 — PIO, DMA, timing, and memory budgets

- Assigned separate PIO blocks and DMA IRQs; documented 126 MHz passive/VGA
  and experimental 252 MHz DVI clocking, buffer/memory budgets, and high-GPIO
  SDK requirements. Added the passive-capture PIO source.
- Validation: built pioasm from Pico SDK 2.2.0 in /tmp; assembled the capture
  program (3 words), bundled VGA programs (9+8+11 = 28 words), and bundled
  non-debug DVI serializer (2 words). Each fits its assigned PIO instruction
  store. Up to 8/16 DMA channels are reserved for capture plus DVI.
- Active response has a separate 32-word reservation but no assembled design
  or timing proof yet. Physical capture timing is also unverified. These
  limitations are explicit in `docs/resources.md`, not marked as test passes.
- User approved power-off bus isolation where required; updated PLAN/PRD.
- Blockers: none for daughterboard schematics; carrier isolation circuit still
  needs detailed electrical review in steps 7-8.

### Step 7 — carrier schematic draft

- Created a self-contained KiCad carrier project, local symbols, BOM, PDF,
  net contract, generator, and assembly/power documentation.
- Added five CB3T3245 bidirectional isolation/translation switches, dual rail
  supervisors, default-off OE control, separate RUN and Apple reset, optional
  slot-7 SYNC jumper, and explicit fused slot/USB power paths.
- Extended module preparation to remove the unidentified on-module U2 power
  path; carrier D2 restores USB power with a known diode connection.
- Validation: KiCad 10 ERC has zero violations; exported netlist verifies all
  48 module GPIO contacts, 33 switched bus paths, IDC pins, and chain links.
  Visually inspected the schematic PDF. No physical measurements performed.
- Blockers: module regulator rating, brownout timing, and host signal loading
  remain unqualified; this is a schematic prototype, not a fabrication release.

### Step 8 — power-sequencing gate

- Documented the isolation ratings, supervisor thresholds, undefined ramp
  regions, module-part uncertainties, and an explicit power-source/brownout
  measurement matrix in `hw/a2ext-carrier/POWER-VALIDATION.md`.
- Removed KiCad's per-user `.kicad_prl` state from tracking and added generated
  build/cache ignores.
- Validation: manufacturer datasheet review and the earlier ERC/net checks;
  no physical qualification is claimed.
- Blocker: no assembled carrier, identified module regulator, or scope fixture
  is available. Keep this gate open while independent steps continue.

### Step 9 — VGA daughterboard

- Added the VGA KiCad project, local symbols, BOM, PDF, and connectivity
  contract with 9 DAC resistors and two sync resistors.
- Documented nominal 75-ohm DAC levels (0-0.6861 V), per-pin loading, grounding,
  and the direct-mating baseline.
- Validation: zero ERC violations and exported netlist checks; ideal DAC
  calculation checked. Physical signal levels/timing remain untested.
- Blockers: physical acceptance requires a built board, scope, and monitor.

### Step 10 — DVI daughterboard

- Added the HDMI Type A schematic, project-local symbols, BOM, PDF, and
  connectivity contract; all four TMDS pairs use 270-ohm series resistors.
- Documented pair polarity, clock PWM pairing, GPIO-base/mask changes required
  by libdvi, fused pin-18 supply, unused interfaces, and direct mating.
- Validation: zero ERC violations and exported netlist checks; compared
  positive/negative mapping with the reference serializer instructions.
- Blockers: no physical TMDS/monitor tests; abstract connector shell pin must
  be mapped to the chosen part if PCB layout is later undertaken.

### Step 11 — reproducible firmware build setup

- Added CMake targets for demo/VGA/DVI, shared-library build rules, prepared
  WeAct board definition, dependency revisions, and build instructions.
- Initial targets only initialize bus pins as inputs; they do not yet capture,
  respond to slot reads, or generate video. Default LED/button pins are absent.
- Validation: built all three ELF/UF2/map sets using Pico SDK/picotool 2.2.0 and
  ARM GCC 14.2.1/newlib. Compiler packages were extracted under /tmp without
  changing system packages; build artifacts stay in ignored `build/`.
- The SDK warns that TinyUSB is absent; USB stdio is explicitly disabled and
  all targets built successfully. No physical flashing was performed.
- Blockers: none for software implementation; the hardware gate remains open.

### Step 12 — passive DMA bus capture

- Added chained DMA capture into two 1024-word blocks, atomic cycle decoding,
  FIFO-stall/overwrite detection, stream epochs, and resynchronization. Demo
  now consumes the passive capture stream; video targets remain bring-up code.
- Capturing, polling, stopping, and statistics access belong to the same core;
  its DMA IRQ1 owns completion handling. No UART/render callback runs there.
- Validation: all three targets rebuild successfully. Host tests cover every
  16-bit address, data/select decoding, ordered block consumption, repeated
  wrap, and rejection when DMA would overwrite an unread or partial block.
- On resume, /tmp dependencies were gone. Reused the matching SDK at
  `/home/iolo/pico-sdk`, restored ARM packages under ignored `.cache/`, and
  created `build/resumed`. The SDK now has TinyUSB, still disabled for stdio.
- Blockers: physical PIO sampling, DMA throughput, and electrical qualification
  remain untested; host queue tests do not emulate the RP2350 DMA engine.

### Step 13 — common library API

- Added latched address/data getters, open-drain IRQ/NMI helpers, UART0 byte
  transport, and deferred reset/receive/composite-SYNC callbacks. Reset releases
  interrupt outputs; callback queue overflow is observable.
- Documented core ownership, callback dispatch limits, SYNC counting, capture
  epochs, and read-data limitations. `try_putdata` still rejects all output
  until the bounded active response path is implemented in step 14.
- Validation: all three targets compile/link with warnings treated as errors;
  capture decoding/queue regression tests still pass. GPIO/UART behavior has
  not been tested on hardware.
- Blockers: active response implementation and physical timing proof remain.

### Step 14 — experimental slot responder and a2pico demo

- Added an opt-in 27-word PIO responder with per-cycle tags, C800 ownership,
  CFFF release, delayed write sampling, and fail-closed FIFO/mismatch faults.
  Ported the MIT a2pico 6502 ROM and UART/register/IRQ/NMI demo. Default remains
  passive; active builds explicitly use experimental 252 MHz and SRAM code.
- Validation: active and passive firmware builds, host slot-policy regression,
  and an instruction-level PIO test pass. The latter sweeps reply enqueue
  phases, rejects stale/zero tags, checks wrap, and checks bounded release;
  it does not model synchronizers, CPU latency, or electrical timing.
- Limitations: no physical response deadline proof. Final enable can race a
  falling edge (up to four PIO cycles to release, plus synchronization), reset
  does not cancel an already queued PIO reply, and callback side effects are
  not acknowledged by successful CPU sampling. Active mode is experimental.

### Step 15 — shared video shadow

- Added 64 KiB main/aux banks with byte validity, II/II+ versus IIe selection,
  video switches, ALTZP/AUXWRITE/80STORE precedence, and capture-epoch loss
  invalidation. Read cycles never populate RAM from unqualified read data.
- Extended passive samples to include /RES in the same 32-bit DMA word, so
  reset handling follows captured bus order rather than delayed callbacks.
  Warm reset retains RAM/validity and conservatively reacquires switches;
  writes with unknown bank selection are ignored until selection is known.
- Cross-core readers use atomic bytes and validity; frame copies may tear but
  avoid undefined concurrent accesses. I/O, ROM, language-card and expansion
  banking are explicitly outside the RAM shadow contract.
- Validation: host traces pass for bank precedence, 40/80-column and graphics
  switches, reset retention, unknown initial contents, and capture loss.
  Three firmware targets rebuild; capture and slot regressions pass.

### Step 16 — VGA renderer and output port

- Ported the bundled AppleII-VGA text/lores/hires/double-mode renderer, fonts,
  scanline DMA and 28-word PIO programs with MIT attribution. Shared capture
  begins on core 1 before renderer initialization; frame copies isolate the
  renderer from concurrent shadow writes. Added IIe/II+ and test-pattern builds.
- Corrected PIO1 GPIO base, nine-pin OUT setup and RGB bit order, including
  precomputed artifact-color tables. Output remains 640x480 with centered
  560x384 content; model-specific font selection is explicit.
- Validation: all firmware targets compile/link with -Werror. Host renderer
  replay is scheduled in step 19; physical sync/color/throughput checks remain
  open. Added 48 KiB frame-copy storage beyond the original memory estimate;
  final linker-size accounting is step 18 work.

### Step 17 — A2DVI renderer and serializer port

- Retained A2DVI's text/lores/hires/double-mode renderers, TMDS palettes and
  libdvi PIO/DMA serializer with licenses. Adapted high-pin masks, PIO1 base 16,
  RAM sections, pair polarity, model/font selection and shared frame copies.
- Removed upstream debug/status-row demand from the scanline consumer; it now
  displays 384 content lines centered in 480. Eight TMDS buffers use 30 KiB.
  No original transceiver capture, menus, LED/button GPIOs or custom flash
  configuration code runs in this target.
- Validation: all three firmware targets compile/link with -Werror. Renderer
  replay is step 19 work; hardware DVI/capture throughput is not measured.
  The required 252 MHz remains explicitly experimental with no voltage change.

### Step 18 — clock, priority and memory integration

- Fixed both outputs at nominal 640x480/60 Hz (25.2 MHz pixels, 800x525 total).
  Capture remains 126 MHz across VGA/DVI system clocks, with a dedicated core,
  high-priority DMA/IRQ and SRAM hot paths. UART diagnostics are bounded and
  nonblocking; DVI exposes missed-scanline count.
- Added ELF SRAM accounting including frame copies and a separate DVI runtime
  buffer/queue allowance. Current VGA total is 232,332 bytes; DVI conservative
  total is 288,060 bytes, within 520 KiB. No full RGB framebuffer is allocated.
- Validation: all three Release builds pass, clock/divider arithmetic reviewed,
  memory report passes. PLL/timing/overclock stability and simultaneous live
  capture/render throughput remain physical acceptance tests, not build claims.

### Step 19 — automated checks and renderer replay

- Added one-command host/pin/ERC verification and clean firmware matrices for
  IIe, II/II+ with active demo, and video patterns. All nine ELF/UF2/map sets
  build, and SRAM budgets pass. All three schematics retain zero ERC violations.
- Replayed real VGA/DVI renderer sources into host pixel sinks with bounds/UB
  sanitizers. Checked dimensions, page/80STORE selection, mixed text rows,
  double modes and matching normal/inverse/flashing/alternate text in both
  host models. Saved reproducible PPM artifacts under ignored build/replay.
- Fixed DVI double-hires signed shifts, II/II+ character-ROM flash handling and
  flash-phase agreement. Added IOUDIS gating after inspecting the Apple IIe
  Technical Reference Manual table 2-10. Retained conservative reset recovery.
- Concurrent desktop test passes 1,572,864 decoded writes with frame snapshots,
  reset and capture-loss invalidation. It does not benchmark target DMA.
- Detailed coverage/limitations are in docs/VERIFICATION.md. Physical missing
  SYNC, UART/interrupt behavior, response timing and live video/capture load
  tests cannot run without hardware; those acceptance items remain open.

### Step 20 — physical validation procedure

- Published fixture-first assembly/power, passive capture/loading, active timing,
  IRQ/NMI/reset/UART/SYNC, video levels/monitor stability and simultaneous-load
  procedures with measurable acceptance conditions and an evidence worksheet.
- Documented explicit IIe switch initialization/redraw for conservative shadow
  acquisition and the unresolved active-response edge/reset races.
- Validation: reviewed against implemented pin/resource/API contracts and the
  existing power gate. Every physical worksheet entry remains NOT_RUN; no board,
  instrument reading, flashing, monitor result or live host test is claimed.

### Step 21 — documentation and handoff

- Replaced the placeholder README with deliverable links, build/check workflow,
  compatibility matrix, module preparation, initialization behavior, attribution
  and explicit physical limits. Expanded firmware setup/options/flashing and
  recovery instructions; included the verified local toolchain configuration.
- Resolved obsolete PRD power/pull-up placeholders to match the schematics and
  updated the plan's power gate wording to the approved isolation design.
- Validation: reviewed local documentation links and repository diff; final
  source builds and software checks passed in step 19. No flashing performed.
- Remaining acceptance: step 8 power qualification, active response edge/reset
  races and setup/hold timing, target capture/render load, UART/interrupt/SYNC,
  VGA levels and DVI stability. The measurement worksheet records all as NOT_RUN.
  Completion of documentation does not close these physical gates.

### PCB follow-up — two-layer carrier, VGA and DVI (2026-10-12)

- User expanded scope to routed PCBs/Gerbers for all three schematics, with
  the compact Tebl prototyping card as the carrier size reference. Carrier is
  99.695 x 78.74 mm; daughterboards are 45 x 45 mm.
- Added project-local physical footprints, schematic/BOM assignments retained
  by the generator, module sockets, card-edge geometry, bottom daughterboard
  sockets, aligned spacer holes, power routing and ground pours. DVI selects
  Molex 208658-1001; VGA uses the documented right-angle DE-15HD pattern.
- Added placement/DSN/SES tooling, PCB verification/export tooling, editable
  boards, layer/assembly previews, individual Gerber/drill ZIPs, manufacturing
  instructions, licenses and SHA256 manifests.
- Validation: KiCad 10.0.7 reports zero ERC, DRC (including warnings/exclusions),
  unrouted connections and schematic parity findings on all three boards.
  All 93 contract nets, 20 direct-mating contacts, mounting-hole alignment and
  DVI output pair routing checks pass. Gerber ZIPs each contain 12 files and
  match their exported hashes. Gerbv renders of both exported sides were
  reviewed; no design-rule exclusions were used.
- Remaining physical acceptance: actual connector/socket stack and host fit,
  module power transitions, loading/thermals, bus timing and live video tests.
  DVI output pairs are within 0.083 mm, but complete paths are not impedance
  controlled or length tuned. No physical measurements are claimed.

### PCB-P2-THT follow-up — through-hole assembly (2026-10-12)

- User added the requirement to use through-hole/DIP components. Replaced all
  SMD parts on the three custom boards with axial 1/4 W resistors, nonpolar
  radial ceramic capacitors, radial Bourns MF-R050/MF-R010 resettable fuses,
  a 1N5819 DO-41 Schottky and a fully through-hole Kycon KDMIX-SL1-NS-WS-B15
  HDMI connector. The original net endpoint sets and resistor/capacitor values
  are preserved. There are no separate ICs to convert to DIP; the prepared
  WeAct module remains preassembled SMD in through-hole sockets.
- Retained the compact carrier envelope and both 45 x 45 mm daughterboards,
  direct-mating connector positions and spacer holes. Replaced the shared SMD
  footprint copies with through-hole footprints, including independently
  drawn radial fuse patterns checked against manufacturer dimensions.
- Rerouted all boards. Tuned DVI resistor-to-HDMI pairs on one layer per pair
  with no vias; maximum output trace-length skew is 0.0197 mm. Preserved the
  reviewed 80 output segments in a locked routing template and verified a
  placement/autorouting/import/export regeneration of the DVI board. Complete
  carrier/IDC paths remain untuned and impedance is unqualified.
- Updated BOM assembly notes, editable schematics (carrier 0.6, VGA/DVI 0.3),
  PDF schematics, routed PCBs, assembly/layer previews, fabrication ZIPs,
  drill reports, SHA256 manifests and fabrication/assembly documentation.
  Both paste layers are empty. Added a reproducible Gerbv/Pillow preview tool,
  with temporary viewer-only G85 slot geometry; delivered drills are unchanged.
- Validation: KiCad 10.0.7 ERC, DRC including all severities and schematic
  parity are zero on all boards, with no exclusions. All 93 named net
  contracts, mating contacts/spacer holes and through-hole assembly checks
  pass (96/59/61 plated component pads, zero SMD component pads). Checked the
  Kycon 19-pin coordinates/drills and four plated 0.9 x 2.7 mm slots. VGA and
  DVI use no routing vias; carrier has 24. The three ZIPs each contain 12 files,
  pass archive integrity checks and match exported file hashes. All six final
  fabrication views and three updated schematic PDFs were inspected; viewer
  inputs generate no parser warnings. Python syntax and git whitespace checks
  pass.
- Remaining physical acceptance: taller components, upright HDMI port/panel
  clearance, socket/header stack, prepared-module modifications, fuse voltage
  drop/trip behavior, power transitions, thermals, bus timing and live video.
  No fabricated or assembled hardware measurements are claimed.

## 2026-12-16 — Apple IIe VGA and diskless setup

- Stabilized VGA scheduling, reduced frame copies and fixed IIe bank and
  double-graphics startup handling. Added a standalone VGA chart and an
  optional active setup ROM.
- Verified 19 firmware builds and ran the 6502 menu in emulation for both
  models across slots 1–7. The clean IIe setup image matches the tested v2.
- [Bench results](docs/VERIFICATION.md#apple-iie-vga-bench-results) cover
  native text, double graphics, fast HGR page flipping, setup in slots 1
  and 7, and saving and loading settings. Power-cycle retention, original
  disk operation and electrical timing margins remain open.

## 2026-12-21 — DVI capture and recovery

- Changed DVI capture from 126 MHz to 84 MHz to sample later in PHI0.
  DVI now copies only the displayed pages and resumes writes after a
  gap using the previous bank selection. Video UART status includes
  paired-sample mismatches and switch flags.
- Simulated capture loss in renderer replay. Clean IIe, II/II+ and
  test-pattern builds passed. The user [confirmed working DVI output](docs/VERIFICATION.md#dvi-bench-retest).

## 2026-12-29 — P3-JP2 carrier

- The hand-wired GPIO25 selector passed the standalone LED test. Added
  JP2, R5 and R6 to the compact carrier without changing the IDC20 pinout.
- KiCad ERC, DRC, schematic parity, 59 named nets and daughterboard alignment
  passed. The new PCB awaits assembly. Application serial selection and
  installed USB operation remain unverified.
