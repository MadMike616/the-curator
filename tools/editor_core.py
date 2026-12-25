"""Maintainer data model and preserving saves for The Curator. MIT, MadMike."""
from __future__ import annotations

from contextlib import contextmanager
from copy import deepcopy
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
import csv
import ctypes
import hashlib
import io
import json
import math
import os
import re
import shutil
import subprocess
import tomllib

PLUGIN_ID = 'madmike-town-vendor'
CONFIG_NAME = PLUGIN_ID + '.toml'
NAME_KEY = 'MadMikeTestMerchantName'
LANGUAGES = ('enUS','zhTW','deDE','esES','frFR','itIT','koKR','plPL','esMX','jaJP','ptBR','ruRU','zhCN')
QUALITIES = {1:'Inferior',2:'Normal',3:'Superior',4:'Magic',5:'Set',6:'Rare',7:'Unique',8:'Crafted'}
STOCK_PROFILES = ('stock','alternate-stock')
PROFILE_NAMES = {'stock':'Main stock','alternate-stock':'Alternate stock'}
EDITION = 'public'
STOCK_QUALITIES = {k:QUALITIES[k] for k in (2,4,6,7)}


def sha(raw: bytes) -> str:
    return hashlib.sha256(raw).hexdigest()


def read_table(path: Path, required: tuple[str,...]) -> list[dict[str,str]]:
    with path.open(encoding='utf-8-sig',newline='') as stream:
        reader=csv.DictReader(stream,delimiter='\t')
        header=reader.fieldnames or []
        if not header or not all(header) or len(header)!=len(set(header)) or any(k not in header for k in required):
            raise ValueError(f'Missing or ambiguous columns in {path.name}.')
        return [r for r in reader if any(r.values())]


def valid_code(value: object) -> bool:
    return isinstance(value,str) and 1<=len(value)<=4 and all(0x21<=ord(c)<=0x7e for c in value)


def clean_json(text: str) -> str:
    """Accept the game's comments/trailing commas without changing character offsets."""
    result=list(text);i=0;quoted=False
    while i<len(text):
        c=text[i]
        if quoted:
            if c=='\\':i+=2;continue
            if c=='"':quoted=False
            i+=1;continue
        if c=='"':quoted=True;i+=1;continue
        if text.startswith('//',i):
            end=text.find('\n',i)
            if end<0:end=len(text)
            for n in range(i,end):
                if result[n] not in '\r\n':result[n]=' '
            i=end;continue
        if text.startswith('/*',i):
            end=text.find('*/',i+2)
            if end<0:raise ValueError('Unterminated JSON comment.')
            end+=2
            for n in range(i,end):
                if result[n] not in '\r\n':result[n]=' '
            i=end;continue
        i+=1
    stripped=''.join(result);i=0;quoted=False
    while i<len(stripped):
        c=stripped[i]
        if quoted:
            if c=='\\':i+=2;continue
            if c=='"':quoted=False
        elif c=='"':quoted=True
        elif c==',':
            end=i+1
            while end<len(stripped) and stripped[end].isspace():end+=1
            if stripped[end:end+1] in (']','}'):result[i]=' '
        i+=1
    return ''.join(result)


@dataclass(frozen=True)
class CatalogItem:
    code: str
    name: str
    kind: str
    types: frozenset[str]
    width: int
    height: int
    quest: bool


def load_catalog(package: Path) -> dict[str,CatalogItem]:
    names={}
    for path in sorted((package/'data/local/lng/strings').glob('*.json')):
        for row in json.loads(clean_json(path.read_text(encoding='utf-8-sig'))):
            if isinstance(row,dict) and isinstance(row.get('Key'),str):
                names[row['Key']]=re.sub('ÿc.','',row.get('enUS',row['Key'])).replace('\n',' ')
    parents={r['Code']:(r['Equiv1'],r['Equiv2']) for r in read_table(package/'data/global/excel/itemtypes.txt',('Code','Equiv1','Equiv2')) if r['Code']}
    if 'ques' not in parents:raise ValueError('ItemTypes must define ques to identify quest items.')
    result={}
    for table,kind in (('weapons','Weapon'),('armor','Armor'),('misc','Misc')):
        for row in read_table(package/f'data/global/excel/{table}.txt',('code','namestr','type','type2','quest','invwidth','invheight')):
            code=row['code']
            if not code or code=='Expansion':continue
            if not valid_code(code) or code in result:raise ValueError(f'Invalid or duplicate item code: {code}')
            ancestry=set();pending=[row['type'],row['type2']]
            while pending:
                typ=pending.pop()
                if not typ or typ in ancestry:continue
                if typ not in parents:raise ValueError(f'Unknown item type {typ} for {code}.')
                ancestry.add(typ);pending.extend(parents[typ])
            width=int(row['invwidth']);height=int(row['invheight'])
            if not 1<=width<=16 or not 1<=height<=16:raise ValueError(f'Invalid dimensions for {code}.')
            result[code]=CatalogItem(code,names.get(row['namestr'],row['name'] or code),kind,frozenset(ancestry),width,height,int(row['quest'] or 0)>0 or 'ques' in ancestry)
    return result


