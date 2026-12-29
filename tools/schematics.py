#!/usr/bin/env python3
"""Generate self-contained, editable KiCad schematics from the carrier pin map.

Each board also gets its own symbol library and sym-lib-table. No system symbol
library or Python package is needed. Regeneration is explicit; do not run this
over hand-edited schematics without reviewing the diff.
"""
import argparse
import csv
import json
from pathlib import Path
import uuid

ROOT = Path(__file__).resolve().parents[1]
PINS = json.loads((ROOT / "hw/pinout.json").read_text())


def q(text):
    return json.dumps(str(text), ensure_ascii=False)


def uid(text):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "https://a2ext.local/" + text))


def effects(size=1.778, extra=""):
    return f"(effects (font (size {size} {size})) {extra})"


class Board:
    def __init__(self, name, paper="A4"):
        self.name, self.paper = name, paper
        self.date = "2026-10-19"
        self.revision = "0.1-draft"
        self.outward_labels = True
        self.root = uid(name)
        self.symbols, self.items, self.parts, self.nets = {}, [], [], {}

    def symbol(self, name, left, right, width=30.48):
        """Pins are (number, label, electrical type), ordered top to bottom."""
        height = max(len(left), len(right), 1) * 2.54 + 2.54
        pins, body = {}, []
        for side, entries in ((-1, left), (1, right)):
            for i, (number, label, kind) in enumerate(entries):
                number = str(number)
                x, y = side * (width / 2 + 5.08), height / 2 - 2.54 * (i + 1)
                angle = 0 if side == -1 else 180
                pins[number] = (x, y, side)
                body.append(f'(pin {kind} line (at {x} {y} {angle}) (length 5.08) '
                            f'(name {q(label)} {effects(1.524)}) (number {q(number)} {effects(1.27)}))')
        data = (f'(symbol {q(name)} (pin_names (offset 1.016)) (in_bom yes) (on_board yes) '
                f'(property "Reference" "U" (at 0 {height/2+7.62} 0) {effects()}) '
                f'(property "Value" {q(name)} (at 0 {height/2+3.81} 0) {effects()}) '
                f'(symbol {q(name+"_0_1")} (rectangle (start {-width/2} {height/2}) '
                f'(end {width/2} {-height/2}) (stroke (width 0.254) (type default)) '
                f'(fill (type background)))) (symbol {q(name+"_1_1")} {" ".join(body)}))')
        self.symbols[name] = (data, pins, height)

    def part(self, ref, symbol, value, x, y, connections, footprint="", note=""):
        assignments = ROOT / "hw" / self.name / "footprints.json"
        if not footprint and assignments.exists():
            selected = json.loads(assignments.read_text()).get(ref)
            if selected:
                footprint = "A2Ext:" + selected
                if selected == "HDMI_Kycon_THT":
                    note = "Kycon KDMIX-SL1-NS-WS-B15; all 19 signals and four SH/GND shell contacts through-hole"
                elif selected == "Schottky_DO41":
                    note = "1N5819, DO-41, 10.16 mm formed lead pitch; band/cathode is pad 1"
                elif selected in ("PTC_MF_R050", "PTC_MF_R010"):
                    note = "Bourns " + ("MF-R050" if ref == "F1" else "MF-R010") + "; 5.1 mm lead pitch; upright radial body"
                elif selected == "R_Axial_7.62":
                    note = "Axial DIN0207, 1/4 W, 7.62 mm formed lead pitch; retain stated tolerance"
                elif selected == "C_Radial_5":
                    note = ("TDK FG26X5R1H106KRT00, 10uF 50V radial ceramic" if value == "10uF" else "100nF radial ceramic, >=10V") + "; 5.0 mm lead pitch; nonpolar; <=7.0x4.5 mm body"
                elif selected == "VGA_DE15":
                    note = "Right-angle female DE-15HD: 2.29x1.90 mm pins, 25 mm shell holes, 3.03 mm edge offset"
                elif selected == "Socket20":
                    note = "Mount female socket on bottom; align pin 1 with carrier J2"
        data, pins, height = self.symbols[symbol]
        assert set(connections) == set(pins), (ref, set(connections) ^ set(pins))
        ident = uid(self.name + ref)
        self.items.append(
            f'(symbol (lib_id "A2Ext:{symbol}") (at {x} {y} 0) (unit 1) '
            f'(in_bom yes) (on_board yes) (dnp no) (uuid "{ident}") '
            f'(property "Reference" {q(ref)} (at {x} {y-height/2-7.62} 0) {effects()}) '
            f'(property "Value" {q(value)} (at {x} {y-height/2-3.81} 0) {effects(1.524)}) '
            f'(property "Footprint" {q(footprint)} (at {x} {y} 0) {effects(1.524,"hide")}) '
            f'(instances (project {q(self.name)} (path "{self.root}" '
            f'(reference {q(ref)}) (unit 1)))))')
        for number, (dx, dy, side) in pins.items():
            px, py = round(x + dx, 4), round(y - dy, 4)
            net = connections[number]
            suffix = self.name + ref + "/" + number
            if net is None:
                self.items.append(f'(no_connect (at {px} {py}) (uuid "{uid(suffix)}"))')
                continue
            ex = round(px + side * 5.08, 4)
            self.items.append(f'(wire (pts (xy {px} {py}) (xy {ex} {py})) '
                              f'(stroke (width 0) (type default)) (uuid "{uid(suffix+"w")}"))')
            if self.outward_labels:
                angle, justify = 0, "right bottom" if side == -1 else "left bottom"
            else:
                angle, justify = (0 if side == -1 else 180), "left bottom"
            self.items.append(f'(label {q(net)} (at {ex} {py} {angle}) '
                              f'{effects(1.524, "(justify "+justify+")")} (uuid "{uid(suffix+"l")}"))')
            self.nets.setdefault(net, []).append([ref, number])
        self.parts.append([ref, value, footprint, note])

    def text(self, content, x, y, size=1.778):
        self.items.append(f'(text {q(content)} (at {x} {y} 0) '
                          f'{effects(size,"(justify left top)")} (uuid "{uid(self.name+content)}"))')

    def two(self, ref, value, a, b, x, y, kind="R", note=""):
        # Device pin names keep polarity explicit on diodes and capacitors.
        self.part(ref, kind, value, x, y, {"1": a, "2": b}, note=note)

    def save(self):
        folder = ROOT / "hw" / self.name
        folder.mkdir(parents=True, exist_ok=True)
        embedded = [s[0].replace('(symbol '+q(n), '(symbol '+q('A2Ext:'+n), 1)
                    for n, s in self.symbols.items()]
        sch = (f'(kicad_sch (version 20250114) (generator "eeschema") '
               f'(uuid "{self.root}") (paper "{self.paper}") '
               f'(title_block (title {q(self.name)}) (date {q(self.date)}) (rev {q(self.revision)}) '
               f'(comment 1 "Hobby prototype: physical bring-up not yet tested")) '
               f'(lib_symbols {" ".join(embedded)}) {" ".join(self.items)})\n')
        (folder / (self.name + ".kicad_sch")).write_text(sch)
        project = folder / (self.name + ".kicad_pro")
        if not project.exists():
            project.write_text('{"meta": {"filename": "' + self.name + '.kicad_pro", "version": 1}}\n')
        library = '(kicad_symbol_lib (version 20250114) (generator "kicad_symbol_editor")\n'
        library += "\n".join(s[0] for s in self.symbols.values()) + ")\n"
        (folder / "a2ext.kicad_sym").write_text(library)
        (folder / "sym-lib-table").write_text(
            '(sym_lib_table (version 7) (lib (name "A2Ext")(type "KiCad")'
            '(uri "${KIPRJMOD}/a2ext.kicad_sym")(options "")(descr "Project symbols")))\n')
        with (folder / "BOM.csv").open("w") as f:
            writer = csv.writer(f, lineterminator="\n")
            writer.writerow(["Reference", "Value", "Footprint", "Assembly note"])
            writer.writerows(self.parts)
        (folder / "connections.json").write_text(json.dumps(self.nets, indent=2) + "\n")


