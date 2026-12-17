"""Stage The Curator's Dark Wanderer appearance; never starts/installs the game.

Only owned graphics references change. The original Wanderer, NPC services,
town placements, stock, localization and configuration are preserved.
"""
from pathlib import Path
import argparse,json,re
from prepare_data import table,append_row,sha,EXCEL,NAME,NPC

MODEL_DONOR='darkwanderer'
MODEL_ROW='madmike_curator'
NPC_IDS=[NPC]+[NPC+f'_act{i}' for i in range(2,6)]


def owned_assets():
    resources=Path(__file__).resolve().parents[1]/'resources'
    result={}
    for branch in ['npc','enemy']:
        root=Path('data/hd/character')/branch
        result[root/(MODEL_ROW+'.json')]=resources/'curator-model.json'
        result[root/MODEL_ROW/(MODEL_ROW+'_state_machine.json')]=resources/'curator-state-machine.json'
        for name in ['combined.animations','combined.timelines']:
            result[root/MODEL_ROW/'animation'/name]=resources/('curator-'+name)
    return result


def graphics_table(raw):
    header,rows=table(raw)
    required={'Id','SizeX','SizeY','inert','isSel','mNU','dNU','TR','TotalPieces'}
    if not required.issubset(header):raise ValueError('Missing model/interaction columns in MonStats2.')
    donor,=[r for r in rows if r['Id']==MODEL_DONOR]
    merchant,=[r for r in rows if r['Id']=='gheed']
    values=donor|{'Id':MODEL_ROW}
    # Keep the donor's components, neutral/walk directions and visual height.
    # Preserve the merchant's footprint, inert/selectable flags and safe modes.
    fields=['Height','SizeX','SizeY','MeleeRng','restore','isSel','alSel','soft','inert','compositeDeath']
    fields += [k for k in header if re.fullmatch(r'm(?:DT|NU|WL|GH|A1|A2|BL|SC|S[1-4]|DD|KB|SQ|RN)',k)]
    for key in fields:
        if key in header:values[key]=merchant[key]
    values['*hcIdx']=str(sum(bool(r['Id'] and r['Id']!='Expansion') for r in rows))
    if '*Creator' in header:values['*Creator']='MadMike'
    existing=[r for r in rows if r['Id']==MODEL_ROW]
    if existing:
        if len(existing)!=1:raise ValueError('Ambiguous Curator graphics row.')
        values['*hcIdx']=existing[0].get('*hcIdx','')
        if any(existing[0].get(k,'')!=values.get(k,'') for k in header):raise ValueError('Existing Curator graphics row was customized; review before replacing it.')
        return raw
    updated=append_row(raw,values)
    assert updated.startswith(raw)
    return updated


def appearance_rows(raw):
    header,rows=table(raw)
    required={'Id','BaseId','NameStr','MonStatsEx','Code','AI','npc','interact','inventory','inTown'}
    if not required.issubset(header):raise ValueError('Missing NPC/model columns in MonStats.')
    donor,=[r for r in rows if r['Id']==MODEL_DONOR]
    if not donor['Code']:raise ValueError('Dark Wanderer graphics token is missing.')
    ids={r['Id']:r for r in rows if r['Id'] in NPC_IDS}
    if set(ids)!=set(NPC_IDS):raise ValueError('The five Curator identities must exist before staging this update.')
    for key,row in ids.items():
        if row['BaseId']!=key or row['NameStr']!=NAME or any(row[k]!='1' for k in ['npc','interact','inventory','inTown']) or row['AI']!='Npc':
            raise ValueError('Unexpected Curator identity or merchant behavior.')
    result=[]
    for line in raw.splitlines(keepends=True):
        ending=b'\r\n' if line.endswith(b'\r\n') else b'\n' if line.endswith(b'\n') else b''
        body=line[:-len(ending)] if ending else line
        cells=body.decode('utf-8-sig').split('\t')
        if len(cells)<=header.index('Id') or cells[header.index('Id')] not in ids:
            result.append(line);continue
        if len(cells)!=len(header):raise ValueError('Curator row does not match the active header.')
        cells[header.index('MonStatsEx')]=MODEL_ROW;cells[header.index('Code')]=donor['Code']
        result.append('\t'.join(cells).encode()+ending)
    updated=b''.join(result)
    after_header,after=table(updated)
    expected=[r|{'MonStatsEx':MODEL_ROW,'Code':donor['Code']} if r['Id'] in ids else r for r in rows]
    assert after_header==header and after==expected
    return updated