def integer(value,lo,hi,label):
    if type(value) is not int or not lo<=value<=hi:raise ValueError(f'{label} must be {lo}–{hi}.')
    return value


def percentage(value,label):
    if type(value) not in (int,float) or not math.isfinite(value) or not 0<=value<=100:
        raise ValueError(f'{label} must be 0–100 percent.')


def validate(model: dict, catalog: dict[str,CatalogItem]) -> list[str]:
    categories=model['categories'];warnings=[]
    integer(model.get('alternate_gold_price',0),0,2000000000,'Alternate gold price')
    if not 1<=len(categories)<=4 or len(set(categories))!=len(categories):raise ValueError('Define one to four different category names.')
    if any(not isinstance(n,str) or not n.strip() or len(n.encode('utf-8'))>32 for n in categories):
        raise ValueError('Category names must contain 1–32 UTF-8 bytes.')
    for profile in STOCK_PROFILES:
        entries=model.get(profile,[])
        if len(entries)>128:raise ValueError(f'{profile}: at most 128 item entries are supported.')
        total=0;area={n:0 for n in categories}
        for entry in entries:
            if set(entry)-{'code','quality','quantity','category'}:raise ValueError(f'{profile}: unknown stock field.')
            code=entry.get('code');category=entry.get('category')
            if not valid_code(code) or code not in catalog:raise ValueError(f'{profile}: unknown item code {code!r}.')
            if category not in categories:raise ValueError(f'{code}: unknown category {category!r}.')
            qty=integer(entry.get('quantity',1),1,100,f'{code} copies');total+=qty
            if entry.get('quality',2) not in STOCK_QUALITIES or type(entry.get('quality',2)) is not int:
                raise ValueError(f'{code}: stock quality must be Normal, Magic, Rare or Unique.')
            area[category]+=catalog[code].width*catalog[code].height*qty
        if total>400:raise ValueError(f'{profile}: at most 400 total item copies are supported.')
        for category,cells in area.items():
            if cells>100:warnings.append(f'{profile} / {category}: {cells} cells exceed the 100-cell tab. Some items will not fit.')
    scrap=model['scrap']
    if set(scrap)-{'enabled','rules','lottery'}:raise ValueError('Unknown Scrap setting.')
    if type(scrap.get('enabled',False)) is not bool:raise ValueError('Scrap enabled must be true or false.')
    rules=scrap.get('rules',[]);ids=set();types=set().union(*(i.types for i in catalog.values()))
    if not isinstance(rules,list) or len(rules)>128:raise ValueError('Define at most 128 Scrap rules.')
    for rule in rules:
        if set(rule)-{'id','enabled','codes','types','qualities','uniques','sets','unique_records','set_records','failure_chance_percent','output_mode','rolls','outputs','rewards'}:raise ValueError('Unknown salvage recipe field.')
        name=rule.get('id')
        if not isinstance(name,str) or not name or len(name.encode('utf-8'))>64 or name in ids:raise ValueError('Rule IDs must be different nonempty names (at most 64 UTF-8 bytes).')
        ids.add(name)
        if type(rule.get('enabled',True)) is not bool:raise ValueError(name+': recipe enabled must be true or false.')
        for key in ('uniques','sets'):
            names=rule.get(key,[])
            if not isinstance(names,list) or len(names)>256 or any(not isinstance(n,str) or not n or len(n.encode('utf-8'))>256 for n in names):raise ValueError(name+': invalid named item selection.')
            record_key='unique_records' if key=='uniques' else 'set_records'
            if record_key in rule:
                records=rule[record_key]
                if not isinstance(records,list) or len(records)!=len(names):raise ValueError(name+': named variants must match the selected item names.')
                for record in records:integer(record,0,100000,'Named input variant')
        for key in ('codes','types'):
            values=rule.get(key,[])
            if not isinstance(values,list) or len(values)>256 or any(not valid_code(v) for v in values):raise ValueError(f'{name}: invalid match {key}.')
            if any(v not in (catalog if key=='codes' else types) for v in values):raise ValueError(f'{name}: unknown match {key}.')
        qualities=rule.get('qualities',[])
        if not isinstance(qualities,list) or len(qualities)>8:raise ValueError(f'{name}: invalid qualities.')
        for value in qualities:integer(value,1,8,'Input quality')
        percentage(rule.get('failure_chance_percent',0),name+' failure chance')
        mode=rule.get('output_mode','independent')
        if mode not in ('independent','weighted','grouped'):raise ValueError(f'{name}: choose a supported reward selection method.')
        rolls=integer(rule.get('rolls',1),1,16,name+' output rolls')
        if mode=='grouped':
            import lottery
            lottery.validate(rule.get('rewards'),catalog)
            if not rule.get('rewards') or not rule['rewards']['enabled'] or rule['rewards']['failure_chance_percent']!=0 or rule.get('outputs'):raise ValueError(name+': grouped rewards use the recipe failure chance and cannot also have direct outputs.')
            continue
        if 'rewards' in rule:raise ValueError(name+': grouped rewards require grouped selection.')
        outputs=rule.get('outputs',[])
        if not isinstance(outputs,list) or not 1<=len(outputs)<=32:raise ValueError(f'{name}: define 1–32 outputs.')
        maximum=0
        for output in outputs:
            if set(output)-{'code','quality','quantity_min','quantity_max','chance_percent','weight','item_level','record_id','record_key'}:raise ValueError(f'{name}: unknown output field.')
            code=output.get('code')
            if not valid_code(code) or code not in catalog:raise ValueError(f'{name}: unknown output code {code!r}.')
            integer(output.get('quality',2),1,8,'Output quality')
            if output.get('quality',2)==8:raise ValueError('Crafted rewards require a crafting recipe; direct generation cannot provide its fixed properties.')
            if 'record_key' in output or 'record_id' in output:
                if output.get('quality',2) not in (5,7):raise ValueError('Only unique/set rewards can select a named item.')
                integer(output.get('record_id'),0,100000,'Named reward record')
                if not isinstance(output.get('record_key'),str) or not output['record_key']:raise ValueError('Choose an exact named reward.')
            low=integer(output.get('quantity_min',1),1,64,'Minimum copies')
            high=integer(output.get('quantity_max',low),low,64,'Maximum copies')
            percentage(output.get('chance_percent',100),'Output chance')
            integer(output.get('weight',1),1,1000000,'Output weight');integer(output.get('item_level',1),1,99,'Output item level')
            maximum=max(maximum,high*rolls) if mode=='weighted' else maximum+high
        if maximum>64:raise ValueError(f'{name}: at most 64 output copies may be generated for one input.')
        if not rule.get('codes') and not rule.get('types') and not rule.get('uniques') and not rule.get('sets'):warnings.append(f'{name} matches every non-quest item of the selected qualities.')
    import lottery
    lottery.validate(scrap.get('lottery'),catalog)
    return warnings