def base(name, paper="A4"):
    b = Board(name, paper)
    for kind, labels in (("R", ("1", "2")), ("C", ("1", "2")),
                         ("D", ("K", "A")), ("Fuse", ("1", "2")),
                         ("Jumper", ("1", "2"))):
        b.symbol(kind, [(1, labels[0], "passive")], [(2, labels[1], "passive")], 7.62)
    b.symbol("IDC20", [(i, f"{i}", "passive") for i in range(1, 21, 2)],
             [(i, f"{i}", "passive") for i in range(2, 21, 2)], 15.24)
    return b


def carrier_gpio_nets():
    names = {p["gpio"]: p["signal"] for p in PINS["bus"]}
    for p in PINS["idc"]:
        if "gpio" in p:
            names[p["gpio"]] = (p["signal"] if p["gpio"] in (*PINS["uart"].values(), *PINS["onboard"].values())
                                else f'IDC{p["pin"]:02d}_GPIO{p["gpio"]}')
    return names


def idc_nets(mode=None):
    result = {}
    for p in PINS["idc"]:
        if "gpio" in p:
            names = {v: k for k, v in PINS.get(mode, {}).items()} if mode else {}
            result[str(p["pin"])] = names.get(p["gpio"]) if mode else carrier_gpio_nets()[p["gpio"]]
        else:
            result[str(p["pin"])] = p["signal"] if mode is None else (
                p["signal"] if p["signal"] == "GND" or (mode in ("dvi", "mb") and p["pin"] == 19) else None)
    return result


