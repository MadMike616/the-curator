"""Stage one independent merchant beside each stash, preserving all other DS1 bytes.

Base files come from Ladik's Casc Viewer (data/global/excel/monpreset.txt,
objpreset.txt and the nine town DS1 files). Existing mod presets take priority.
Only version 18, tag-free presets have been reviewed. The plugin converts a
reserved, otherwise absent marker in each town before units are spawned.
"""
from pathlib import Path
import argparse,json,struct
from prepare_data import ds1_objects,table,sha

PLACEMENTS=[
    (1,'act1/town/townn1.ds1','navi',8,0),
    (1,'act1/town/towne1.ds1','navi',8,0),
    (1,'act1/town/towns1.ds1','navi',8,0),
    (1,'act1/town/townw1.ds1','navi',8,0),
    (2,'act2/town/lutn.ds1','tyrael1',0,8),
    (2,'act2/town/lutw.ds1','tyrael1',0,8),
    (3,'act3/docktown/docktown3.ds1','mephistospirit',0,-8),
    (4,'act4/fort/fortress.ds1','malachai',8,0),
    (5,'expansion/town/townwest.ds1','tyrael3',8,0),
]

def stage(package,base,output,old_act1=False):
    originals={};staged={};placements=[]
    def read(rel):
        target=package/rel
        originals[str(rel)]=sha(target.read_bytes()) if target.is_file() else None
        return (target if target.is_file() else base/rel).read_bytes()
    _,monpresets=table(read(Path('data/global/excel/monpreset.txt')))
    _,objpresets=table(read(Path('data/global/excel/objpreset.txt')))
    for act,name,marker,dx,dy in PLACEMENTS:
        rel=Path('data/global/tiles')/name
        raw=read(rel);offset,objects=ds1_objects(raw)
        if struct.unpack_from('<I',raw,12)[0]!=act-1:raise ValueError(f'Unexpected act in {name}')
        act_rows=[r for r in monpresets if r['Act']==str(act)]
        marker_id,=[i for i,r in enumerate(act_rows) if r['Place']==marker]
        banks={int(r['Index']) for r in objpresets if r['Act']==str(act) and r['ObjectClass']=='Bank'}
        stash,=[r for r in objects if r[0]==2 and r[1] in banks]
        x,y=stash[2]+dx,stash[3]+dy
        replacement=(1,marker_id,x,y,0)
        existing=[i for i,r in enumerate(objects) if r[:2]==(1,marker_id)]
        before=list(objects)
        if existing:
            if len(existing)!=1:raise ValueError(f'Ambiguous marker in {name}')
            index=existing[0]
            # Only migrate the known earlier prototype, or accept an exact
            # existing owned placement. Never commandeer an existing mod NPC.
            if objects[index]!=replacement:
                if not(old_act1 and act==1):raise ValueError(f'Marker already used by another placement in {name}')
                gheed,=[r for r in objects if r[:2]==(1,0)]
                if objects[index]!=(1,marker_id,gheed[2]+7,gheed[3]+3,0):raise ValueError(f'Unknown earlier marker in {name}')
            objects[index]=replacement
        else:
            index=len(objects);objects.append(replacement)
        if any((x-a)**2+(y-b)**2<36 for i,(_,_,a,b,_) in enumerate(objects) if i!=index):
            raise ValueError(f'The candidate overlaps an existing object or NPC in {name}')
        end=offset+4+20*len(before)
        updated=raw[:offset]+struct.pack('<I',len(objects))+b''.join(struct.pack('<5I',*r) for r in objects)+raw[end:]
        _,parsed=ds1_objects(updated)
        assert parsed==objects
        assert [r for i,r in enumerate(parsed) if i!=index]==[r for i,r in enumerate(before) if i!=index]
        target=output/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(updated)
        staged[str(rel)]=sha(updated)
        placements.append({'act':act,'file':name,'marker':marker,'preset':marker_id,'stash':list(stash[2:4]),'merchant':[x,y]})
    # Each act's combined cache otherwise bypasses loose DS1 changes.
    for act in ['act1','act2','act3','act4','expansion']:
        rel=Path('data/global/tiles')/act/'combined_ds1.bin'
        target=package/rel
        originals[str(rel)]=sha(target.read_bytes()) if target.is_file() else None
        if not target.is_file() or target.stat().st_size:
            out=output/rel;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(b'')
            staged[str(rel)]=sha(b'')
    result={'placements':placements,'originals':originals,'staged':staged}
    (output/'town-placements.json').write_text(json.dumps(result,indent=2)+'\n')
    return result

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--package',type=Path,required=True);p.add_argument('--base',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True);p.add_argument('--migrate-act1-prototype',action='store_true');a=p.parse_args()
    a.output.mkdir(parents=True,exist_ok=True)
    print(json.dumps(stage(a.package,a.base,a.output,a.migrate_act1_prototype),indent=2))
