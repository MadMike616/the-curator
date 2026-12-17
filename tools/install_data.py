"""Merge The Curator's owned data into a loose-file mod. MIT, MadMike.

Plan by default; --apply commits under the shared mod installer lock. It never
starts the loader, enables extended saves, edits characters, or installs a DLL.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse,json,re,sys,tomllib
import editor_core as core,recipe_file
from prepare_data import table,append_row,NPC,NAME,EXCEL
from prepare_model import MODEL_DONOR,MODEL_ROW,graphics_table,owned_assets
from prepare_town_placements import stage as town_plan
from prepare_market import strings as market_strings

VERSION=1
def resources():
    return Path(sys._MEIPASS)/'resources' if getattr(sys,'frozen',False) else Path(__file__).resolve().parents[1]/'resources'

def plan(mod,base,*,recipe=None):
    mod=Path(mod).resolve();base=Path(base).resolve();package=mod/(mod.name+'.mpq')
    if not package.is_dir():raise ValueError('Select the mod root containing its <mod>.mpq folder.')
    changes={};originals={}
    def put(path,raw):
        path=path.resolve()
        if not path.is_relative_to(mod) and not path.is_relative_to(mod.parents[1]/'d2rloader/I Hate TOMLs'/mod.name):raise ValueError('Target escapes this mod.')
        originals[path]=path.read_bytes() if path.is_file() else None;changes[path]=raw
    def read(rel):
        p=package/rel
        return (p if p.is_file() else base/rel).read_bytes()
    raw=read(EXCEL/'monstats.txt');header,rows=table(raw)
    active=[r for r in rows if r.get('Id') and r['Id']!='Expansion']
    donor,=[r for r in active if r['Id']=='gheed'];appearance,=[r for r in active if r['Id']==MODEL_DONOR]
    ids=[NPC]+[NPC+f'_act{i}' for i in range(2,6)]
    for key in ids:
        found=[r for r in active if r['Id']==key]
        if found:
            if len(found)!=1 or found[0]['BaseId']!=key or found[0]['NameStr']!=NAME or found[0]['MonStatsEx']!=MODEL_ROW:raise ValueError('Owned NPC identity collides with existing mod data.')
            continue
        index=len(active)
        if index>=32767:raise ValueError('NPC class is outside the native signed range.')
        row=donor|{'Id':key,'*hcIdx':str(index),'BaseId':key,'NextInClass':'','NameStr':NAME,'MonStatsEx':MODEL_ROW,
          'Code':appearance['Code'],'AI':'Npc','npc':'1','interact':'1','inventory':'1','inTown':'1','enabled':'1','killable':'0',
          'Rarity':'0','minion1':'','minion2':'','PartyMin':'','PartyMax':''}
        raw=append_row(raw,row);active.append(row)
    put(package/EXCEL/'monstats.txt',raw)
    put(package/EXCEL/'monstats2.txt',graphics_table(read(EXCEL/'monstats2.txt')))
    raw=read(EXCEL/'npc.txt');_,rows=table(raw)
    for key in ids:
        if any(r['npc']==key for r in rows):continue
        raw=append_row(raw,{'npc':key,'buy mult':'512','sell mult':'1024','rep mult':'128','max buy':'5000','max buy (N)':'30000','max buy (H)':'35000'})
    put(package/EXCEL/'npc.txt',raw)
    rel=Path('data/hd/character/monsters.json');raw=read(rel);mapping=json.loads(core.clean_json(raw.decode('utf-8-sig')))
    additions={}
    for key in ids+[MODEL_ROW]:
        if key in mapping and mapping[key]!=MODEL_ROW:raise ValueError('Owned HD alias collides with customized data.')
        if key not in mapping:additions[key]=MODEL_ROW
    if additions:
        at=raw.rindex(b'}');raw=raw[:at].rstrip()+b',\n'+json.dumps(additions,indent=2).encode()[1:]+raw[at+1:]
    assert json.loads(core.clean_json(raw.decode('utf-8-sig')))==mapping|additions
    put(package/rel,raw)
    for rel,source in owned_assets().items():
        # The frozen Creator carries the same owned, editable source assets.
        source=resources()/source.name;target=package/rel;raw=source.read_bytes()
        if target.is_file() and target.read_bytes()!=raw:raise ValueError('Owned appearance was customized. Export it before installing default data.')
        put(target,raw)
    rel=Path('data/local/lng/strings/ui.json');raw=read(rel);used=set()
    for directory in (base/'data/local/lng/strings',package/'data/local/lng/strings'):
        for path in directory.glob('*.json'):used.update(int(n) for n in re.findall(rb'"id"\s*:\s*(\d+)',path.read_bytes()))
    translations=json.loads((resources()/'curator_strings.json').read_text(encoding='utf-8'))
    for key in (NAME,'MadMikeVendorScrap','MadMikeVendorScrapAll'):
        values=json.loads(core.clean_json(raw.decode('utf-8-sig')));found=[r for r in values if r.get('Key')==key]
        if found:
            if len(found)!=1 or any(lang not in found[0] for lang in core.LANGUAGES):raise ValueError('Ambiguous/incomplete owned localization.')
            if key==NAME:continue # Preserve a creator's custom merchant name.
            text,start,end,old=core.string_record(raw,key);text=text[:start]+json.dumps(old|translations[key],ensure_ascii=False,indent=2)+text[end:]
        else:
            n=next(n for n in range(65000,0,-1) if n not in used);used.add(n)
            row={'id':n,'Key':key}|translations[key];text=raw.decode('utf-8-sig');at=text.rindex(']');prefix=text[:at].rstrip()
            text=prefix+('' if prefix.endswith(('[',',')) else ',')+'\n'+json.dumps(row,ensure_ascii=False,indent=2)+'\n'+text[at:]
        raw=(b'\xef\xbb\xbf' if raw.startswith(b'\xef\xbb\xbf') else b'')+text.encode('utf-8')
    put(package/rel,market_strings(raw,used))
    with TemporaryDirectory(prefix='curator-towns-') as temporary:
        out=Path(temporary);manifest=town_plan(package,base,out)
        for rel in manifest['staged']:put(package/rel,(out/rel).read_bytes())
    config=mod/'d2rloader/config'/core.CONFIG_NAME;mirror=mod.parents[1]/'d2rloader/I Hate TOMLs'/mod.name/core.CONFIG_NAME
    raw=config.read_bytes() if config.is_file() else b'[iht]\nexclude = false\n'
    document=tomllib.loads(raw.decode('utf-8-sig'))
    if 'iht' not in document:raw+=b'\n[iht]\nexclude = false\n'
    put(config,raw)
    if not mirror.is_file():put(mirror,raw)
    active=mod/recipe_file.RELATIVE
    if not active.is_file():
        template=Path(recipe) if recipe else core.default_recipe_path();recipe_file.read(template);put(active,template.read_bytes())
    token=mod/'d2rloader/config/madmike-town-vendor-install.toml'
    token_raw=b'[install]\ndata_version = 1\n\n[iht]\nexclude = false\nplugin_id = "madmike-town-vendor"\n'
    put(token,token_raw);put(mod.parents[1]/'d2rloader/I Hate TOMLs'/mod.name/token.name,token_raw)
    return changes,originals

def install(mod,base,*,apply=False,recipe=None):
    mod=Path(mod).resolve()
    with core.install_lock():
        if core.running_game():raise RuntimeError('Close the game and D2RLoader before preparing or installing mod data.')
        token=mod/'d2rloader/config/madmike-town-vendor-install.toml'
        if token.is_file() and tomllib.loads(token.read_text(encoding='utf-8-sig')).get('install',{}).get('data_version')==VERSION:return {'complete':True,'changed':[]}
        changes,originals=plan(mod,base,recipe=recipe)
        changed={p:r for p,r in changes.items() if originals[p]!=r}
        result={'complete':False,'apply':apply,'changed':[str(p.relative_to(mod)) if p.is_relative_to(mod) else 'I Hate TOMLs/'+p.name for p in changed]}
        if apply:
            backup=core.commit(mod,changes,originals,backup_root=mod/'d2rloader/plugins/basefiles-and-backups/backups/madmike-town-vendor')
            result.update(complete=True,backup=str(backup))
        return result

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--mod',type=Path,required=True);p.add_argument('--base',type=Path,required=True);p.add_argument('--recipe',type=Path);p.add_argument('--apply',action='store_true');p.add_argument('--report',type=Path);a=p.parse_args()
    try:result=install(a.mod,a.base,apply=a.apply,recipe=a.recipe)
    except Exception as error:
        if a.report:a.report.write_text(json.dumps({'error':str(error)},indent=2),encoding='utf-8')
        raise
    text=json.dumps(result,indent=2)
    if a.report:a.report.write_text(text+'\n',encoding='utf-8')
    print(text)
if __name__=='__main__':main()
