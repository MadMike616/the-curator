"""Prepare preserving Market configuration/localization changes. MIT, MadMike.

Returns a reviewable plan; installation uses editor_core.commit's shared lock.
"""
from pathlib import Path
from copy import deepcopy
import json,tomllib
import editor_core as core
from market_strings import rows

DEFAULTS={'enabled':True,'listings':40,'refresh_seconds':600,'minimum_lifetime_seconds':1800,'maximum_lifetime_seconds':5400,'sale_lifetime_seconds':86400}
def config(raw):
    text=raw.decode('utf-8-sig');before=tomllib.loads(text)
    if 'market' in before:return raw
    newline='\r\n' if '\r\n' in text else '\n'
    suffix=newline+'[market]'+newline+newline.join(k+' = '+core.value_text(v) for k,v in DEFAULTS.items())+newline
    result=raw+(b'' if raw.endswith(b'\n') else newline.encode())+suffix.encode('utf-8')
    expected=deepcopy(before);expected['market']=DEFAULTS
    assert tomllib.loads(result.decode('utf-8-sig'))==expected
    return result

def strings(raw,used_ids):
    original=json.loads(core.clean_json(raw.decode('utf-8-sig')));owned=rows();keys={r['Key'] for r in owned}
    existing={r['Key']:r for r in original if r.get('Key') in keys}
    if len(existing)!=sum(r.get('Key') in keys for r in original):raise ValueError('Duplicate Market string key.')
    result=raw;added=[];available=(n for n in range(65010,65535) if n not in used_ids)
    for row in owned:
        key=row['Key']
        if key in existing:
            text,start,end,old=core.string_record(result,key);replacement=dict(old)
            replacement.update({k:v for k,v in row.items() if k not in ['id','Key']})
            text=text[:start]+json.dumps(replacement,ensure_ascii=False,indent=2)+text[end:]
            result=(b'\xef\xbb\xbf' if result.startswith(b'\xef\xbb\xbf') else b'')+text.encode('utf-8')
        else:row['id']=next(available);used_ids.add(row['id']);added.append(row)
    if added:
        text=result.decode('utf-8-sig');at=text.rfind(']')
        if at<0:raise ValueError('Localization is not an array.')
        prefix=text[:at].rstrip();separator='' if prefix.endswith(('[',',')) else ','
        text=prefix+separator+'\n'+',\n'.join(json.dumps(r,ensure_ascii=False,indent=2) for r in added)+'\n'+text[at:]
        result=(b'\xef\xbb\xbf' if result.startswith(b'\xef\xbb\xbf') else b'')+text.encode('utf-8')
    after=json.loads(core.clean_json(result.decode('utf-8-sig')))
    assert [r for r in after if r.get('Key') not in keys]==[r for r in original if r.get('Key') not in keys]
    assert len([r for r in after if r.get('Key') in keys])==len(owned)
    return result

def plan(mod):
    mod=Path(mod).resolve();package=mod/(mod.name+'.mpq');language=package/'data/local/lng/strings';used=set()
    for path in language.glob('*.json'):
        for row in json.loads(core.clean_json(path.read_text(encoding='utf-8-sig'))):
            if isinstance(row,dict) and isinstance(row.get('id'),int):used.add(row['id'])
    ui=language/'ui.json';configuration=mod/'d2rloader/config/madmike-town-vendor.toml'
    mirror=mod.parents[1]/'d2rloader/I Hate TOMLs'/mod.name/configuration.name
    originals={p:p.read_bytes() if p.is_file() else None for p in [ui,configuration,mirror]}
    if originals[configuration] is None:raise ValueError('Install the existing Curator in this mod first.')
    return {ui:strings(originals[ui],used),configuration:config(originals[configuration]),mirror:config(originals[mirror] or originals[configuration])},originals