def appearance_aliases(raw):
    before=json.loads(raw.decode('utf-8-sig'))
    if not isinstance(before.get(MODEL_DONOR),str):raise ValueError('Dark Wanderer HD mapping is absent or not a native asset name.')
    result=raw
    owned=NPC_IDS+[MODEL_ROW]
    for key in owned:
        if key not in before:
            if key!=MODEL_ROW:raise ValueError('Missing Curator HD identity: '+key)
            end=result.rfind(b'}')
            result=result[:end].rstrip()+b',\n\t'+json.dumps(key).encode()+b': '+json.dumps(MODEL_ROW).encode()+b'\n'+result[end:]
            continue
        if before[key] not in ['gheed',before[MODEL_DONOR],MODEL_ROW]:
            raise ValueError('The Curator graphics alias was customized; review before replacing it.')
        pattern=rb'("'+re.escape(key.encode())+rb'"\s*:\s*)"(?:[^"\\]|\\.)*"'
        result,count=re.subn(pattern,lambda m:m[1]+json.dumps(MODEL_ROW).encode(),result)
        if count!=1:raise ValueError('Ambiguous Curator HD mapping.')
    assert json.loads(result.decode('utf-8-sig'))==before|{k:MODEL_ROW for k in owned}

    return result


def stage(package,base,output):
    changes={};originals={}
    for rel,update in [(EXCEL/'monstats.txt',appearance_rows),(EXCEL/'monstats2.txt',graphics_table),
                       (Path('data/hd/character/monsters.json'),appearance_aliases)]:
        target=package/rel
        raw=target.read_bytes() if target.is_file() else (base/rel).read_bytes()
        originals[str(rel)]=sha(target.read_bytes()) if target.is_file() else None
        updated=update(raw);out=output/rel;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(updated)
        changes[str(rel)]=sha(updated)
    for rel,source in owned_assets().items():
        target=package/rel;raw=source.read_bytes()
        if target.is_file() and target.read_bytes()!=raw:
            # The known pre-silencing bundle is safe to migrate; custom assets stay protected.
            if source.name=='curator-combined.timelines' and sha(target.read_bytes()) in {'4c5729810f464a20cdea3ea6c5eda8b5a7f694152ebb4d9a8a925942c10259cc','6bc47d3aa90f9c687135d824783875ff03ad9c94b76b6745d30706b529678000'}:
                originals[str(rel)]=sha(target.read_bytes())
                out=output/rel;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(raw);changes[str(rel)]=sha(raw)
                continue
            # Accept only the last unmodified Curator descriptor for this migration.
            old_bytes=target.read_bytes().replace(b'data/hd/character/enemy/darkwanderer/darkwanderer_state_machine.json',b'data/hd/character/enemy/madmike_curator/madmike_curator_state_machine.json')
            if source.name=='curator-state-machine.json':old_bytes=old_bytes.replace(b'data/hd/character/enemy/darkwanderer/animation/',b'data/hd/character/enemy/madmike_curator/animation/')
            previous=json.loads(old_bytes) if target.suffix=='.json' else None
            if source.name=='curator-state-machine.json' and previous.get('name')=='darkwanderer_statemachine':previous['name']='madmike_curator_statemachine'
            current=json.loads(raw) if target.suffix=='.json' else None
            if previous is None or current is None:raise ValueError('Private Curator asset was customized; review before replacing it.')
            for entity in previous.get('entities',[]):entity['components']=[c for c in entity['components'] if c['type'] not in ['AimLayersComponent','LookAtAnimationControlComponent']]
            if previous!=current:raise ValueError('Private Curator descriptor was customized; review before replacing it.')
        originals[str(rel)]=sha(target.read_bytes()) if target.is_file() else None
        out=output/rel;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(raw);changes[str(rel)]=sha(raw)
    result={'author':'MadMike','donor':MODEL_DONOR,'graphics_row':MODEL_ROW,'npc_ids':NPC_IDS,
            'package':str(package),'base':str(base),'originals':originals,'staged':changes,
            'scope':'Only owned graphics aliases/row and private NPC/enemy descriptors; original Wanderer and merchant behavior unchanged.'}
    (output/'model-manifest.json').write_text(json.dumps(result,indent=2)+'\n')
    return result


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--package',type=Path,required=True);p.add_argument('--base',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);print(json.dumps(stage(a.package,a.base,a.output),indent=2))
