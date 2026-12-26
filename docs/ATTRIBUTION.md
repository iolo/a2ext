# Upstream attribution

Adapted sources live in `fw/`. The VGA and DVI ROM builds also compile fonts
directly from the pinned `ref/AppleII-VGA` and `ref/A2DVI-Firmware` submodules.
Keep those checkouts unmodified. See [dependency revisions](../fw/dependencies.json).

| Source | Adapted material | Preserved notices |
|---|---|---|
| Oliver Schmidt, a2pico | Demo 6502 ROM/linker layout and slot-terminal concept | MIT headers in demo source; `ref/a2pico/LICENSE` |
| Oliver Schmidt, Super Serial Card | [SSC register behavior and ROM mapping](../fw/a2ext-ssc/README.md#build) | [MIT source notice](../fw/a2ext-ssc/LICENSE). Apple ROM supplied separately. |
| Mark Aikens / David Kuder, AppleII-VGA via rallepalaveev | VGA renderers, RGB tables, fonts, PIO and scanline DMA | `fw/a2ext-vga/LICENSE` |
| Mark Aikens / David Kuder / Thorsten Brehm, A2DVI-Firmware | DVI renderers, fonts, TMDS patterns and library variant | `fw/a2ext-dvi/LICENSE` and source headers |
| Luke Wren / libdvi contributors | TMDS PIO serializer, DMA/queue and timing machinery, as bundled with A2DVI | `fw/a2ext-dvi/libdvi/LICENSE` |
| Shunichi Kitahara, a2picoMb | [Mockingboard core and local changes](../fw/a2ext-mb/UPSTREAM.md) | [Vendored license](../fw/a2ext-mb/upstream/LICENSE) and source headers |
| Tom Charlesworth, [mb-audit v1.60](https://github.com/tomcw/mb-audit/blob/v1.60/chip-ssi263.a#L2908-L2929) | Classic Adventure register data in the retired speech diagnostics (`fa281c8`) | Copyright (c) 2021-2025 Tom Charlesworth. [MIT terms](../fw/a2ext-mb/upstream/LICENSE) |
| WeAct Studio | RP2350B Core Board V1.0 schematic, pinout and mechanical references | Vendor files under `ref/WeActStudio.RP2350BCoreBoard` |
| Raspberry Pi | Pico SDK/picotool build and peripheral APIs | External dependencies retain their own notices |
| KiCad library contributors | Local PCB footprint copies and connector silkscreen adjustments | `hw/a2ext.pretty/LICENSE.md` and source table in its README |
| Tebl Apple2-Prototyping-Card | Compact carrier mechanical dimensions used as a reference, revision `91ed325a28d3013bd6c6971858b9d634d92732c9` | Source and measurement record in `hw/PCB-FABRICATION.md` |
| Bourns, Kycon, Vishay, TDK | PCB-P2-THT component dimensions, electrical specifications and purchasing references | Manufacturer links in `hw/PCB-FABRICATION.md`; fuse drawings are independently generated |

New integration includes the shared GPIO contract, direct-bus carrier and power
schematics, passive DMA capture, tagged experimental responses, shadow model,
frame adapters and verification tools. Port modifications are described in each
firmware README. No claim of upstream hardware endorsement or certification is
made. The original license texts travel with the adapted sources.