def carrier():
    b = base("a2ext-carrier")
    b.revision = "P3-JP2"
    b.date = "2026-12-29"
    # Labels extend away from symbols so names do not overlap pin numbers.
    b.outward_labels = True
    gpio_nets = carrier_gpio_nets()
    slot = {p["slot"]: p["signal"] for p in PINS["bus"]}
    slot.update({21: "RDY_N", 22: "DMA_N", 23: "INTOUT_N", 24: "DMAOUT_N", 25: "+5V_SLOT",
                 26: "GND", 27: "DMAIN_N", 28: "INTIN_N", 32: "INH_N", 33: "-12V",
                 34: "-5V", 35: "COLORREF", 36: "7M", 37: "Q3", 38: "PH1", 39: "USER1", 50: "+12V"})
    b.symbol("AppleII_Slot", [(i, slot[i], "passive") for i in range(1,26)],
             [(i, slot[i], "passive") for i in range(50,25,-1)], 35.56)
    bus_nets = {p["slot"]: gpio_nets[p["gpio"]] for p in PINS["bus"]}
    nets = {str(i): bus_nets.get(i) for i in slot}
    nets.update({"25": "+5V_SLOT", "26": "GND", "23": "INT_CHAIN", "28": "INT_CHAIN",
                 "24": "DMA_CHAIN", "27": "DMA_CHAIN"})
    nets["19"] = "SLOT19_OPTIONAL"
    b.part("J1", "AppleII_Slot", "Apple II slot, counter-clockwise numbering", 60.96, 73.66, nets)
    b.two("JP1", "SYNC: OPEN except verified slot 7", "SLOT19_OPTIONAL", bus_nets[19], 55.88, 119.38, "Jumper")
    h1 = {1:"VBUS",2:"5V",3:"GND",4:"GND",5:"VREF",6:"GPIO0"}
    h1.update({i+6:f"GPIO{i}" for i in range(1,25)})
    h2 = {1:"GND",2:"GND",3:"3V3_EN",4:"GND",5:"3V3",6:"3V3",7:"GPIO47",8:"RUN"}
    h2.update({i:f"GPIO{56-i}" for i in range(9,31)})
    # H2 rows after RUN: odd contacts descend 47,45,...25; even descend 46,...26.
    h2.update({i:f"GPIO{54-i}" for i in range(9,31,2)})
    h2.update({i:f"GPIO{56-i}" for i in range(10,31,2)})
    power_labels = {"5V": "5V (VSYS)", "VBUS": "VBUS (USB)", "RUN": "RUN (RESET)"}
    b.symbol("WeAct_RP2350B_V1", [(f"H1.{i}",power_labels.get(h1[i],h1[i]),"passive") for i in range(1,31)],
             [(f"H2.{i}",power_labels.get(h2[i],h2[i]),"passive") for i in range(1,31)], 50.8)
    module = {}
    for header, mapping in (("H1",h1),("H2",h2)):
        for number,name in mapping.items():
            net = gpio_nets[int(name[4:])] if name.startswith("GPIO") else {
                "5V":"VSYS", "3V3":"+3V3", "GND":"GND", "RUN":"RUN_N"}.get(name)
            module[f"{header}.{number}"] = net
    b.part("M1", "WeAct_RP2350B_V1", "WeAct RP2350B V1.0 (stock module)", 154.94, 73.66, module,
           note="Stock module, primary flash fitted and U7 absent. Keep R16/R19/R14/U2 intact. H1.2 is VSYS; H1.1 NC on carrier. USB flashing off-host.")
    b.symbol("IDC20", [(p["pin"],p["signal"],"passive") for p in PINS["idc"] if p["pin"] % 2],
             [(p["pin"],p["signal"],"passive") for p in PINS["idc"] if not p["pin"] % 2], 30.48)
    b.part("J2", "IDC20", "Daughterboard IDC20", 241.3, 134.62, idc_nets(),
           note="2x10 male header, 2.54 mm pitch. Right-angle shrouded for ribbon (opening toward right), straight for stacking. Pin 1 upper left. Fit H1/H2 spacers only when stacking.")
    b.two("R4","10k","+3V3","RUN_N",76.2,25.4)
    b.two("JP2","SERIAL","+3V3","JP2_SEL",38.1,160.02,"Jumper",
          note="Vertical 1x2 header, 2.54 mm pitch. Open for CDC, fit shunt for UART0 with selector firmware.")
    b.two("R5","1k 1%","JP2_SEL","LED",96.52,160.02)
    b.two("R6","4.7k 1%","LED","GND",154.94,160.02)
    b.text("JP2 at boot: open = CDC, closed = UART0.\nGPIO25 then drives the status LED.",190.5,155.0,1.524)
    b.two("D1","1N5819","VSYS","+5V_FUSED",96.52,137.16,"D")
    b.two("F1","500mA PTC","+5V_SLOT","+5V_FUSED",38.1,137.16,"Fuse")
    b.two("F2","100mA PTC","+5V_FUSED","+5V_DB",154.94,137.16,"Fuse")
    for i,rail,x,y,value in [(8,"+5V_SLOT",38.1,182.88,"100nF"),
        (9,"VSYS",96.52,182.88,"10uF"),(10,"+3V3",154.94,182.88,"10uF")]:
        b.two(f"C{i}",value,rail,"GND",x,y,"C")
    b.symbol("PowerFlag",[(1,"PWR_FLAG","power_out")],[],7.62)
    for i,net in enumerate(["+3V3","GND"]):
        b.part(f"#FLG0{i+1}","PowerFlag","PWR_FLAG",132.08+i*60.96,25.4,{"1":net})
    b.text("APPLE II / RP2350B CARRIER\nDirect bus; stock module",12.7,12.7,2.032)
    b.text("STOCK MODULE\nKeep R16/R19/R14/U2.\nChoose version without U7.\nKEY/LED are on IDC20.\nNo module rework.",218.44,27.94)
    b.text("SIGNAL LABELS\n_N = active low.\nUART: carrier TX / RX.\nH1.n / H2.n: module pins.\nJP1: open except slot 7.\nIRQ/NMI: low or release.",218.44,58.42)
    b.text("Slot 25 -> F1/D1 -> VSYS.\n5V inputs need powered IOVDD.\nRUN is separate from /RES.\nNo hot-plugging; flash off-host.\nUSB powers off-host flashing.",218.44,88.9)
    b.save()


