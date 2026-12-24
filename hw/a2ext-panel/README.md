# a2ext daughterboard V-score panel

For prototype orders, use the [individual board ZIPs](../PCB-FABRICATION.md#deliverables).
This panel is an optional reference for larger runs. Check multiple-design
and scoring fees before comparing quotes.

[Fabrication ZIP](a2ext-panel-gerbers.zip) · [KiCad board](a2ext-panel.kicad_pcb) · [BOM](BOM.csv) · [Assembly plot](previews/assembly.svg) · [Checks](validation/summary.json)

Each 90 × 90 mm panel yields one [Mockingboard](../a2ext-mb/README.md),
one [VGA](../a2ext-vga/README.md) and one [DVI](../a2ext-dvi/README.md)
daughterboard. Each measures 45 × 45 mm after separation. The lower-right
square is blank FR-4. The DVI board is rotated 180° so both video connectors
face outside the panel. Orange lines in the preview indicate the two scores.

![Component side and V-score positions](previews/gerber-top.png)

## Ordering

Order a **customer-panelized bare PCB with three different designs**.
Use 1.6 mm FR-4, two copper layers, 1 oz copper, ENIG and solder mask on
both sides. The 90 mm square fits the [JLCPCB panel size and scoring rules](https://jlcpcb.com/help/article/pcb-panelization).
A 135 × 45 mm strip would fall below their 70 mm minimum on one side.
The panel has 0.60 mm copper clearance from the score centerlines, above
their [0.40 mm minimum](https://jlcpcb.com/blog/v-cut-panelization-standards).
Confirm the fabricator accepts the score file and shows both cuts in CAM.

**Fabricator note to include with the order**

> Supply one connected 90 × 90 mm rectangular panel per unit. Route the
> external perimeter only. Apply two continuous double-sided V-scores
> per a2ext-panel-V-CUT.gbr, one 45 mm from the left and one 45 mm from
> the top, both spanning the full panel. The plotted 0.10 mm strokes
> indicate centerlines. Keep the blank quadrant attached. Preserve all
> four plated G85 slots in the PTH drill file.

Separate the bare panel along both scores before fitting parts. Rotate DVI
back to its normal orientation and use the assembly instructions for each
board. References repeat across boards. Use the Board column of the BOM
to identify the correct parts. Fit each J1 socket on the underside.

## Regeneration

Edit the individual daughterboards and run their schematic and PCB checks
first. This generated manufacturing board has isolated nets for each design
and no shared schematic. Run from the repository root with KiCad 10, Pillow
and gerbv installed.

```sh
python3 tools/panel.py
python3 tools/render_pcbs.py --board a2ext-panel
```

KiCad User.1 holds only the score centerlines. Edge.Cuts holds only the
outer profile. The generator refills the ground pours with extra clearance
at the scores and verifies track and pad geometry against the three source
boards. The [validation report](validation/drc.json) covers the combined
board. Fabrication and physical separation remain untested.
