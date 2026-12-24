#!/usr/bin/python3
"""Build the 90 mm square daughterboard fabrication panel with KiCad 10."""
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

import pcbnew as p
from pcbs import ROOT, line, v

NAME = 'a2ext-panel'
OUT = ROOT/'hw'/NAME
PCB = OUT/(NAME+'.kicad_pcb')
FAB = OUT/'gerbers'
CHECK = OUT/'validation'
# Source boards span (65,65)..(110,110). Rotation about their centre keeps
# both video connectors outside the panel and H1 away from either score.
PARTS = [('mb',0,0,False), ('vga',45,0,False), ('dvi',0,45,True)]
SCORES = [((65,110),(155,110)), ((110,65),(110,155))]


def source(key):
    name = 'a2ext-'+key
    return ROOT/'hw'/name/(name+'.kicad_pcb')


def build():
    for folder in (FAB,CHECK,OUT/'previews'):
        folder.mkdir(parents=True,exist_ok=True)
    base = source('mb')
    shutil.copyfile(base.parent/'fp-lib-table',OUT/'fp-lib-table')
    project = base.with_suffix('.kicad_pro').read_text().replace('a2ext-mb',NAME)
    PCB.with_suffix('.kicad_pro').write_text(project)
    blocks=[]
    with tempfile.TemporaryDirectory() as tmp:
        for key,dx,dy,flip in PARTS:
            file=Path(tmp)/(key+'.kicad_pcb')
            raw=source(key).read_text()
            outlines=re.findall(r'\n\t\(gr_line\n.*?\n\t\)',raw,flags=re.S)
            assert all('(layer "Edge.Cuts")' in edge for edge in outlines)
            assert all(re.search(r'\((?:start|end) '+x+' '+y+r'\)',raw) for x in ('65','110') for y in ('65','110'))
            raw,n=re.subn(r'\n\t\(gr_line\n.*?\n\t\)', '', raw, flags=re.S)
            assert n==4
            file.write_text(raw)
            board=p.LoadBoard(str(file))

            for zone in board.Zones():
                zone.UnFill()
            for item in [*board.GetFootprints(),*board.GetTracks(),*board.GetDrawings(),*board.Zones()]:
                if flip:
                    item.Rotate(v(87.5,87.5),p.EDA_ANGLE(180,p.DEGREES_T))
                item.Move(v(dx,dy))
            if key=="mb":
                corners=[(65,65),(155,65),(155,155),(65,155)]
                for a,b in zip(corners,corners[1:]+corners[:1]):
                    line(board,a,b,p.Edge_Cuts,.05)
                for a,b in SCORES:
                    line(board,a,b,p.User_1,.1)
            p.SaveBoard(str(file),board)
            # Combine KiCad board items after the rigid transformations. Keep
            # local silkscreen references, but isolate all nets and UUIDs.
            data=file.read_text()
            start=data.index('\n\t(footprint ')
            if not blocks:
                blocks.append(data[:start])
            body=data[start:data.index('\n\t(embedded_fonts')]
            body=re.sub(r'\(net "([^"]+)"\)',lambda m:'(net "/'+key+'/'+m[1].lstrip('/')+'")',body)
            body=re.sub(r'\n\t\t\(path "[^"]+"\)','',body)
            # Refill planes with 0.6 mm setback at score centres only.
            def margin(match):
                def clamp(number):
                    return {'109.6':'109.4','110.4':'110.6'}.get(number,number)
                return '(xy '+clamp(match[1])+' '+clamp(match[2])+')'
            first=body.index('\n\t(zone')
            body=body[:first]+re.sub(r'\(xy ([\d.]+) ([\d.]+)\)',margin,body[first:])
            blocks.append(body)
    PCB.write_text(''.join(blocks)+'\n\t(embedded_fonts no)\n)\n')


def run(*args):
    subprocess.run(list(map(str,args)),check=True)