def vga():
    b = base("a2ext-vga")
    b.revision = "1.0-stock"
    b.part("J1", "IDC20", "Carrier IDC20", 40.64, 66.04, idc_nets("vga"))
    signals={1:"RED",2:"GREEN",3:"BLUE",4:"ID2",5:"GND",6:"RGND",7:"GGND",8:"BGND",
             9:"KEY",10:"SGND",11:"ID0",12:"DDC_SDA",13:"HSYNC",14:"VSYNC",15:"DDC_SCL"}
    b.symbol("VGA_Female",[(i,signals[i],"passive") for i in range(1,16)],
             [("SH","SHELL","passive")],30.48)
    nets={str(i):None for i in range(1,16)}
    nets.update({"1":"VGA_R","2":"VGA_G","3":"VGA_B","13":"VGA_HSYNC","14":"VGA_VSYNC","SH":"GND"})
    nets.update({str(i):"GND" for i in [5,6,7,8,10]})
    b.part("J2","VGA_Female","DE-15HD female",251.46,78.74,nets,
           note="Shell contact modeled as SH; select physical connector before PCB layout")
    for channel, color in enumerate("RGB"):
        for bit, value in enumerate(["2k 1%","1k 1%","500R 1%"]):
            b.two(f"R{channel*3+bit+1}",value,f"{color}{bit}",f"VGA_{color}",
                  91.44+bit*45.72,48.26+channel*30.48)
    b.two("R10","47R","HSYNC","VGA_HSYNC",91.44,139.7)
    b.two("R11","47R","VSYNC","VGA_VSYNC",182.88,139.7)
    b.text("VGA / RGB333 RESISTOR DAC\n640x480 / 60 Hz; 75 ohm monitor termination",12.7,12.7,2.032)
    b.text("R0/G0/B0: LSB (2k). R2/G2/B2: MSB (500 ohm).\nIdeal full-scale: 0.686 V with 3.3 V GPIO and 75 ohm load.\nVerify levels, rise times, and sync timing on hardware.\nIDC power, UART, RUN, KEY and LED are unused.",12.7,165.1)
    b.save()


