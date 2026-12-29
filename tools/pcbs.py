#!/usr/bin/python3
"""Create the two-layer prototype PCBs. Requires KiCad 10 pcbnew.

Placement regeneration replaces boards; route via exported DSN and import SES
with --import-session. Fabrication release is handled by check_pcbs.py.
"""
import argparse
import csv
import json
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import pcbnew as p

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / 'hw/a2ext.pretty'
MM = p.FromMM

def v(x, y):
    return p.VECTOR2I(MM(x), MM(y))

def layers(*items):
    result=p.LSET()
    for layer in items: result.AddLayer(layer)
    return result

def schematic_data(folder):
    with tempfile.TemporaryDirectory(prefix='a2ext-pcb-netlist-') as tmp:
        file=Path(tmp)/'nets.xml'
        subprocess.run(['kicad-cli','sch','export','netlist','--format','kicadxml','-o',str(file),str(folder/(folder.name+'.kicad_sch'))],check=True)
        tree=ET.parse(file)
        sch=(folder/(folder.name+'.kicad_sch')).read_text()
        root=re.search(r'\(uuid "([^"]+)"',sch)[1]
        # Flat sheets. KiCad exports each component's own symbol UUID.
        paths={c.get('ref'):f"/{root}/{c.findtext('tstamps')}" for c in tree.findall('./components/comp')}
        return paths, {(node.get('ref'),node.get('pin')):net.get('name') for net in tree.findall('.//nets/net') for node in net.findall('node')}

def line(parent, a, b, layer, width=0.15):
    s = p.PCB_SHAPE(parent)
    s.SetShape(p.SHAPE_T_SEGMENT)
    s.SetStart(v(*a)); s.SetEnd(v(*b)); s.SetLayer(layer); s.SetWidth(MM(width))
    parent.Add(s)

def text(board, content, x, y, size=1, layer=p.F_SilkS):
    t = p.PCB_TEXT(board); t.SetText(content); t.SetPosition(v(x,y))
    t.SetTextSize(v(size,size)); t.SetTextThickness(MM(0.15)); t.SetLayer(layer)
    board.Add(t)

# Offsets from carrier J2 pin 1 to the two daughterboard standoffs.
STACK_HOLES = ((10,-6),(10,31))
J2_ORIGIN = (128.36,65.5)


def local_copy(source, name):
    lib, item = source.split(':')
    f = p.FootprintLoad('/usr/share/kicad/footprints/'+lib+'.pretty', item)
    f.SetFPID(p.LIB_ID('A2Ext', name)); f.SetReference('REF**')
    if name=='IDC20_RA':
        # Alternate assemblies share one footprint. The cable shroud overhangs
        # the empty H1 bore. Only the straight header uses the standoffs.
        for x,y in STACK_HOLES:
            pad=p.PAD(f); pad.SetAttribute(p.PAD_ATTRIB_NPTH)
            pad.SetShape(p.PAD_SHAPE_CIRCLE); pad.SetPosition(v(x,y))
            pad.SetSize(v(2.7,2.7)); pad.SetDrillSize(v(2.7,2.7))
            pad.SetLayerSet(layers(p.F_Cu,p.B_Cu,p.F_Mask,p.B_Mask)); f.Add(pad)
        for item in list(f.GraphicalItems()):
            if (item.GetLayer()==p.F_SilkS and item.GetStart()==v(4.27,-5.21)
                    and item.GetEnd()==v(13.39,-5.21)):
                item.SetEnd(v(8.4,-5.21))
                line(f,(11.6,-5.21),(13.39,-5.21),p.F_SilkS,.12)
    # Stock connector side outlines end too close to the intended PCB edge.
    if name=='VGA_DE15':
        for item in f.GraphicalItems():
            if item.GetLayer()==p.F_SilkS and isinstance(item,p.PCB_SHAPE):
                for get,setter in [(item.GetStart,item.SetStart),(item.GetEnd,item.SetEnd)]:
                    point=get()
                    if name=='VGA_DE15' and point.y>MM(6.53): point.y=MM(6.53)
                    setter(point)
    p.PCB_IO_MGR.FindPlugin(p.PCB_IO_MGR.KICAD_SEXP).FootprintSave(str(LIB), f)
    return name