def model_from(document: dict) -> dict:
    defaults=[]
    shop=document.get('features',{}).get('shop',True)
    return {'categories':deepcopy(document.get('town-vendor',{}).get('categories',['Runes/Gems','Gear','Misc'])),
            'alternate_gold_price':document.get('town-vendor',{}).get('alternate_gold_price',0),
            **{profile:deepcopy(document.get(profile,defaults if profile=='stock' and shop else [])) for profile in STOCK_PROFILES},
            'scrap':deepcopy(document.get('scrap',{'enabled':False,'rules':[]}))}


def unified_salvage(scrap):
    """Present legacy pooled rewards as an ordinary last recipe, preserving odds."""
    result=deepcopy(scrap);pooled=result.pop('lottery',None)
    if pooled is not None:
        used={r['id'] for r in result.get('rules',[])};name='Unique and set items';number=2
        while name in used:name=f'Unique and set items {number}';number+=1
        enabled=pooled.get('enabled',False);failure=pooled['failure_chance_percent']
        pooled['enabled']=True;pooled['failure_chance_percent']=0
        result.setdefault('rules',[]).append({'id':name,'enabled':enabled,'qualities':[5,7],
            'failure_chance_percent':failure,'output_mode':'grouped','rewards':pooled})
    return result


def named_items(package,catalog):
    """Resolve named selections using table keys and comment IDs, never base alone."""
    result=[]
    for quality,file,column in ((7,'uniqueitems.txt','code'),(5,'setitems.txt','item')):
        path=package/'data/global/excel'/file
        if not path.is_file():continue
        source=read_table(path,('index','*ID',column));counts={}
        for row in source:counts[row['index']]=counts.get(row['index'],0)+1
        for row in source:
            key=row['index'];code=row[column]
            if not key or key=='Expansion' or code not in catalog or not row['*ID'].isdigit():continue
            if row.get('spawnable')!='1' or row.get('disabled')=='1':continue
            label=key
            if counts[key]>1:
                properties={row.get('prop'+str(n),'') for n in range(1,13)}
                element=next((name for suffix,name in [('ltng','Lightning'),('cold','Cold'),('fire','Fire'),('pois','Poison')] if 'pierce-'+suffix in properties),'')
                trigger='on death' if 'death-skill' in properties else 'on level up' if 'levelup-skill' in properties else ''
                detail=' '.join(s for s in (element,trigger) if s)
                label=key+' — '+(detail or 'variant '+row['*ID'])
            result.append({'key':key,'record_id':int(row['*ID']),'quality':quality,'code':code,'name':label})
    return result