def dvi():
    b = base("a2ext-dvi")
    b.revision = "1.0-stock"
    b.part("J1", "IDC20", "Carrier IDC20",40.64,76.2,idc_nets("dvi"))
    hdmi={1:"D2_P",2:"D2_SHIELD",3:"D2_N",4:"D1_P",5:"D1_SHIELD",6:"D1_N",
          7:"D0_P",8:"D0_SHIELD",9:"D0_N",10:"CLK_P",11:"CLK_SHIELD",12:"CLK_N",
          13:"CEC",14:"UTILITY",15:"SCL",16:"SDA",17:"GND",18:"+5V",19:"HPD"}
    b.symbol("HDMI_Type_A",[(i,hdmi[i],"passive") for i in range(1,20)],
             [("SH","SHELL","passive")],30.48)
    nets={str(i):None for i in range(1,20)}
    for i in [1,3,4,6,7,9,10,12]:
        nets[str(i)]="TMDS_"+hdmi[i]
    nets.update({str(i):"GND" for i in [2,5,8,11,17]})
    nets.update({"18":"+5V_DB","SH":"GND"})
    b.part("J2","HDMI_Type_A","HDMI Type A THT",251.46,83.82,nets,
           note="Verify chosen connector footprint; SH represents all shell contacts")
    for row,lane in enumerate(["D2","D1","D0","CLK"]):
        for column,polarity in enumerate(["P","N"]):
            signal=f"{lane}_{polarity}"
            b.two(f"R{row*2+column+1}","270R 1%",signal,"TMDS_"+signal,
                  96.52+column*63.5,48.26+row*27.94)
    b.two("C1","100nF","+5V_DB","GND",251.46,139.7,"C")
    b.text("DVI / HDMI TYPE A / RESISTOR-DRIVEN TMDS\n640x480 / 60 Hz; no audio or EDID negotiation",12.7,12.7,2.032)
    b.text("Even GPIO: positive. Odd GPIO: negative.\nlibdvi: invert_diffpairs=false; use 64-bit GPIO masks.\n+5V_DB: fused slot supply. DDC/HPD/CEC: NC.\nStart with direct mating; verify signal integrity and monitor lock.",12.7,165.1)
    b.save()


def mockingboard():
    b = base("a2ext-mb")
    b.date = "2026-12-24"
    b.revision = "PCB-P3-STOCK"
    b.part("J1", "IDC20", "P3 carrier IDC20", 60.96, 76.2, idc_nets("mb"))
    # Use breakout silkscreen labels as terminal identifiers.
    labels = ("SCK", "BCK", "DIN", "LCK", "GND", "VIN")
    b.symbol("HiLetgo_PCM5102A", [(pin, pin, "passive") for pin in labels], [], 35.56)
    b.part("M1", "HiLetgo_PCM5102A", "HiLetgo PCM5102A breakout", 205.74, 76.2,
           dict(SCK="GND", BCK="BCK", DIN="DIN", LCK="LCK", GND="GND", VIN="+5V_DB"),
           note="Six short wires to matching M1 pads. Use the onboard stereo line jack.")
    b.two("R1", "2.2k 1%", "+5V_DB", "VIN_SENSE", 66.04, 132.08)
    b.two("R2", "3.3k 1%", "VIN_SENSE", "GND", 152.4, 132.08)
    b.symbol("C_Polarized", [(1, "+", "passive")], [(2, "-", "passive")], 7.62)
    b.two("C1", "47uF", "+5V_DB", "GND", 228.6, 124.46, "C_Polarized",
          note="Radial electrolytic rated at least 10 V, 6.3 mm diameter, 2.5 mm pitch. Pin 1 (+) to M1 VIN and pin 2 (-) to M1 GND.")
    b.two("C2", "100nF", "+5V_DB", "GND", 228.6, 147.32, "C",
          note="Radial ceramic (104), >=10 V, 5 mm pitch, <=7 x 4.5 mm body.")
    b.text("M1 supply capacitors", 198.12, 99.06, 2.54)
    b.text("Fit both across M1 VIN and GND.", 198.12, 106.68)
    b.text("Electrolytic (10 V minimum), + to VIN", 198.12, 129.54)
    b.text("Ceramic (104)", 198.12, 152.4)
    b.text("Mockingboard stereo line output", 17.78, 17.78, 2.54)
    b.text("Connect by printed terminal name. Use the onboard jack for powered speakers or line input.", 17.78, 27.94)
    b.text("I2S mode: FMT low, XSMT high, DEMP low, FLT low. SCK is grounded.", 17.78, 35.56)
    b.text("Daughterboard power sense", 17.78, 107.95, 2.54)
    b.text("+5V_DB from J1 pin 19 feeds both M1 VIN and R1.", 17.78, 115.57)
    b.text("VIN_SENSE goes to RP2350B GPIO40 (input) via J1 pin 6.", 17.78, 144.78)
    b.text("Expect about 3.0 V at pin 6 when +5V_DB is 5.0 V, even with M1 removed.", 17.78, 152.4)
    b.save()