def mb_libraries():
    local_copy('Capacitor_THT:CP_Radial_D6.3mm_P2.50mm', 'CP_Radial_6.3')
    # Wire termination only. No assumed DAC module outline or jack overhang.
    f=p.FOOTPRINT(None)
    f.SetFPID(p.LIB_ID('A2Ext','PCM5102A_Wires'))
    f.SetReference('REF**'); f.SetValue('PCM5102A_Wires')
    f.SetAttributes(p.FP_THROUGH_HOLE)
    for i,label in enumerate(('SCK','BCK','DIN','LCK','GND','VIN')):
        pad=p.PAD(f); pad.SetNumber(label); pad.SetPosition(v(0,i*2.54))
        pad.SetAttribute(p.PAD_ATTRIB_PTH)
        pad.SetShape(p.PAD_SHAPE_CIRCLE if i else p.PAD_SHAPE_RECT)
        pad.SetSize(v(1.9,1.9)); pad.SetDrillSize(v(1,1))
        pad.SetLayerSet(layers(p.F_Cu,p.B_Cu,p.F_Mask,p.B_Mask)); f.Add(pad)
    for layer,width in [(p.F_SilkS,.15),(p.F_CrtYd,.05),(p.F_Fab,.1)]:
        corners=[(-1.4,-1.4),(1.4,-1.4),(1.4,14.1),(-1.4,14.1)]
        for a,z in zip(corners,corners[1:]+corners[:1]): line(f,a,z,layer,width)
    f.Reference().SetPosition(v(0,-3)); f.Value().SetVisible(False)
    p.PCB_IO_MGR.FindPlugin(p.PCB_IO_MGR.KICAD_SEXP).FootprintSave(str(LIB),f)


def mockingboard(b, add, nets):
    add('M1','PCM5102A_Wires',99,75.54)
    for i,label in enumerate(('SCK','BCK','DIN','LCK','GND','VIN')):
        text(b,label,104,75.54+i*2.54)
    add('C1','CP_Radial_6.3',86,88.24,90).Reference().SetPosition(v(81,87))
    add('C2','C_Radial_5',94,88.24,90).Reference().SetPosition(v(94,91.6))
    for ref,x in [('R1',76),('R2',88)]:
        add(ref,'R_Axial_7.62',x,95.86).Reference().SetPosition(v(x+3.81,98.6))
    text(b,'PCM5102A',101,69.9)
    text(b,'47uF',86,92,.85)
    text(b,'100nF',94,80.2,.85)
    text(b,'2k2',79.81,93.3,.85)
    text(b,'3k3',91.81,93.3,.85)

    def trace(net, points, layer=p.F_Cu, width=.25):
        for start,end in zip(points,points[1:]):
            t=p.PCB_TRACK(b); t.SetStart(v(*start)); t.SetEnd(v(*end))
            t.SetWidth(MM(width)); t.SetLayer(layer); t.SetNet(nets[net]); b.Add(t)

    trace('BCK',[(70,75.54),(71.27,74.27),(75,74.27),(78.81,78.08),(99,78.08)])
    trace('DIN',[(70,78.08),(71.27,76.81),(75,76.81),(78.81,80.62),(99,80.62)])
    trace('LCK',[(72.54,75.54),(81,75.54),(88.62,83.16),(90,83.16),(91.5,81.66),(97.5,81.66),(99,83.16)],p.B_Cu)
    trace('VIN_SENSE',[(72.54,78.08),(78,83.54),(78,90.24),(83.62,95.86),(88,95.86)],p.B_Cu)
    trace('+5V_DB',[(70,95.86),(71.27,94.59),(74.73,94.59),(76,95.86),
                    (78.38,95.86),(86,88.24),(94,88.24),(99,88.24)],width=.5)