def validate_named_recipes(model,items):
    """Check key, quality, base and variant together before saving to this mod."""
    by_name={};by_record={}
    for item in items:
        by_name.setdefault((item['quality'],item['key']),[]).append(item)
        by_record[(item['quality'],item['record_id'],item['key'],item['code'])]=item
    for rule in unified_salvage(model['scrap']).get('rules',[]):
        for quality,key,variants in ((7,'uniques','unique_records'),(5,'sets','set_records')):
            for i,name in enumerate(rule.get(key,[])):
                matches=by_name.get((quality,name),[])
                if variants in rule:matches=[n for n in matches if n['record_id']==rule[variants][i]]
                if not matches:raise ValueError(rule['id']+': named input does not match this mod: '+name)
        rewards=list(rule.get('outputs',[]))
        for mode in rule.get('rewards',{}).get('modes',[]):
            for pool in mode['pools']:
                for group in pool['groups']:rewards.extend(group['prizes'])
        for output in rewards:
            if 'record_key' in output and (output['quality'],output['record_id'],output['record_key'],output['code']) not in by_record:raise ValueError(rule['id']+': named reward does not match this mod: '+output['record_key'])


def value_text(value) -> str:
    if isinstance(value,str):return json.dumps(value,ensure_ascii=False)
    if type(value) is bool:return str(value).lower()
    if type(value) in (int,float) and math.isfinite(value):return repr(value)
    if isinstance(value,list):return '['+', '.join(value_text(v) for v in value)+']'
    raise ValueError(f'Cannot serialize setting of type {type(value).__name__}.')


def header_path(line: str):
    if not re.fullmatch(r'\s*\[\[?.*\]\]?\s*(?:#.*)?(?:\r?\n)?',line):return None
    try:
        value=tomllib.loads(line+'\n__curator_header_probe = 1\n');path=[]
        while isinstance(value,(dict,list)):
            if isinstance(value,list):value=value[0]
            if '__curator_header_probe' in value:return tuple(path)
            key,value=next(iter(value.items()));path.append(key)
    except (ValueError,StopIteration,TypeError):return None
    return None


class LexState:
    """Tracks only table-boundary context; tomllib performs full syntax validation."""
    def __init__(self):self.quote=None;self.depth=0
    def feed(self,text):
        i=0
        while i<len(text):
            c=text[i]
            if self.quote:
                q=self.quote
                if q[0]=='"' and c=='\\':i+=2;continue
                if text.startswith(q,i):self.quote=None;i+=len(q);continue
                i+=1;continue
            if c=='#':
                end=text.find('\n',i)
                if end<0:return
                i=end+1;continue
            if c in ('"',"'"):
                self.quote=c*3 if text.startswith(c*3,i) else c;i+=len(self.quote);continue
            if c in '[{':self.depth+=1
            if c in ']}':self.depth-=1
            i+=1