def ssc():
    b = base("a2ext-ssc")
    b.date, b.revision = "2026-12-29", "AT-3"
    left = "5V GND 3V3 4 3 2 1 0".split()
    right = "5 6 7 8 9 10 20 21".split()
    def row(labels):
        return [(pin, {"6": "AT_RX", "7": "AT_TX"}.get(pin, pin), "passive")
                for pin in labels]
    b.symbol("SuperMini", row(left), row(right))
    idc = {str(p["pin"]): p["signal"] if p["pin"] in (1, 2, 19, 20) else None
           for p in PINS["idc"]}
    module = dict.fromkeys(left + right)
    module.update({"6": "UART_TX", "7": "UART_RX", "5V": "+5V_DB", "GND": "GND"})
    module["3V3"] = "C3_3V3"
    b.part("J1", "IDC20", "Carrier IDC20", 76.2, 88.9, idc, "A2Ext:Socket20",
           "Bottom female 2x10, 2.54 mm pitch. Mate to straight P3 J2 with M2.5 spacers.")
    b.part("M1", "SuperMini", "ESP32-C3 SuperMini", 203.2, 88.9, module,
           "A2Ext:C3_SuperMini", "Two 1x8 sockets, 2.54 mm pitch, 15.24 mm apart. USB toward top.")
    b.text("a2ext-ssc   /   ESP-AT", 30, 25, 4)
    b.text("P3 UART0   /   Close JP2", 30, 45, 2.5)
    b.text("C3 UART1   /   USB at top", 165, 45, 2.5)
    b.symbol("LED", [(2, "A", "passive")], [(1, "K", "passive")], 12.7)
    for i, signal, color, y in [(1, "TX", "green", 125.73), (2, "RX", "red", 143.51)]:
        anode = signal + "_A"
        b.part(f"R{i}", "R", "3.3k", 76.2, y, {"1": "C3_3V3", "2": anode},
               "A2Ext:R_Axial_7.62", "1/4 W axial, 7.62 mm pitch")
        b.part(f"D{i}", "LED", signal + " " + color, 154.94, y,
               {"2": anode, "1": "UART_" + signal}, "A2Ext:LED_D3mm",
               "High efficiency 3 mm, 2.54 mm pitch. Cathode on square pad 1")
    b.text("J1 on underside. Align pin 1 with straight P3 J2. Fit M2.5 spacers at H1 and H2.", 30, 61)
    b.text("115200  8N1   /   No flow control   /   TX and RX named from P3", 30, 54)
    b.text("Active low. Idle HIGH turns both LEDs off. Each LOW sinks about 0.45 mA at Vf = 1.8 V.", 25, 152)
    b.text("Use only M1 3V3 for LEDs. Leave IDC17 open. Brief traffic may be hard to see.", 25, 159)
    b.text("Remove M1 before USB use. Check Wi-Fi burst load on P3 F2 (100 mA hold).", 25, 166)
    b.save()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("board",choices=["carrier", "vga", "dvi", "mb", "ssc"])
    args=parser.parse_args()
    if args.board == "carrier":
        carrier()
    elif args.board == "vga":
        vga()
    elif args.board == "dvi":
        dvi()
    elif args.board == "mb":
        mockingboard()
    elif args.board == "ssc":
        ssc()


if __name__ == "__main__":
    main()
