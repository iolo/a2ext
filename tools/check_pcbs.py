#!/usr/bin/python3
"""Verify schematic/PCB agreement and export two-layer fabrication packages.

Run with the KiCad distribution Python: /usr/bin/python3 tools/check_pcbs.py.
No DRC errors, warnings, unconnected items, parity issues or exclusions are
accepted. --export produces Gerbers, drills, previews and SHA256 manifests.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile
import pcbnew as p
from pcbs import schematic_data

ROOT=Path(__file__).resolve().parents[1]
BOARDS=['a2ext-carrier','a2ext-vga','a2ext-dvi','a2ext-mb','a2ext-ssc']

def run(*args):
    subprocess.run(list(map(str,args)),check=True)

def check(name, export=False):
    folder=ROOT/'hw'/name;file=folder/(name+'.kicad_pcb')
    report=folder/'validation';report.mkdir(exist_ok=True)
    run('kicad-cli','pcb','drc','--refill-zones','--save-board','--schematic-parity','--severity-all','--format','json','-o',report/'drc.json',file)
    result=json.loads((report/'drc.json').read_text())
    for key in ['violations','unconnected_items','schematic_parity']:
        assert not result[key], (name,key,result[key])
    run('kicad-cli','sch','erc','--exit-code-violations','--format','json','-o',report/'erc.json',folder/(name+'.kicad_sch'))
    board=p.LoadBoard(str(file))
    assert board.GetCopperLayerCount()==2
    assert board.GetDesignSettings().GetBoardThickness()==p.FromMM(1.6)
    footprints={f.GetReference():f for f in board.GetFootprints()}
    paths,_=schematic_data(folder)
    for ref,path in paths.items():
        assert footprints[ref].GetPath().AsString()==path,(name,ref,'wrong schematic link')
    # All user-assembled components must have plated leads. The card-edge
    # contacts are the only intentional surface copper pads on the carrier.
    leaded_pads=0
    for ref,f in footprints.items():
        if name=='a2ext-carrier' and ref=='J1': continue
        for pad in f.Pads():
            if not pad.GetNumber(): continue
            assert pad.GetAttribute()==p.PAD_ATTRIB_PTH,(name,ref,pad.GetNumber(),'not through-hole')
            assert not pad.IsOnLayer(p.F_Paste) and not pad.IsOnLayer(p.B_Paste)
            leaded_pads+=1
    contract=json.loads((folder/'connections.json').read_text())
    for net, expected in contract.items():
        actual={(f.GetReference(),pad.GetNumber()) for f in board.GetFootprints() for pad in f.Pads() if pad.GetNetname()=='/'+net}
        wanted={tuple(node) for node in expected if not node[0].startswith('#')}
        assert actual==wanted,(name,net,actual,wanted)
    assert all(t.GetLayer() in [p.F_Cu,p.B_Cu] for t in board.GetTracks())
    if name=='a2ext-carrier':
        edges=board.GetBoardEdgesBoundingBox()
        # Bounding box includes the 0.05 mm outline stroke.
        assert (edges.GetSize()-p.VECTOR2I(p.FromMM(94.745),p.FromMM(74.79))).EuclideanNorm()<=2
        # Measure the parallel sides above the chamfers, independently of J1 pads.
        sides={tuple(sorted((item.GetStart().y,item.GetEnd().y))) + (item.GetStart().x,)
               for item in board.GetDrawings() if item.GetLayer()==p.Edge_Cuts
               and item.GetStart().x==item.GetEnd().x}
        tab=sorted(x for y1,y2,x in sides if (y1,y2)==(118580000,127470000))
        assert tab==[73114000,138646000],tab
        header=footprints['J2']
        assert header.GetFPID().GetLibItemName()=='IDC20_RA' and header.GetLayer()==p.F_Cu
        assert 'H3' in footprints and header.GetOrientationDegrees()==0
        holes=[pad for pad in header.Pads() if pad.GetAttribute()==p.PAD_ATTRIB_NPTH]
        assert len(holes)==2 and all(h.GetDrillSize()==p.VECTOR2I(2700000,2700000) for h in holes)
        standoffs={h.GetPosition().y:h.GetPosition() for h in holes}
        # Component view, mating face toward the right edge. Pin 1 upper left.
        pins={int(pad.GetNumber()):pad for pad in header.Pads() if pad.GetNumber()}
        assert set(pins)==set(range(1,21))
        for number,pad in pins.items():
            x=128.36 if number%2 else 130.9
            y=65.5+((number-1)//2)*2.54
            assert pad.GetPosition()==p.VECTOR2I(round(x*1e6),round(y*1e6)),number
        # A vertical header at J2 mates with the daughterboard in its original orientation.
        origin=pins[1].GetPosition()
        for daughter in BOARDS[1:]:
            other=p.LoadBoard(str(ROOT/'hw'/daughter/(daughter+'.kicad_pcb')))
            parts={f.GetReference():f for f in other.GetFootprints()}
            socket={int(a.GetNumber()):a.GetPosition() for a in parts['J1'].Pads()}
            translation=origin-socket[1]
            for n,pad in pins.items():
                assert socket[n]+translation==pad.GetPosition(),(daughter,n)
            for h in ('H1','H2'):
                expected=parts[h].GetPosition()+translation
                assert standoffs.get(expected.y)==expected,(daughter,h)
        print('All 20 pins and both stacking holes align on', len(BOARDS)-1, 'daughterboards')
        pads={pad.GetNumber():pad for pad in footprints['J1'].Pads()}
        assert len(pads)==50
        for i in range(1,26):
            assert pads[str(i)].GetPosition()==pads[str(51-i)].GetPosition()
            assert pads[str(i)].GetPosition()==p.VECTOR2I(p.FromMM(75.4)+(i-1)*p.FromMM(2.54),p.FromMM(123.66))
            assert pads[str(i)].IsOnLayer(p.F_Cu) and not pads[str(i)].IsOnLayer(p.B_Cu)
            assert pads[str(51-i)].IsOnLayer(p.B_Cu) and not pads[str(51-i)].IsOnLayer(p.F_Cu)
            assert not pads[str(i)].IsOnLayer(p.F_Paste)
        assert len(list(footprints['M1'].Pads()))==60
        assert {z.GetLayer() for z in board.Zones() if z.GetIsRuleArea()}=={p.F_Cu,p.B_Cu}
        assert all(max(t.GetStart().y,t.GetEnd().y)+(t.GetWidth(p.F_Cu) if isinstance(t,p.PCB_VIA) else t.GetWidth())/2 <= p.FromMM(120.5)
                   for t in board.GetTracks()), 'routing in slot-contact wiping area'
    else:
        socket=footprints['J1']
        assert socket.GetLayer()==p.B_Cu
        assert {pad.GetNumber() for pad in socket.Pads()}=={str(n) for n in range(1,21)}
        for pad in socket.Pads():
            n=int(pad.GetNumber())
            x=70 if n%2 else 72.54
            y=73+((n-1)//2)*2.54
            assert pad.GetPosition()==p.VECTOR2I(round(x*1e6),round(y*1e6)),(name,n)
        for ref,y in [('H1',67),('H2',104)]:
            assert footprints[ref].GetPosition()==p.VECTOR2I(p.FromMM(80),p.FromMM(y))
        assert footprints['M1' if name in ('a2ext-mb', 'a2ext-ssc') else 'J2'].GetLayer()==p.F_Cu
    if name == 'a2ext-ssc':
        assert set(footprints) == {'J1', 'J2', 'J3', 'M1', 'H1', 'H2'}
        for ref, fp, x in [('J2', 'PinHeader4', 78), ('J3', 'PinSocket4', 84)]:
            header = footprints[ref]
            assert header.GetFPID().GetLibItemName() == fp
            for i in range(4):
                pad = header.FindPadByNumber(str(i+1))
                assert pad.GetPosition() == p.VECTOR2I(p.FromMM(x), 85620000-i*2540000)
        assert leaded_pads == 44 and socket.GetFPID().GetLibItemName() == 'Socket20'
        assert all(f.GetLayer() == p.F_Cu for ref, f in footprints.items() if ref != 'J1')
        carrier = p.LoadBoard(str(ROOT/'hw/a2ext-carrier/a2ext-carrier.kicad_pcb'))
        header = carrier.FindFootprintByReference('J2')
        offset = header.FindPadByNumber('1').GetPosition() - socket.FindPadByNumber('1').GetPosition()
        for pad in socket.Pads():
            assert pad.GetPosition() + offset == header.FindPadByNumber(pad.GetNumber()).GetPosition()
        def bores(parts, delta):
            return sorted((pad.GetPosition().x + delta.x, pad.GetPosition().y + delta.y)
                          for part in parts for pad in part.Pads()
                          if pad.GetAttribute() == p.PAD_ATTRIB_NPTH and pad.GetDrillSize() == p.VECTOR2I(2700000,2700000))
        mounts = bores([footprints['H1'], footprints['H2']], offset)
        assert len(mounts) == 2 and mounts == bores([header], p.VECTOR2I(0,0))
        for x, row in [(89, '5V GND 3V3 4 3 2 1 0'), (104.24, '5 6 7 8 9 10 20 21')]:
            for i, pin in enumerate(row.split()):
                pad = footprints['M1'].FindPadByNumber(pin)
                assert pad.GetPosition() == p.VECTOR2I(round(x*1e6), 82000000+i*2540000)
    stats={'board':name,'revision':'P3-JP2' if name=='a2ext-carrier' else 'PCB-P3-STOCK',
           'assembly':'through-hole; socketed stock module' if name=='a2ext-carrier' else 'through-hole',
           'through_hole_component_pads':leaded_pads,'smd_component_pads':0,
           'copper_layers':2,'thickness_mm':1.6,
           'drc_violations':0,'unconnected_items':0,'schematic_parity_issues':0,
           'contract_nets_checked':len(contract),
           'tracks':sum(not isinstance(t,p.PCB_VIA) for t in board.GetTracks()),
           'vias':sum(isinstance(t,p.PCB_VIA) for t in board.GetTracks()),
           'routing_lengths_mm':{net:round(sum(t.GetLength()/1e6 for t in board.GetTracks() if not isinstance(t,p.PCB_VIA) and t.GetNetname()=='/'+net),4) for net in contract}}
    if name == 'a2ext-ssc':
        stats['revision'] = 'AT-5'
        stats['stacking_geometry_checked'] = 'P3 J2 pins 1-20 and both 2.7 mm mounting holes'
    if name=='a2ext-carrier':
        stats['stacking_geometry_checked']=BOARDS[1:]
        stats['outline_mm']=[94.695,74.74]
        stats['slot_tab_width_mm']=(tab[1]-tab[0])/1e6
        rules=json.loads((folder/(name+'.kicad_pro')).read_text())['board']['design_settings']['rules']
        stats['minimum_clearance_mm']=rules['min_clearance']
        stats['minimum_track_mm']=min(t.GetWidth() for t in board.GetTracks()
                                      if not isinstance(t,p.PCB_VIA))/1e6
        assert min(rules['min_clearance'],rules['min_track_width'],stats['minimum_track_mm'])>=.20
    if name=='a2ext-dvi':
        stats['tmds_output_pairs']={}
        for lane in ['D0','D1','D2','CLK']:
            base='TMDS_'+lane
            lengths=[stats['routing_lengths_mm'][base+'_'+side] for side in ['P','N']]
            tracks=[t for t in board.GetTracks() if t.GetNetname() in ['/'+base+'_P','/'+base+'_N']]
            skew=round(abs(lengths[0]-lengths[1]),4)
            assert skew<.1,(lane,skew)
            assert not any(isinstance(t,p.PCB_VIA) for t in tracks)
            assert len({t.GetLayer() for t in tracks})==1
            stats['tmds_output_pairs'][lane]={'positive_mm':lengths[0],'negative_mm':lengths[1],
                'skew_mm':skew,'vias':sum(isinstance(t,p.PCB_VIA) for t in tracks),
                'copper_layers':sorted({board.GetLayerName(t.GetLayer()) for t in tracks})}
        stats['tmds_output_length_tuned']=True
        stats['tmds_complete_path_length_tuned']=False
        stats['tmds_impedance_controlled']=False
        assert footprints['J2'].GetFPID().GetLibItemName()=='HDMI_Kycon_THT'
        connector=list(footprints['J2'].Pads())
        signals={pad.GetNumber():pad for pad in connector if pad.GetNumber().isdigit()}
        assert set(signals)=={str(number) for number in range(1,20)}
        for number in range(1,20):
            pad=signals[str(number)]
            local_y=((number-1)//2)*1.155+(.5775 if number%2==0 else 0)
            expected=p.VECTOR2I(p.FromMM(100.6-local_y),p.FromMM(88+(1 if number%2==0 else 0)))
            assert (pad.GetPosition()-expected).EuclideanNorm()<=2
            assert pad.GetDrillSize()==p.VECTOR2I(p.FromMM(.55),p.FromMM(.55))
        shell=[pad for pad in connector if pad.GetNumber()=='SH']
        assert len(shell)==4
        for pad in shell:
            assert sorted([pad.GetDrillSize().x,pad.GetDrillSize().y])==[p.FromMM(.9),p.FromMM(2.7)]
    (report/'summary.json').write_text(json.dumps(stats,indent=2)+'\n')
    if export:
        fab=folder/'gerbers';fab.mkdir(exist_ok=True)
        run('kicad-cli','pcb','export','gerbers','--layers','F.Cu,B.Cu,F.Mask,B.Mask,F.Silkscreen,B.Silkscreen,F.Paste,B.Paste,Edge.Cuts','--subtract-soldermask','-o',str(fab)+'/',file)
        run('kicad-cli','pcb','export','drill','--format','excellon','--excellon-units','mm','--excellon-separate-th','--generate-report','--report-path',report/'drill-report.txt','-o',str(fab)+'/',file)
        required=['-F_Cu.gtl','-B_Cu.gbl','-F_Mask.gts','-B_Mask.gbs','-Edge_Cuts.gm1','-PTH.drl','-NPTH.drl']
        for suffix in required: assert (fab/(name+suffix)).is_file(),suffix
        if name=='a2ext-dvi':
            assert len(re.findall(r'^X[^\n]*G85X[^\n]*$',(fab/(name+'-PTH.drl')).read_text(),re.M))==4
        previews=folder/'previews';previews.mkdir(exist_ok=True)
        for side,layer in [('top','F'),('bottom','B')]:
            run('kicad-cli','pcb','export','svg','--layers',layer+'.Cu,'+layer+'.Silkscreen,Edge.Cuts','--mode-single','--fit-page-to-board','--exclude-drawing-sheet',*(['--mirror'] if side=='bottom' else []),'-o',previews/(side+'.svg'),file)
        run('kicad-cli','pcb','export','svg','--layers','F.Fab,F.Silkscreen,Edge.Cuts','--sketch-pads-on-fab-layers','--mode-single','--fit-page-to-board','--exclude-drawing-sheet','-o',previews/'assembly-top.svg',file)
        for svg in previews.glob('*.svg'):
            svg.write_text('\n'.join(line.rstrip() for line in svg.read_text().splitlines())+'\n')
        files=list(sorted(fab.iterdir()))
        manifest={str(f.relative_to(folder)):hashlib.sha256(f.read_bytes()).hexdigest() for f in [file,folder/(name+'.kicad_sch'),*files]}
        (report/'sha256.json').write_text(json.dumps(manifest,indent=2)+'\n')
        with zipfile.ZipFile(folder/(name+'-gerbers.zip'),'w',zipfile.ZIP_DEFLATED) as archive:
            for f in files:archive.write(f,f.name)
        print(name,'Gerber and drill ZIP exported',flush=True)
    print(name,'DRC, ERC, schematic parity and',len(contract),'contract nets passed',flush=True)
    return board

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('boards',nargs='*',default=BOARDS,choices=BOARDS)
    parser.add_argument('--export',action='store_true')
    args=parser.parse_args()
    for name in args.boards:
        check(name,args.export)

if __name__=='__main__':main()