def sections(text: str):
    lines=text.splitlines(keepends=True);state=LexState();starts=[(0,())]
    for i,line in enumerate(lines):
        path=header_path(line) if not state.quote and state.depth==0 else None
        if path is not None:
            starts.append((i,path));continue
        state.feed(line)
    return [(path,lines[start:(starts[n+1][0] if n+1<len(starts) else len(lines))]) for n,(start,path) in enumerate(starts)]


def patch_assignment(lines: list[str], key: str, replacement: str|None, newline: str) -> list[str]:
    state=LexState();i=0;result=[];found=False
    pattern=re.compile(r'^(\s*(?:'+re.escape(key)+'|"'+re.escape(key)+'"|\''+re.escape(key)+r"\')\s*=\s*)")
    while i<len(lines):
        match=pattern.match(lines[i]) if not state.quote and state.depth==0 else None
        if match:
            if found:raise ValueError('Duplicate owned setting.')
            found=True;end=i+1
            while True:
                try:
                    parsed=tomllib.loads(''.join(lines[i:end]))
                    if set(parsed)!={key}:raise ValueError('Ambiguous owned setting boundary.')
                    break
                except tomllib.TOMLDecodeError:
                    if end>=len(lines):raise
                    end+=1
            if replacement is not None:result.append(match.group(1)+replacement+newline)
            i=end;continue
        result.append(lines[i]);state.feed(lines[i]);i+=1
    if not found and replacement is not None:
        if result and not result[-1].endswith('\n'):result[-1]+=newline
        result.append(key+' = '+replacement+newline)
    return result


def render_owned(model: dict, newline: str) -> str:
    lines=[]
    for profile in STOCK_PROFILES:
        for entry in model[profile]:
            lines+=['',f'[[{profile}]]']
            for key in ('code','category','quantity','quality'):
                if key in entry:lines.append(key+' = '+value_text(entry[key]))
    lines+=['','[scrap]','enabled = '+value_text(model['scrap'].get('enabled',False))]
    if model['scrap'].get('rules')==[]:lines.append('rules = []')
    for rule in model['scrap'].get('rules',[]):
        lines+=['','[[scrap.rules]]']
        for key in ('id','enabled','codes','types','qualities','uniques','sets','unique_records','set_records','failure_chance_percent','output_mode','rolls'):
            if key in rule:lines.append(key+' = '+value_text(rule[key]))
        for output in rule.get('outputs',[]):
            lines+=['','[[scrap.rules.outputs]]']
            for key in ('code','quality','quantity_min','quantity_max','chance_percent','weight','item_level','record_id','record_key'):
                if key in output:lines.append(key+' = '+value_text(output[key]))
        if 'rewards' in rule:
            import lottery
            lines.extend(lottery.render(rule['rewards'],newline,'scrap.rules.rewards').splitlines())
    import lottery
    return newline.join(lines)+newline+lottery.render(model['scrap'].get('lottery'),newline)