def validate():
    drc=CHECK/'drc.json'
    run('kicad-cli','pcb','drc','--refill-zones','--save-board','--severity-all',
        '--format','json','-o',drc,PCB)
    result=json.loads(drc.read_text())
    assert not result['violations'] and not result['unconnected_items'],drc


    board=p.LoadBoard(str(PCB))
    assert board.GetCopperLayerCount()==2 and board.GetDesignSettings().GetBoardThickness()==1600000
    ids=re.findall(r'\(uuid "([^"]+)"\)',PCB.read_text())
    assert len(set(ids))==len(ids)
    expected=Counter()
    for key,dx,dy,flip in PARTS:
        original=p.LoadBoard(str(source(key)))
        expected.update(geometry(original,key,dx,dy,flip))
    actual=geometry(board)
    assert actual==expected, (list((expected-actual).items())[:2],list((actual-expected).items())[:2])
    distances={'pads_and_holes':min(gap(a.GetBoundingBox()) for f in board.GetFootprints() for a in f.Pads()),
               'tracks':min(gap(t.GetBoundingBox()) for t in board.GetTracks()),
               'planes':min(gap(z.GetFilledPolysList(z.GetLayer()).BBox()) for z in board.Zones())}
    assert len(board.Zones())==6 and min(distances.values())>=.6,distances
    summary=dict(panel_mm=[90,90],score_offsets_mm=[45,45],score_clearance_mm=distances,
                 source_boards=[key for key,*_ in PARTS],drc_violations=0,unconnected_items=0,
                 pads_and_holes=sum(len(list(f.Pads())) for f in board.GetFootprints()),
                 tracks=len(list(board.GetTracks())))
    (CHECK/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')


def gap(box):
    a,c=box.GetOrigin(),box.GetEnd()
    return min(max(110000000-c.x,a.x-110000000),max(110000000-c.y,a.y-110000000))/1e6


def geometry(board,key='',dx=0,dy=0,flip=False):
    """Compare positions to 1 um, retaining layer, net, sizes and drill type."""
    def point(pos):
        x,y=pos.x,pos.y
        if flip:
            x,y=175000000-x,175000000-y
        return round(x/1000)+dx*1000,round(y/1000)+dy*1000
    def net(item):
        name=item.GetNetname()
        return '/'+key+'/'+name.lstrip('/') if key and name else name
    def size(vec):
        return vec.x,vec.y
    result=Counter()
    for f in board.GetFootprints():
        for pad in f.Pads():
            result['pad',f.GetReference(),f.GetLayer(),pad.GetNumber(),point(pad.GetPosition()),
                   net(pad),pad.GetShape(),size(pad.GetSize()),size(pad.GetDrillSize()),
                   pad.GetDrillShape(),round(pad.GetOrientationDegrees())%180]+=1
    for t in board.GetTracks():
        assert not isinstance(t,p.PCB_VIA)
        result['track',net(t),t.GetLayer(),t.GetWidth(),point(t.GetStart()),point(t.GetEnd())]+=1
    return result


def export():
    layers='F.Cu,B.Cu,F.Mask,B.Mask,F.Silkscreen,B.Silkscreen,F.Paste,B.Paste,Edge.Cuts,User.1'
    run('kicad-cli','pcb','export','gerbers','--layers',layers,'--no-netlist',
        '--subtract-soldermask','-o',str(FAB)+'/',PCB)
    score=next(FAB.glob('*User*'))
    cut=FAB/(NAME+'-V-CUT.gbr')
    job=FAB/(NAME+'-job.gbrjob')
    job.write_text(job.read_text().replace(score.name,cut.name))
    score.replace(cut)
    run('kicad-cli','pcb','export','drill','--format','excellon','--excellon-units','mm',
        '--excellon-separate-th','--generate-report','--report-path',CHECK/'drill-report.txt',
        '-o',str(FAB)+'/',PCB)
    assert (FAB/(NAME+'-PTH.drl')).read_text().count('G85')==4
    def segments(path):
        data=path.read_text()
        assert '%FSLAX46Y46*%' in data and '%MOMM*%' in data
        coords=re.findall(r'^X(\d+)Y-(\d+)D0([12])',data,re.M)
        result=[]
        for x,y,code in coords:
            point=(int(x)/1e6,int(y)/1e6)
            if code=='1':
                result.append(frozenset([start,point]))
            start=point
        return Counter(result)
    assert segments(cut)==Counter(map(frozenset,SCORES))
    corners=[(65,65),(155,65),(155,155),(65,155)]
    assert segments(next(FAB.glob('*.gm1')))==Counter(map(frozenset,zip(corners,corners[1:]+corners[:1])))
    run('kicad-cli','pcb','export','svg','--layers','F.Fab,F.Silkscreen,Edge.Cuts,User.1',
        '--mode-single','--fit-page-to-board','--exclude-drawing-sheet',
        '-o',OUT/'previews/assembly.svg',PCB)
    svg=OUT/'previews/assembly.svg'
    svg.write_text('\n'.join(line.rstrip() for line in svg.read_text().splitlines())+'\n')
    with (OUT/'BOM.csv').open('w',newline='') as dest:
        writer=csv.writer(dest,lineterminator='\n')
        writer.writerow(['Board','Reference','Value','Footprint','Assembly note'])
        for key,*_ in PARTS:
            with (source(key).parent/'BOM.csv').open() as stream:
                rows=csv.reader(stream)
                next(rows)
                writer.writerows([key.upper(),*row] for row in rows)
    files=sorted(FAB.iterdir())
    assert len(files)==13
    with zipfile.ZipFile(OUT/(NAME+'-gerbers.zip'),'w',zipfile.ZIP_DEFLATED) as archive:
        for file in files:
            archive.write(file,file.name)
    manifest={str(f.relative_to(ROOT)):hashlib.sha256(f.read_bytes()).hexdigest()
              for f in [PCB,*files,*(source(key) for key,*_ in PARTS)]}
    (CHECK/'sha256.json').write_text(json.dumps(manifest,indent=2)+'\n')


if __name__=='__main__':
    build()
    validate()
    export()
