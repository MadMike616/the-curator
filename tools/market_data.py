"""Validate and export the optional Market section of .curator files. MIT, MadMike."""
import math
from copy import deepcopy
import editor_core as core

DEFAULTS={'enabled':True,'listings':40,'refresh_seconds':600,'minimum_lifetime_seconds':1800,'maximum_lifetime_seconds':5400,'sale_lifetime_seconds':86400}
def settings(value):
    if not isinstance(value,dict) or set(value)-set(DEFAULTS):raise ValueError('Unknown Market setting.')
    result=DEFAULTS|value
    if type(result['enabled']) is not bool:raise ValueError('Market enabled must be boolean.')
    bounds={'listings':(8,80),'refresh_seconds':(30,86400),'minimum_lifetime_seconds':(60,604800),'maximum_lifetime_seconds':(result['minimum_lifetime_seconds'],604800),'sale_lifetime_seconds':(300,604800)}
    for key,(low,high) in bounds.items():core.integer(result[key],low,high,key)
    return result

def validate(value):
    if not isinstance(value,dict) or value.get('version')!=1:raise ValueError('Unsupported Market catalog.')
    core.integer(value.get('suffix_count'),1,10000,'Suffix count')
    currencies=value.get('currencies',[]);entries=value.get('entries',[])
    if not 1<=len(currencies)<=128 or not 1<=len(entries)<=16384:raise ValueError('Invalid Market catalog size.')
    def number(n,low,high):
        if type(n) not in (int,float) or not math.isfinite(n) or not low<=n<=high:raise ValueError('Invalid Market numeric value.')
    codes=set();ids=set()
    for c in currencies:
        if not core.valid_code(c['code']) or c['code'] in codes or not isinstance(c['name'],str) or not 1<=len(c['name'].encode())<=100:raise ValueError('Invalid Market currency.')
        codes.add(c['code']);number(c['value'],1e-12,1e9)
    for e in entries:
        if not isinstance(e.get('id'),str) or not 1<=len(e['id'].encode())<=256 or e['id'] in ids or not core.valid_code(e['code']):raise ValueError('Invalid Market item identity.')
        ids.add(e['id'])
        if not isinstance(e.get('name'),str) or not 1<=len(e['name'].encode())<=512:raise ValueError('Invalid Market item name.')
        for key,default,low,high in [('quality',2,2,7),('level',99,1,99),('sockets',0,0,6)]:core.integer(e.get(key,default),low,high,key)
        for key in ['ethereal','offerable','automatic_quote']:
            if key in e and type(e[key]) is not bool:raise ValueError('Invalid Market flag.')
        for key in ['prefixes','suffixes']:
            a=e.get(key,[])
            if not isinstance(a,list) or len(a)>3:raise ValueError('Invalid Market affixes.')
            for n in a:core.integer(n,0,100000,'Affix')
        bands=e.get('bands',[]);criteria=e.get('criteria',[])
        if not 1<=len(bands)<=16 or len(criteria)>12:raise ValueError('Invalid Market price criteria.')
        for b in bands:number(b['fraction'],0,1);number(b['low'],1e-12,1e9);number(b['high'],b['low'],1e9)
        for c in criteria:core.integer(c['stat'],0,32767,'Stat');core.integer(c['shift'],0,16,'Shift');number(c['low'],-1e12,1e12);number(c['high'],c['low'],1e12)
    return value

def dumps(value):
    """Deterministic TOML authoring export; the game stores this in a compressed member."""
    lines=[]
    def table(row,path=(),array=False):
        if path:lines.extend(['',('[[' if array else '[')+'.'.join(path)+(']]' if array else ']')])
        for key,v in row.items():
            if isinstance(v,dict) or isinstance(v,list) and v and isinstance(v[0],dict):continue
            lines.append(key+' = '+core.value_text(v))
        for key,v in row.items():
            if isinstance(v,dict):table(v,path+(key,))
            elif isinstance(v,list) and v and isinstance(v[0],dict):
                for item in v:table(item,path+(key,),True)
    table(value);return ('\n'.join(lines)+'\n').encode('utf-8')

def from_toml(document):
    result=deepcopy(document);configuration=settings(result.pop('market',{}));result.pop('iht',None)
    return validate(result),configuration