def update_config(raw: bytes,model: dict) -> bytes:
    bom=b'\xef\xbb\xbf' if raw.startswith(b'\xef\xbb\xbf') else b''
    text=raw.decode('utf-8-sig');before=tomllib.loads(text);newline='\r\n' if '\r\n' in text else '\n'
    kept=[];has_town=False
    for path,lines in sections(text):
        if path and path[0] in (*STOCK_PROFILES,'scrap'):continue
        if not path:
            for key in (*STOCK_PROFILES,'scrap'):lines=patch_assignment(lines,key,None,newline)
            # Empty profiles require a root array; an absent stock uses DLL defaults.
            for profile in STOCK_PROFILES:
                if not model[profile]:lines=patch_assignment(lines,profile,'[]',newline)
        if path==('town-vendor',):
            has_town=True;lines=patch_assignment(lines,'categories',value_text(model['categories']),newline)
            if model.get('alternate_gold_price',0) or 'alternate_gold_price' in before.get('town-vendor',{}):
                lines=patch_assignment(lines,'alternate_gold_price',value_text(model.get('alternate_gold_price',0)),newline)
        kept.extend(lines)
    output=''.join(kept)
    if output and not output.endswith('\n'):output+=newline
    if not has_town:output+=newline+'[town-vendor]'+newline+'categories = '+value_text(model['categories'])+newline
    if not has_town and model.get('alternate_gold_price',0):output+='alternate_gold_price = '+value_text(model['alternate_gold_price'])+newline
    output+=render_owned(model,newline)
    after=tomllib.loads(output);expected=deepcopy(before)
    expected.setdefault('town-vendor',{})['categories']=deepcopy(model['categories'])
    if model.get('alternate_gold_price',0) or 'alternate_gold_price' in before.get('town-vendor',{}):expected['town-vendor']['alternate_gold_price']=model.get('alternate_gold_price',0)
    for key in (*STOCK_PROFILES,'scrap'):expected[key]=deepcopy(model[key])
    expected['scrap'].setdefault('enabled',False)
    if after!=expected:raise ValueError('Save would alter settings outside the merchant editor fields.')
    encoded=bom+output.encode('utf-8')
    if len(encoded)>=16*1024*1024:raise ValueError('The merchant configuration must fit within 16 MiB. Reduce the number of rules/rewards before saving.')
    return encoded


def compact_config(raw: bytes) -> bytes:
    """Keep loader metadata and unrelated settings; definitions belong only in .curator."""
    bom=b'\xef\xbb\xbf' if raw.startswith(b'\xef\xbb\xbf') else b''
    text=raw.decode('utf-8-sig');before=tomllib.loads(text);newline='\r\n' if '\r\n' in text else '\n'
    owned=(*STOCK_PROFILES,'scrap','market');kept=[]
    for path,lines in sections(text):
        if path and path[0] in owned:continue
        if not path:
            for key in owned:lines=patch_assignment(lines,key,None,newline)
        if path==('town-vendor',):
            for key in ('categories','alternate_gold_price'):lines=patch_assignment(lines,key,None,newline)
        kept.extend(lines)
    output=''.join(kept);expected=deepcopy(before)
    for key in owned:expected.pop(key,None)
    if 'town-vendor' in expected:
        for key in ('categories','alternate_gold_price'):expected['town-vendor'].pop(key,None)
    if tomllib.loads(output)!=expected:raise ValueError('Compacting would alter unrelated configuration or IHT metadata.')
    return bom+output.encode('utf-8')


def string_record(raw: bytes,key: str):
    text=raw.decode('utf-8-sig');clean=clean_json(text);decoder=json.JSONDecoder();at=0;matches=[]
    while at<len(clean) and clean[at].isspace():at+=1
    if clean[at:at+1]!='[':raise ValueError('Localization must be a JSON array.')
    at+=1
    while True:
        while at<len(clean) and clean[at] in ' \t\r\n,':at+=1
        if clean[at:at+1]==']':break
        value,end=decoder.raw_decode(clean,at)
        if isinstance(value,dict) and value.get('Key')==key:matches.append((text,at,end,value))
        at=end
    if len(matches)!=1:raise ValueError(f'Expected exactly one {key} localization record.')
    return matches[0]


def rename_merchant(raw: bytes,name: str) -> bytes:
    if not name.strip() or len(name.encode('utf-8'))>64 or any(ord(c)<32 for c in name):raise ValueError('Merchant name must contain 1–64 UTF-8 bytes without control characters.')
    text,start,end,row=string_record(raw,NAME_KEY)
    if any(lang not in row for lang in LANGUAGES):raise ValueError('The merchant name must cover all 13 languages.')
    old=text[start:end];new=old
    for lang in LANGUAGES:
        pattern=re.compile(r'("'+lang+r'"\s*:\s*)"(?:\\.|[^"\\])*"')
        new,count=pattern.subn(lambda m:m.group(1)+json.dumps(name,ensure_ascii=False),new)
        if count!=1:raise ValueError('Ambiguous merchant name translation.')
    result=text[:start]+new+text[end:]
    before=json.loads(clean_json(text));after=json.loads(clean_json(result))
    expected=deepcopy(before)
    for record in expected:
        if record.get('Key')==NAME_KEY:
            for lang in LANGUAGES:record[lang]=name
    if after!=expected:raise ValueError('Name change would affect unrelated localization.')
    return (b'\xef\xbb\xbf' if raw.startswith(b'\xef\xbb\xbf') else b'')+result.encode('utf-8')