def libraries():
    mb_libraries()
    LIB.mkdir(exist_ok=True)
    mapping = {
        'R_Axial_7.62':'Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal',
        'C_Radial_5':'Capacitor_THT:C_Rect_L7.0mm_W4.5mm_P5.00mm',
        'Schottky_DO41':'Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal',
        'IDC20':'Connector_IDC:IDC-Header_2x10_P2.54mm_Vertical',
        'IDC20_RA':'Connector_IDC:IDC-Header_2x10_P2.54mm_Horizontal',
        'Socket20':'Connector_PinSocket_2.54mm:PinSocket_2x10_P2.54mm_Vertical',
        'SYNC':'Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical',
        'HDMI_Kycon_THT':'Connector_Video:HDMI_A_Kycon_KDMIX-SL1-NS-WS-B15_VerticalRightAngle',
        'VGA_DE15':'Connector_Dsub:DSUB-15-HD_Socket_Horizontal_P2.29x1.90mm_EdgePinOffset3.03mm_Housed_MountingHolesOffset4.94mm',
    }
    for name, src in mapping.items(): local_copy(src, name)
    # Independent radial PTC drawings from Bourns MF-R dimension table.
    # Body height is an assembly limit; courtyard uses maximum width/thickness.
    for name,width in [('PTC_MF_R050',7.9),('PTC_MF_R010',7.4)]:
        f=p.FOOTPRINT(None);f.SetFPID(p.LIB_ID('A2Ext',name))
        f.SetReference('REF**');f.SetValue(name);f.SetAttributes(p.FP_THROUGH_HOLE)
        for n,x in [('1',0),('2',5.1)]:
            pad=p.PAD(f);pad.SetNumber(n);pad.SetPosition(v(x,0))
            pad.SetAttribute(p.PAD_ATTRIB_PTH);pad.SetShape(p.PAD_SHAPE_CIRCLE)
            pad.SetSize(v(1.8,1.8));pad.SetDrillSize(v(.9,.9))
            pad.SetLayerSet(layers(p.F_Cu,p.B_Cu,p.F_Mask,p.B_Mask));f.Add(pad)
        for layer,margin,w in [(p.F_Fab,0,.1),(p.F_SilkS,.15,.12),(p.F_CrtYd,.4,.05)]:
            left,right=2.55-width/2-margin,2.55+width/2+margin
            low,high=-1.55-margin,1.55+margin
            for a,z in [((left,low),(right,low)),((right,low),(right,high)),((right,high),(left,high)),((left,high),(left,low))]:line(f,a,z,layer,w)
        f.Reference().SetPosition(v(2.55,-3));f.Value().SetVisible(False)
        p.PCB_IO_MGR.FindPlugin(p.PCB_IO_MGR.KICAD_SEXP).FootprintSave(str(LIB),f)
    # Independently drawn contacts measured against the user's Tebl compact
    # reference: 2.54 mm pitch, 1.778 x 7.62 mm fingers, 1/50 opposing.
    edge = p.FOOTPRINT(None)
    edge.SetReference('REF**'); edge.SetValue('Apple II slot')
    edge.SetFPID(p.LIB_ID('A2Ext','AppleII_Edge50'))
    edge.SetAttributes(p.FP_SMD)
    for number in range(1,51):
        pad=p.PAD(edge);pad.SetNumber(str(number));pad.SetAttribute(p.PAD_ATTRIB_SMD)
        pad.SetShape(p.PAD_SHAPE_RECT);pad.SetSize(v(1.778,7.62))
        pad.SetPosition(v(((number-1) if number<=25 else (50-number))*2.54,0))
        pad.SetLayerSet(layers(p.F_Cu,p.F_Mask) if number<=25 else layers(p.B_Cu,p.B_Mask))
        edge.Add(pad)
    p.PCB_IO_MGR.FindPlugin(p.PCB_IO_MGR.KICAD_SEXP).FootprintSave(str(LIB),edge)
    f = p.FOOTPRINT(None); f.SetFPID(p.LIB_ID('A2Ext','WeAct_RP2350B_V1'))
    f.SetReference('REF**'); f.SetValue('WeAct RP2350B V1.0')
    f.SetAttributes(p.FP_THROUGH_HOLE)
    # Vendor top view: H2.1 bottom/inner left, H2.2 top/outer left;
    # H1.1 bottom/outer left, H1.2 top/inner left.
    for header in ('H1','H2'):
        for n in range(1,31):
            x = ((n-1)//2)*2.54
            y = (38.1 if n%2 else 35.56) if header=='H1' else (2.54 if n%2 else 0)
            pad=p.PAD(f); pad.SetNumber(f'{header}.{n}'); pad.SetPosition(v(x,y))
            pad.SetAttribute(p.PAD_ATTRIB_PTH); pad.SetShape(p.PAD_SHAPE_RECT if n==1 else p.PAD_SHAPE_CIRCLE)
            pad.SetSize(v(1.7,1.7)); pad.SetDrillSize(v(1,1)); pad.SetLayerSet(layers(p.F_Cu,p.B_Cu,p.F_Mask,p.B_Mask))
            f.Add(pad)
    # Module perimeter, header courtyards and USB access shown on fabrication.
    for layer, a,b,c,d in [(p.F_Fab,-1.65,-1.524,39.752,39.624),
                          (p.F_CrtYd,-1.3,-1.3,36.86,3.84),
                          (p.F_CrtYd,-1.3,34.26,36.86,39.4)]:
        for start,end in [((a,b),(c,b)),((c,b),(c,d)),((c,d),(a,d)),((a,d),(a,b))]: line(f,start,end,layer,0.05)
    for a,b in [((-1.4,-1.4),(1.4,-1.4)),((-1.4,-1.4),(-1.4,3.9)),((-1.4,39.5),(1.4,39.5))]: line(f,a,b,p.F_SilkS)
    p.PCB_IO_MGR.FindPlugin(p.PCB_IO_MGR.KICAD_SEXP).FootprintSave(str(LIB),f)

def assign_schematic(folder, footprints):
    source=folder/(folder.name+'.kicad_sch')
    data=source.read_text()
    # Only placed instance property blocks, leaving embedded symbols alone.
    pattern=r'(\(symbol \(lib_id.*?\(property "Footprint" )"[^"]*"'
    def update(match):
        s=match.group(0); m=re.search(r'\(property "Reference" "([^"]+)"',s)
        if m and m[1] in footprints:
            s=re.sub(r'(\(property "Footprint" )"[^"]*"',r'\1"A2Ext:'+footprints[m[1]]+'"',s)
        return s
    data=re.sub(pattern,update,data,flags=re.S)
    source.write_text(data)
    with (folder/'BOM.csv').open(newline='') as stream: rows=list(csv.DictReader(stream))
    for row in rows:
        if row['Reference'] in footprints: row['Footprint']='A2Ext:'+footprints[row['Reference']]
    with (folder/'BOM.csv').open('w',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=rows[0].keys(),lineterminator='\n'); writer.writeheader(); writer.writerows(rows)
    (folder/'fp-lib-table').write_text('(fp_lib_table\n (version 7)\n (lib (name "A2Ext")(type "KiCad")(uri "${KIPRJMOD}/../a2ext.pretty")(options "")(descr "a2ext local physical footprints"))\n)\n')
    (folder/'footprints.json').write_text(json.dumps(footprints,indent=2)+'\n')

def build(name):
    folder=ROOT/'hw'/name
    b=p.BOARD(); b.SetCopperLayerCount(2)
    ds=b.GetDesignSettings(); ds.SetBoardThickness(MM(1.6))
    clearance=.20 if name.endswith("carrier") else .15
    ds.m_MinClearance=MM(clearance); ds.m_TrackMinWidth=MM(clearance)
    ds.m_ViasMinSize=MM(.6); ds.m_MinThroughDrill=MM(.3)
    ds.m_CopperEdgeClearance=MM(.25); ds.SetCustomTrackWidth(MM(.25))
    ds.SetCustomViaSize(MM(.6)); ds.SetCustomViaDrill(MM(.3)); ds.UseCustomTrackViaSize(True)
    contract=json.loads((folder/'connections.json').read_text())
    paths,physical_nets=schematic_data(folder)
    nets={}
    for net in contract:
        n=p.NETINFO_ITEM(b,'/'+net);b.Add(n);nets[net]=n
    with (folder/'BOM.csv').open() as stream: values={r['Reference']:r['Value'] for r in csv.DictReader(stream)}
    parts={}; fps={}
    def add(ref, fp, x,y, angle=0, bottom=False):
        f=p.FootprintLoad(str(LIB),fp); f.SetFPID(p.LIB_ID('A2Ext',fp)); f.SetReference(ref);f.SetValue(values[ref]);b.Add(f)
        f.SetPosition(v(x,y));f.SetOrientationDegrees(angle)
        if bottom: f.Flip(v(x,y),False)
        # Match schematic UUID for KiCad schematic/PCB parity.
        path=p.KIID_PATH()
        for uid in paths[ref].strip('/').split('/'):
            path.push_back(p.KIID(uid))
        f.SetPath(path)
        f.Reference().SetTextSize(v(.9,.9));f.Reference().SetTextThickness(MM(.13))
        f.Value().SetVisible(False)
        for pad in f.Pads():
            if not pad.GetNumber(): continue  # Mechanical connector locating holes.
            for net,nodes in contract.items():
                if [ref,pad.GetNumber()] in nodes: pad.SetNet(nets[net]);break
            else:
                # Named singleton NC nets mirror KiCad's physical netlist.
                net=physical_nets[(ref,pad.GetNumber())]
                n=p.NETINFO_ITEM(b,net);b.Add(n);pad.SetNet(n)
        parts[ref]=f;fps[ref]=fp
        return f
    if name.endswith('carrier'):
        # 65.532 mm slot tab centered at X105.88, with 1.27 mm corner chamfers.
        outline=[(50,54),(143.425,54),(144.695,55.27),(144.695,117.31),(143.425,118.58),(138.646,118.58),(138.646,127.47),(137.376,128.74),(74.384,128.74),(73.114,127.47),(73.114,118.58),(50,118.58)]
        add('J1','AppleII_Edge50',75.4,123.66)
        add('M1','WeAct_RP2350B_V1',57.65,66.6)
        # Pin 1 upper left. The mating face points toward the right edge.
        add('J2','IDC20_RA',*J2_ORIGIN).Reference().SetPosition(v(J2_ORIGIN[0]+.1,62))
        add('JP1','SYNC',106,99).Reference().SetPosition(v(102.5,100))
        add('JP2','SYNC',84,56.5).Reference().SetPosition(v(84,61.7))
        text(b,'JP2 OPEN CDC',116,56.5,.9)
        text(b,'CLOSED UART0',116,59,.9)
        for ref,fp,x,y,angle in [
            ('R5','R_Axial_7.62',89,57.5,0),
            ('R6','R_Axial_7.62',101,57.5,0),
            ('F1','PTC_MF_R050',126,111,180),
            ('D1','Schottky_DO41',103,111,0),
            ('C8','C_Radial_5',132,112,0),
            ('C9','C_Radial_5',58,111,0),
            ('F2','PTC_MF_R010',115,99,0),
            ('C10','C_Radial_5',114,88,0),
            ('R4','R_Axial_7.62',72,57.5,0)]:
            f=add(ref,fp,x,y,angle)
            f.Reference().SetPosition(v(x+(-2.55 if angle else 2.5),y+3.6))
        holes=[(54,58)]
        for index,(dx,dy) in enumerate(STACK_HOLES,1):
            x,y=J2_ORIGIN[0]+dx,J2_ORIGIN[1]+dy
            text(b,'H'+str(index),x-5,y,.85)
            for layer in (p.F_Cu,p.B_Cu):
                z=p.ZONE(b); z.SetIsRuleArea(True); z.SetLayer(layer)
                z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True)
                z.SetDoNotAllowPads(False); z.SetDoNotAllowZoneFills(True)
                polygon=z.Outline(); polygon.NewOutline()
                for dx,dy in [(-3,-1.25),(-1.25,-3),(1.25,-3),(3,-1.25),
                              (3,1.25),(1.25,3),(-1.25,3),(-3,1.25)]:
                    polygon.Append(MM(x+dx),MM(y+dy))
                b.Add(z)
        parts['M1'].Reference().SetPosition(v(90,63))
        parts['J1'].Reference().SetPosition(v(87,116))
        text(b,'a2ext carrier / P3 compact JP2',77,78,1.2)
        text(b,'FLASH USB OFF-HOST',77,83,.9)
        text(b,'JP1 OPEN',106,96,.85)
        text(b,'1',J2_ORIGIN[0]-4.1,J2_ORIGIN[1],1)
        text(b,'IDC20',J2_ORIGIN[0]+.1,92,1)
    elif name == 'a2ext-ssc':
        holes = [(70+dx, 73+dy) for dx, dy in STACK_HOLES]
        # Keep the antenna cutout clear of the H2 spacer.
        outline = [(65,62),(110,62),(110,107),(102,107),(102,95),
                   (91,95),(91,107),(65,107)]
        add('J1','Socket20',70,73,bottom=True)
        text(b, 'J1 SOCKET', 71, 65)
        text(b, 'ON BOTTOM', 71, 67)
        text(b, '1', 67.5, 73)
        text(b, 'H1', 80, 63.4, .85)
        text(b, 'H2', 75.5, 104, .85)
        add('M1','C3_SuperMini',89,82).Reference().SetPosition(v(96.62,78))
        for i, label, y in [(1, 'TX', 69), (2, 'RX', 75)]:
            led = add(f'D{i}', 'LED_D3mm', 85.5, y)
            led.Reference().SetPosition(v(85.5, y-2.7))
            text(b, label, 88.3, y-2.7, .95)
            resistor = add(f'R{i}', 'R_Axial_7.62', 99.62, y, 180)
            resistor.Reference().SetPosition(v(95.81, y-2.5))
        text(b, 'a2ext', 105, 68, 1.1)
        text(b, 'SSC AT-3', 105, 70.5, .9)
        text(b, 'USB ^', 96.62, 80)
        text(b, '5V', 86, 82)
        text(b, 'G', 86, 84.54)
        text(b, '6 RX', 107.5, 84.54, .8)
        text(b, '7 TX', 107.5, 87.08, .8)
        def route(net, layer, width, points):
            for start, end in zip(points, points[1:]):
                t = p.PCB_TRACK(b)
                t.SetStart(v(*start))
                t.SetEnd(v(*end))
                t.SetLayer(layer)
                t.SetWidth(MM(width))
                t.SetNet(nets[net])
                b.Add(t)
        route('UART_TX', p.F_Cu, .25, [(70,73),(72,71),(83.5,71),(85.5,69),(88,66.5),
                                       (100,66.5),(108,74.5),(108,82),
                                       (105.46,84.54),(104.24,84.54)])
        route('UART_RX', p.B_Cu, .25, [(72.54,73),(83.5,73),(85.5,75),
                                       (88.5,72),(100,72),(106.5,78.5),
                                       (106.5,86),(105.42,87.08),(104.24,87.08)])
        route('C3_3V3', p.F_Cu, .3, [(89,87.08),(92,84.08),(92,82.62),
                                     (99.62,75),(99.62,69)])
        route('TX_A', p.F_Cu, .3, [(92,69),(88.04,69)])
        route('RX_A', p.F_Cu, .3, [(92,75),(88.04,75)])
        route('+5V_DB', p.B_Cu, .75, [(70,95.86),(72.54,98.4),(81,98.4),
                                      (85,94.4),(85,86),(89,82)])
        route('GND', p.F_Cu, .75, [(72.54,95.86),(80,95.86),(86,89.86),
                                    (86,87.54),(89,84.54)])
    else:
        dvi=name.endswith('dvi')
        outline=[(65,65),(110,65),(110,110),(65,110)]
        add('J1','Socket20',70,73,bottom=True)
        holes=[(80,67),(80,104)]
        if name=='a2ext-mb':
            mockingboard(b,add,nets)
        elif dvi:
            # Rotate upright receptacle so its cable exits the right edge.
            # Source drawing PCB edge is local Y=-9.4 mm.
            f=add('J2','HDMI_Kycon_THT',100.6,88,-90)
            f.Reference().SetPosition(v(103,95))
            for i,y in enumerate([69.8,73.5,77.2,80.9,95,98.7,102.4,106.1],1):
                f=add('R'+str(i),'R_Axial_7.62',90,y)
                f.Reference().SetPosition(v(85,y))
            f=add('C1','C_Radial_5',104,100,-90)
            f.Reference().SetPosition(v(100.5,104))
            # Preserve the reviewed pair geometry while routing remaining nets.
            # This template belongs to the fixed PCB-P2-THT placement above.
            routing=json.loads((folder/'tmds-routing.json').read_text())
            assert routing['revision']=='PCB-P2-THT'
            for segment in routing['segments']:
                assert segment['net'].startswith('TMDS_')
                assert segment['layer'] in ('F.Cu','B.Cu')
                t=p.PCB_TRACK(b);t.SetStart(v(*segment['start_mm']));t.SetEnd(v(*segment['end_mm']))
                t.SetWidth(MM(segment['width_mm']));t.SetLayer(b.GetLayerID(segment['layer']))
                t.SetNet(nets[segment['net']]);t.SetLocked(True);b.Add(t)
        else:
            add('J2','VGA_DE15',103.17,81,90)
            for i in range(1,12):
                f=add('R'+str(i),'R_Axial_7.62',81 if i<=6 else 90.8,73+((i-1)%6)*5)
                f.Reference().SetPosition(v(84.8 if i<=6 else 94.6,75.5+((i-1)%6)*5))
        text(b,'a2ext '+name.removeprefix('a2ext-').upper()+' / THT P3',94,66.9,.85)
        text(b,'J1 SOCKET ON BOTTOM',88,109 if dvi else 107,.85)
    for start,end in zip(outline,outline[1:]+outline[:1]): line(b,start,end,p.Edge_Cuts,.05)
    if name.endswith('carrier'):
        # Keep tracks/vias away from the slot-contact wiping area. Pads remain
        # allowed; routes enter only the board-side ends of the gold fingers.
        for layer in (p.F_Cu, p.B_Cu):
            keepout=p.ZONE(b);keepout.SetIsRuleArea(True);keepout.SetLayer(layer)
            keepout.SetDoNotAllowTracks(True);keepout.SetDoNotAllowVias(True)
            keepout.SetDoNotAllowPads(False);keepout.SetDoNotAllowZoneFills(True)
            poly=keepout.Outline();poly.NewOutline()
            for x,y in [(73.114,120.5),(138.646,120.5),(138.646,128.74),(73.114,128.74)]: poly.Append(MM(x),MM(y))
            b.Add(keepout)
    for i,(x,y) in enumerate(holes,3 if name.endswith("carrier") else 1):
        f=p.FootprintLoad('/usr/share/kicad/footprints/MountingHole.pretty','MountingHole_2.7mm_M2.5');f.SetReference('H'+str(i));f.SetPosition(v(x,y));f.Reference().SetVisible(False);f.Value().SetVisible(False);f.SetAttributes(p.FP_BOARD_ONLY | p.FP_EXCLUDE_FROM_BOM | p.FP_EXCLUDE_FROM_POS_FILES);b.Add(f)
    p.SaveBoard(str(folder/(name+'.kicad_pcb')),b)
    assign_schematic(folder,fps)
    # Persist explicit fabrication and routing minima in project JSON.
    project=json.loads((folder/(name+'.kicad_pro')).read_text())
    rules=project.setdefault('board',{}).setdefault('design_settings',{}).setdefault('rules',{})
    rules.update({'min_clearance':clearance,'min_track_width':clearance,'min_via_diameter':.6,'min_through_hole_diameter':.3,'min_copper_edge_clearance':.25,'min_hole_clearance':.25,'min_hole_to_hole':.25,'min_silk_clearance':.1,'min_silk_text_height':.8,'min_silk_text_thickness':.12})
    project['net_settings']={'classes':[{'name':'Default','clearance':clearance,'track_width':.25,'via_diameter':.6,'via_drill':.3,'diff_pair_width':.15,'diff_pair_gap':.15,'diff_pair_via_gap':.25}],'meta':{'version':4}}
    if name.endswith('carrier'):
        project['net_settings']['classes'].append({'name':'Power','clearance':clearance,'track_width':.5,'via_diameter':.8,'via_drill':.4})
        project['net_settings']['netclass_patterns']=[{'netclass':'Power','pattern':pattern} for pattern in ['/+5V_*','/VSYS']]
    (folder/(name+'.kicad_pro')).write_text(json.dumps(project,indent=2)+'\n')
    if name == 'a2ext-ssc':
        return  # Fully routed above.
    # Reload project before DSN export to use persisted rules.
    b=p.LoadBoard(str(folder/(name+'.kicad_pcb')))
    target=ROOT/'build/pcb'/name;target.mkdir(parents=True,exist_ok=True)
    dsn=target/(name+'.dsn')
    assert p.ExportSpecctraDSN(b,str(dsn))
    # pcbnew's standalone loader does not load project net classes. Make the
    # routing exchange rules explicit instead of accepting its 0.2 mm default.
    exchange=dsn.read_text().replace('(width 200)','(width 250)').replace('(clearance 200)','(clearance 150)').replace('(clearance 50 (type smd_smd))','(clearance 150 (type smd_smd))')
    if name.endswith('carrier'):
        # Router-only access shapes at the board-side finger ends. Physical
        # pads in the PCB and fabrication output retain their full 7.62 mm.
        # DSN Y is inverted: move the router pin centre +3.485 mm upward
        # and use a 0.65 mm contact strip at board Y119.85..120.5.
        for layer in ('F.Cu','B.Cu'):
            old=f'(shape (rect {layer} -889 -3810 889 3810))'
            assert exchange.count(old)==1
            exchange=exchange.replace(old,f'(shape (rect {layer} -889 -325 889 325))')
        exchange, count = re.subn(r'(\(pin Rect\[[TB]\]Pad_1778\.000000x7620\.000000_um \d+ [\d.]+) 0\)', r'\1 3485)', exchange)
        assert count == 50
        power=['/+5V_SLOT','/+5V_FUSED','/+5V_DB','/VSYS']
        start=exchange.index('(class kicad_default');end=exchange.index('(circuit',start)
        members=exchange[start:end]
        for net in power: members=re.sub(re.escape(net)+r'(?=\s)', '',members)
        exchange=exchange[:start]+members+exchange[end:]
        start=exchange.index('  (wiring')
        # Insert inside network, immediately before its closing parenthesis.
        end=exchange.rfind('  )',0,start)
        exchange=exchange[:end]+'    (class Power '+' '.join(power)+' (circuit (use_via "Via[0-1]_600:300_um")) (rule (width 500) (clearance 150)))\n'+exchange[end:]
    if name.endswith('carrier'):
        # Reserve extra space for rounding narrow fanout tracks up to 0.20 mm.
        exchange=exchange.replace('(clearance 150', '(clearance 215')
    dsn.write_text(exchange)
    print(name,'placed and DSN exported',flush=True)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('boards',nargs='*',default=['a2ext-carrier','a2ext-vga','a2ext-dvi'])
    parser.add_argument('--import-session',type=Path)
    parser.add_argument('--finish',action='store_true',help='Add ground pours and enforce minimum trace width after routing')
    args=parser.parse_args()
    if args.finish:
        for name in args.boards:
            file=ROOT/'hw'/name/(name+'.kicad_pcb'); b=p.LoadBoard(str(file))
            _,physical_nets=schematic_data(file.parent)
            for f in b.GetFootprints():
                for pad in f.Pads():
                    desired=physical_nets.get((f.GetReference(),pad.GetNumber()))
                    if desired and pad.GetNetname()!=desired:
                        n=p.NETINFO_ITEM(b,desired);b.Add(n);pad.SetNet(n)
                for pad in f.Pads():
                    # Small local ground islands cannot sustain thermal spokes.
                    contact = (f.GetReference(), pad.GetNumber())
                    if (name=='a2ext-carrier' and contact in {('C10','2'), ('M1','H1.3')}) or (
                            name=='a2ext-dvi' and contact==('J2','SH')):
                        pad.SetLocalZoneConnection(p.ZONE_CONNECTION_FULL)
                if name=='a2ext-vga' and f.GetReference().startswith('R'):
                    i=int(f.GetReference()[1:])
                    f.Reference().SetPosition(v(84.8 if i<=6 else 94.6,75.5+((i-1)%6)*5))
                if name=='a2ext-dvi':
                    for item in b.GetDrawings():
                        if isinstance(item,p.PCB_TEXT) and item.GetText()=='J1 SOCKET ON BOTTOM': item.SetPosition(v(88,109))
                if name!='a2ext-carrier' and f.GetReference()=='J2':
                    for item in f.GraphicalItems():
                        if item.GetLayer()==p.F_SilkS and isinstance(item,p.PCB_SHAPE):
                            for get,setter in [(item.GetStart,item.SetStart),(item.GetEnd,item.SetEnd)]:
                                point=get();point.x=min(point.x,MM(109.7));setter(point)
            for track in b.GetTracks():
                if isinstance(track,p.PCB_VIA): continue
                minimum = .20 if name=='a2ext-carrier' else .15
                if track.GetNetname()=='/+5V_SLOT': minimum=.5
                if track.GetWidth()<MM(minimum): track.SetWidth(MM(minimum))
            if name=='a2ext-carrier':
                # The router may skip the narrow DSN access strip on finger 25.
                # Bring the full 0.50 mm supply directly to C8 in the free channel.
                slot=next(pad for f in b.GetFootprints() if f.GetReference()=='J1'
                          for pad in f.Pads() if pad.GetNumber()=='25')
                if not any(t.GetNetname()=='/+5V_SLOT' and t.GetLayer()==p.F_Cu
                           and max(t.GetStart().y,t.GetEnd().y)>=MM(119.85) for t in b.GetTracks()):
                    path=[(136.36,120.175),(136.36,116.36),(132,112)]
                    for start,end in zip(path,path[1:]):
                        t=p.PCB_TRACK(b); t.SetStart(v(*start)); t.SetEnd(v(*end))
                        t.SetWidth(MM(.5)); t.SetLayer(p.F_Cu); t.SetNet(slot.GetNet()); b.Add(t)
            ground=next(pad.GetNet() for f in b.GetFootprints() for pad in f.Pads() if pad.GetNetname()=='/GND')
            points=[(50.4,54.4),(144.295,54.4),(144.295,118.18),(50.4,118.18)] if name.endswith('carrier') else [(65.4,65.4),(109.6,65.4),(109.6,109.6),(65.4,109.6)]
            existing_layers={z.GetLayer() for z in b.Zones() if not z.GetIsRuleArea()}
            for layer in (p.F_Cu,p.B_Cu):
                if layer in existing_layers: continue
                zone=p.ZONE(b);zone.SetLayer(layer);zone.SetNet(ground);zone.SetLocalClearance(MM(.2));zone.SetMinThickness(MM(.15))
                zone.SetPadConnection(p.ZONE_CONNECTION_THERMAL);zone.SetThermalReliefGap(MM(.2));zone.SetThermalReliefSpokeWidth(MM(.25))
                poly=zone.Outline();poly.NewOutline()
                for x,y in points: poly.Append(MM(x),MM(y))
                b.Add(zone)
            p.SaveBoard(str(file),b)
        return
    if args.import_session:
        for name in args.boards:
            file=ROOT/'hw'/name/(name+'.kicad_pcb');b=p.LoadBoard(str(file))
            assert p.ImportSpecctraSES(b,str(args.import_session/name/(name+'.ses')))
            b.BuildConnectivity();p.SaveBoard(str(file),b)
        return
    if args.boards == ['a2ext-ssc']:
        build('a2ext-ssc')
        return
    if args.boards==['a2ext-mb']:
        mb_libraries()
    elif args.boards==['a2ext-carrier']:
        local_copy('Connector_IDC:IDC-Header_2x10_P2.54mm_Horizontal','IDC20_RA')
    else:
        libraries()
    for name in args.boards: build(name)

if __name__=='__main__': main()
