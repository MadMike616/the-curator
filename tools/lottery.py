"""Pooled lottery validation, serialization and odds. MIT, MadMike."""
from fractions import Fraction
from math import isfinite
from copy import deepcopy

MAX_CONFIG=16*1024*1024
def integer(n,lo,hi,label):
    if type(n) is not int or not lo<=n<=hi:raise ValueError('Invalid lottery '+label)
    return n
def fields(row,allowed):
    if not isinstance(row,dict) or set(row)-set(allowed):raise ValueError('Unknown lottery field.')
def rows(row,key,maximum):
    values=row.get(key)
    if not isinstance(values,list) or not 1<=len(values)<=maximum:raise ValueError('Invalid lottery '+key)
    return values
def name(row,key):
    value=row.get(key)
    if not isinstance(value,str) or not value or len(value.encode('utf-8'))>256:raise ValueError('Invalid lottery '+key)
def weight(row):return integer(row.get('weight',1),1,10**12,'weight')
def total(values):
    result=sum(weight(row) for row in values)
    if result>9_000_000_000_000_000:raise ValueError('Lottery weight overflow.')
    return result
def validate(value,catalog):
    if value is None:return
    fields(value,['enabled','failure_chance_percent','modes'])
    if type(value.get('enabled',False)) is not bool:raise ValueError('Lottery enabled must be boolean.')
    failure=value.get('failure_chance_percent')
    if type(failure) not in (int,float) or not isfinite(failure) or not 0<=failure<=100:raise ValueError('Invalid lottery failure chance.')
    prize_count=0;modes=rows(value,'modes',8);total(modes)
    for mode in modes:
        fields(mode,['id','weight','count_weights','pools']);name(mode,'id')
        counts=rows(mode,'count_weights',16)
        for n in counts:integer(n,0,1000000,'count weight')
        if not sum(counts):raise ValueError('Lottery output count is empty.')
        maximum_count=max(i+1 for i,w in enumerate(counts) if w);maximum_copies=0
        pools=rows(mode,'pools',64);total(pools)
        for pool in pools:
            fields(pool,['id','weight','groups']);name(pool,'id');groups=rows(pool,'groups',32);total(groups)
            for group in groups:
                fields(group,['id','weight','prizes']);name(group,'id');prizes=rows(group,'prizes',4096);total(prizes)
                for prize in prizes:
                    prize_count+=1
                    fields(prize,['code','quality','item_level','quantity_min','quantity_max','weight','record_id','record_key','name'])
                    if prize.get('code') not in catalog:raise ValueError('Unknown lottery item code: '+str(prize.get('code')))
                    name(prize,'name');q=integer(prize.get('quality',2),1,8,'quality');integer(prize.get('item_level',1),1,99,'item level')
                    if q==8:raise ValueError('Crafted rewards require a crafting recipe; direct generation cannot provide its fixed properties.')
                    low=integer(prize.get('quantity_min',1),1,64,'minimum copies');high=integer(prize.get('quantity_max',low),low,64,'maximum copies');maximum_copies=max(maximum_copies,high)
                    if q in (5,7):integer(prize.get('record_id'),0,100000,'record ID');name(prize,'record_key')
                    elif 'record_id' in prize or 'record_key' in prize:raise ValueError('Only unique/set rewards select records.')
        if maximum_count*maximum_copies>64:raise ValueError('Lottery exceeds 64 output items per input.')
    if prize_count>8192:raise ValueError('Too many lottery prizes.')

def render(value,newline='\n'):
    import editor_core as core
    if value is None:return ''
    lines=[]
    def emit(path,row,keys,array=False):
        lines.extend(['',('[[%s]]' if array else '[%s]')%path])
        lines.extend(k+' = '+core.value_text(row[k]) for k in keys if k in row)
    emit('scrap.lottery',value,['enabled','failure_chance_percent'])
    for mode in value['modes']:
        emit('scrap.lottery.modes',mode,['id','weight','count_weights'],True)
        for pool in mode['pools']:
            emit('scrap.lottery.modes.pools',pool,['id','weight'],True)
            for group in pool['groups']:
                emit('scrap.lottery.modes.pools.groups',group,['id','weight'],True)
                for prize in group['prizes']:
                    emit('scrap.lottery.modes.pools.groups.prizes',prize,['code','quality','item_level','quantity_min','quantity_max','weight','record_id','record_key','name'],True)
    return newline.join(lines)+newline

def outcomes(value):
    result=[]
    if not value or not value.get('enabled'):return result
    success=1-Fraction(str(value['failure_chance_percent']))/100
    for mode in value['modes']:
        branch=success*Fraction(weight(mode),total(value['modes']));counts=mode['count_weights'];ct=sum(counts)
        for pool in mode['pools']:
            for group in pool['groups']:
                for prize in group['prizes']:
                    probability=Fraction(weight(pool),total(mode['pools']))*Fraction(weight(group),total(pool['groups']))*Fraction(weight(prize),total(group['prizes']))
                    chance=branch*(1-sum(Fraction(w,ct)*(1-probability)**(i+1) for i,w in enumerate(counts)))
                    result.append({'mode':mode['id'],'pool':pool['id'],'group':group['id'],'prize':prize,'per_draw':probability,'per_input':chance})
    return result

def summary(value):
    if not value:return 'No lottery preset.'
    lines=[f"Failure: {value['failure_chance_percent']:g}%. Every non-quest Unique/Set input rolls independently.",
        'Affixes use fresh native game rolls. Required level is derived normally.','']
    for row in outcomes(value):
        p=row['prize'];quantity=str(p.get('quantity_min',1))
        if p.get('quantity_max',1)!=p.get('quantity_min',1):quantity+='–'+str(p['quantity_max'])
        lines.append(f"{row['mode']} / {row['pool']} / {row['group']}: {quantity} × {p['name']} [{p['code']}], ilvl {p.get('item_level',1)}; per draw {float(row['per_draw'])*100:.8g}%; at least one per input {float(row['per_input'])*100:.8g}% (1 in {float(1/row['per_input']):,.1f}).")
    return '\n'.join(lines)