def running_game() -> list[str]:
    options={'capture_output':True,'text':True,'check':True,'creationflags':getattr(subprocess,'CREATE_NO_WINDOW',0)}
    try:
        response=subprocess.run(['tasklist','/FO','CSV','/NH'],**options)
        return [r[0] for r in csv.reader(io.StringIO(response.stdout)) if r and r[0].lower() in ('d2rloader.exe','d2r.exe')]
    except (subprocess.CalledProcessError,OSError):
        # tasklist can require WMI permissions unavailable to a restricted
        # desktop process. Get-Process uses the normal process query instead.
        command='$vendorProcesses = @(Get-Process -Name D2RLoader,D2R -ErrorAction SilentlyContinue | Select-Object -ExpandProperty ProcessName); ConvertTo-Json -InputObject $vendorProcesses -Compress'
        try:
            response=subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',command],**options)
            result=json.loads(response.stdout)
            if not isinstance(result,list) or any(not isinstance(n,str) for n in result):raise ValueError('Invalid process response')
            return result
        except (subprocess.CalledProcessError,OSError,ValueError) as error:
            raise RuntimeError('Could not verify whether D2RLoader/the game is closed. Reopen the editor from Windows and try saving again.') from error


@contextmanager
def install_lock():
    kernel=ctypes.WinDLL('kernel32',use_last_error=True)
    kernel.CreateMutexW.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_wchar_p];kernel.CreateMutexW.restype=ctypes.c_void_p
    kernel.WaitForSingleObject.argtypes=[ctypes.c_void_p,ctypes.c_ulong]
    kernel.ReleaseMutex.argtypes=[ctypes.c_void_p];kernel.CloseHandle.argtypes=[ctypes.c_void_p]
    handle=kernel.CreateMutexW(None,False,'Local\\D2RLoader.ModFirstRunInstall.v1')
    acquired=False
    try:
        if not handle or kernel.WaitForSingleObject(handle,15000) not in (0,0x80):raise RuntimeError('Another mod installer is active. Try saving again after it finishes.')
        acquired=True;yield
    finally:
        if acquired:kernel.ReleaseMutex(handle)
        if handle:kernel.CloseHandle(handle)


def atomic_write(path: Path,raw: bytes):
    path.parent.mkdir(parents=True,exist_ok=True)
    temporary=path.with_name(path.name+'.curator-'+str(os.getpid())+'.tmp')
    try:
        with temporary.open('xb') as stream:
            stream.write(raw);stream.flush();os.fsync(stream.fileno())
        os.replace(temporary,path)
    finally:
        temporary.unlink(missing_ok=True)


def commit(mod: Path,plan: dict[Path,bytes|None],originals: dict[Path,bytes|None],*,check_running=running_game,backup_root=None):
    """Locked, backed-up and rollback-capable; expected original bytes prevent stale editor saves."""
    with install_lock():
        if check_running():raise RuntimeError('Close D2RLoader and the game before saving, then restart them to use the changes.')
        for path,expected in originals.items():
            actual=path.read_bytes() if path.is_file() else None
            if actual!=expected:raise RuntimeError(f'{path.name} changed since it was loaded. Reopen the editor before saving.')
        changed={p:r for p,r in plan.items() if originals.get(p)!=r}
        if not changed:return None
        stamp=datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S-%fZ')
        backup=(Path(backup_root) if backup_root else mod/'backups')/('town-vendor-editor-'+stamp);backup.mkdir(parents=True,exist_ok=False)
        game=mod.parents[1];completed=[]
        try:
            for path in changed:
                if originals.get(path) is not None:
                    saved=backup/'originals'/path.relative_to(game);saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,saved)
            for path,raw in changed.items():
                if raw is None:path.unlink(missing_ok=True)
                else:atomic_write(path,raw)
                completed.append(path)
                if (path.read_bytes() if path.is_file() else None)!=raw:raise OSError(f'Verification failed: {path.name}')
            receipt={'author':'MadMike','plugin_id':PLUGIN_ID,'files':{str(p.relative_to(game)):sha(r) if r is not None else None for p,r in changed.items()}}
            (backup/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8')
        except BaseException:
            for path in reversed(completed):
                raw=originals.get(path)
                if raw is None:path.unlink(missing_ok=True)
                else:atomic_write(path,raw)
            raise
        return backup


def default_recipe_path():
    import sys
    if getattr(sys,'frozen',False):return Path(sys._MEIPASS)/'presets/base.curator'
    here=Path(__file__).resolve().parent
    path=here/'presets/base.curator'
    return path if path.is_file() else here.parent/'presets/base.curator'


class Session:
    def __init__(self,mod: Path):
        self.mod=mod.resolve();self.package=self.mod/(self.mod.name+'.mpq')
        self.config=self.mod/'d2rloader/config'/CONFIG_NAME
        self.mirror=self.mod.parents[1]/'d2rloader/I Hate TOMLs'/self.mod.name/CONFIG_NAME
        self.strings=self.package/'data/local/lng/strings/ui.json'
        self.catalog=load_catalog(self.package)
        self.originals={p:p.read_bytes() if p.is_file() else None for p in (self.config,self.mirror,self.strings)}
        if self.originals[self.config] is None:raise ValueError('Install the merchant plugin/configuration in this mod first.')
        self.document=tomllib.loads(self.originals[self.config].decode('utf-8-sig'))
        self.model=model_from(self.document)
        self.name=string_record(self.originals[self.strings],NAME_KEY)[3]['enUS']
        import recipe_file as recipes
        self.recipe_file=self.mod/recipes.RELATIVE
        source=self.recipe_file
        self.recipe_book=None;self.recipe_key=None;self.recipe_salt=None;self.appearance_plan={}
        self.originals[self.recipe_file]=self.recipe_file.read_bytes() if self.recipe_file.is_file() else None
        if source.is_file():
            self.originals[source]=source.read_bytes()
            self.recipe_book,self.recipe_key,self.recipe_salt=recipes.read(source)
            self.model=model_from(self.recipe_book)
            key=recipes.key_path(source);self.originals[key]=key.read_bytes() if key.is_file() else None
            key=recipes.key_path(self.recipe_file);self.originals[key]=key.read_bytes() if key.is_file() else None
        else:
            import recipe_file as recipes
            default=default_recipe_path()
            if default.is_file():
                self.recipe_book,_,_=recipes.read(default);self.model=model_from(self.recipe_book)
        self.warnings=validate(self.model,self.catalog)

    def plan(self,model: dict,name: str,features=None,extras=None):
        warnings=validate(model,self.catalog);plan=dict(self.appearance_plan)
        validate_named_recipes(model,named_items(self.package,self.catalog))
        excluded=self.document.get('iht',{}).get('exclude') is True
        for path in (self.config,self.mirror):
            if path==self.mirror and excluded:
                # Excluded plugins use their own Creator; do not recreate IHT backups.
                if self.originals[path] is not None:plan[path]=None
                continue
            raw=self.originals[path] or self.originals[self.config]
            plan[path]=compact_config(raw)
        if name!=self.name:plan[self.strings]=rename_merchant(self.originals[self.strings],name)
        import recipe_file as recipes
        selected=features if features is not None else recipes.features_from(self.recipe_book or {})
        extra=extras if extras is not None else self.recipe_book or {}
        if model!=self.model or name!=self.name or self.originals.get(self.recipe_file) is None or selected!=recipes.features_from(self.recipe_book or {}) or extras is not None:
            import recipe_file as recipes
            book=recipes.make_book(model,self.catalog,name,(self.recipe_book or self.document).get('town-vendor',{}).get('enabled',True),extras=extra,features=selected)
            raw,key=recipes.encode(book,reuse=(self.recipe_key,self.recipe_salt) if self.recipe_key else None)
            plan.update(recipes.file_plan(self.recipe_file,raw,key))
        return plan,warnings

    def save(self,model: dict,name: str,features=None,extras=None):
        plan,warnings=self.plan(model,name,features,extras)
        backup=commit(self.mod,plan,self.originals)
        for path,raw in plan.items():self.originals[path]=raw
        self.model=deepcopy(model);self.name=name;self.appearance_plan={}
        if self.recipe_file in plan:
            import recipe_file as recipes
            self.recipe_book,self.recipe_key,self.recipe_salt=recipes.read(self.recipe_file)
        return backup,warnings
