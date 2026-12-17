"""Compile the researched item economy into a bounded native catalog. MIT, MadMike."""
from pathlib import Path
import argparse,csv,hashlib,json,sqlite3,sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import editor_core as core
import market_generation

def build(database,package,output,dataset='baseline'):
    db=sqlite3.connect(database.resolve().as_uri()+'?mode=ro',uri=True)
    catalog=core.load_catalog(package);excel=package/'data/global/excel'
    def table(name):
        return core.read_table(excel/(name+'.txt'),())
    assets={}
    for r in json.loads(core.clean_json((package/'data/hd/items/items.json').read_text(encoding='utf-8-sig'))):assets.update(r)
    items={r['code']:r for n in ['weapons','armor','misc'] for r in table(n) if r.get('code') in catalog}
    props={r['code']:r for r in table('properties') if r.get('code')}
    stats={r['Stat']:r for r in table('itemstatcost') if r.get('Stat')}
    sunder_stats={name for name in stats if name.startswith('item_pierce_') and name.endswith('_immunity')}
    sunder_props={code for code,p in props.items() if any(p.get('stat'+str(i)) in sunder_stats for i in range(1,8))}
    prefixes=table('magicprefix');suffixes=table('magicsuffix')
    # Expansion is a compiler marker, not a native record. Blank named rows
    # remain records. Research IDs are physical TSV lines, including the header.
    def affix_map(rows):
        result={};native=0
        for physical,row in enumerate(rows):
            if row.get('Name',row.get('name'))=='Expansion':continue
            native+=1;result[physical+2]=native
        return result,native
    prefix_map,_=affix_map(prefixes);suffix_map,suffix_count=affix_map(suffixes)
    runeword_ids={r['Name']:i for i,r in enumerate(table('runes')) if r.get('Name')}
    records={};native_records={}
    for n in ['uniqueitems','setitems']:
        compiled=[r for r in table(n) if r.get('index')!='Expansion']
        records[n]={int(r['*ID']):r for r in compiled if r.get('*ID','').isdigit()}
        native_records[n]={int(r['*ID']):i for i,r in enumerate(compiled) if r.get('*ID','').isdigit()}
    def criteria(properties):
        result=[]
        for i in range(1,25):
            key=properties.get('prop'+str(i));prop=props.get(key,{})
            lo,hi=properties.get('min'+str(i)),properties.get('max'+str(i))
            if not lo or not hi or not lo.lstrip('-').isdigit() or not hi.lstrip('-').isdigit():continue
            lo,hi=int(lo),int(hi)
            if hi<lo or properties.get('par'+str(i),'') not in ('','0'):continue
            for j in range(1,8):
                stat=stats.get(prop.get('stat'+str(j)),{})
                sid=stat.get('*ID',stat.get('ID',''))
                if sid.isdigit() and stat.get('Encode','') in ('','0'):
                    result.append({'stat':int(sid),'low':lo,'high':hi,'shift':int(stat.get('ValShift') or 0)})
                    break
        grouped={}
        for c in result:
            if c['stat'] in grouped:grouped[c['stat']]['low']+=c['low'];grouped[c['stat']]['high']+=c['high']
            else:grouped[c['stat']]=dict(c)
        return [c for c in grouped.values() if c['high']>c['low']][:12]
    generation=market_generation.Rules(package)
    entries=[];skipped={};currencies=[]
    for (raw,) in db.execute("select record_json from items where dataset=? order by entity_id",(dataset,)):
        row=json.loads(raw);kind=row['category'];code=row.get('base_code') if kind!='runeword' else 'rin';item=catalog.get(code)
        if not item or (item.quest and code not in ['pk1','pk2','pk3','dhn','bey','mbr','toa','tes','ceh','bet','fed','xa1','xa2','xa3','xa4','xa5','je1','csz','rt1','rt2','rt3']) or 'gstu' in item.types or kind in ['collectible','set_package','set_pair']:
            skipped[kind]=skipped.get(kind,0)+1;continue
        q={'unique':7,'set_piece':5,'magic_pattern':4,'rare_pattern':6}.get(kind,2)
        native_id=row.get('native_id',-1);record=None
        if q in [5,7]:
            record=records['uniqueitems' if q==7 else 'setitems'].get(native_id)
            if not record or record.get('spawnable')!='1' or record.get('disabled')=='1':continue
        if kind not in ['unique','set_piece','magic_pattern','rare_pattern','base','rune','material','runeword']:continue
        profiles=row.get('profiles',[])
        bands=[{'fraction':float(p.get('stat_fraction',.5)),'low':float(p['price']['low_ist']),'high':float(p['price']['high_ist'])} for p in profiles if 'price' in p]
        if not bands and 'price' in row:bands=[{'fraction':.5,'low':float(row['price']['low_ist']),'high':float(row['price']['high_ist'])}]
        if not bands:continue
        if kind=='base' and str(row.get('condition','')).strip().lower().startswith('superior with '):q=3
        prefix=[];suffix=[]
        for aid in row.get('affix_ids',[]):
            label,number=aid.split(':');number=(prefix_map if label=='prefix' else suffix_map)[int(number)]
            (prefix if label=='prefix' else suffix).append(number+suffix_count if label=='prefix' else number)
        if len(prefix)>3 or len(suffix)>3:continue
        affix_properties={};ordinal=0;offerable=kind!='runeword'
        for aid in row.get('affix_ids',[]):
            label,number=aid.split(':');affix=(prefixes if label=='prefix' else suffixes)[int(number)-2]
            # A class-specific base cannot carry another class's restricted affix.
            classes={'ama':'amaz','sor':'sorc','nec':'necr','pal':'pala','bar':'barb','dru':'drui','ass':'assn'}
            restricted=classes.get(affix.get('classspecific'))
            if restricted and 'clas' in item.types and restricted not in item.types:offerable=False
            for i in range(1,4):
                if affix.get('mod'+str(i)+'code'):
                    ordinal+=1
                    for dest,source in [('prop','code'),('min','min'),('max','max'),('par','param')]:affix_properties[dest+str(ordinal)]=affix.get('mod'+str(i)+source,'')
        base=items[code];asset=assets.get(code,{}).get('asset','');invfile='ITEMS/'+{'Weapon':'weapon','Armor':'armor','Misc':'misc'}[item.kind]+'/'+asset if asset else ''
        blocked=bool(item.types & {'mdye','gstu','play','gold'})
        blocked=blocked or (base.get('useable')=='1' and base.get('pSpell') in {'10','11','12'})
        blocked=blocked or ('scro' in item.types and base.get('useable')=='0' and base.get('pSpell')=='-1' and kind not in {'material','rune'})
        blocked=blocked or (base.get('spawnable')!='1' and not item.quest and kind not in {'unique','set_piece','material','rune'})
        blocked=blocked or ('char' in item.types and (record or {}).get('index') in {'Annihilus','Hellfire Torch'})
        name=row['name']
        if q==4:
            names=[(prefixes if aid.startswith('prefix:') else suffixes)[int(aid.split(':')[1])-2].get('Name','') for aid in row.get('affix_ids',[])]
            before=[v for aid,v in zip(row.get('affix_ids',[]),names) if aid.startswith('prefix:')]
            after=[v for aid,v in zip(row.get('affix_ids',[]),names) if aid.startswith('suffix:')]
            name=' '.join(before+[item.name]+after)
        entry={'id':row['id'],'name':name,'code':code,'kind':kind,'quality':q,'record':native_records['uniqueitems' if q==7 else 'setitems'][native_id] if q in [5,7] else -1,
          'record_key':(record or {}).get('index',''),'level':max(1,min(99,int(row.get('required_affix_level',row.get('item_level',99)) or 99))),
          'ethereal':bool(row.get('ethereal',False)) or any((record or {}).get('prop'+str(i))=='ethereal' and int((record or {}).get('min'+str(i)) or 0)>0 for i in range(1,13)),
          'sockets':int(row.get('sockets',0) or 0),'prefixes':prefix,'suffixes':suffix,
          'icon':invfile,'offerable':offerable and not blocked and not ('char' in item.types and any((record or {}).get('prop'+str(i)) in sunder_props for i in range(1,13))),'automatic_quote':row.get('automatic_quote_recommended',True),'bands':sorted(bands,key=lambda b:b['fraction']),
          'criteria':criteria((affix_properties or row.get('properties',{})) if kind!='runeword' else {k+str(i):row.get('properties',{}).get(prefix+str(i),'') for i in range(1,8) for k,prefix in [('prop','T1Code'),('min','T1Min'),('max','T1Max'),('par','T1Param')]}), 'runeword':runeword_ids.get(row.get('native_key'),-1) if kind=='runeword' else -1}
        if kind=='runeword':entry['level']=99;entry['icon']=''
        if kind in ['unique','set_piece','magic_pattern','rare_pattern']:entry['level']=99
        generation.correct(entry)
        entries.append(entry)
        if kind=='rune' or code in ['gpv','gpw','gpg','gpr','gpb','gpy','skz','pk1','pk2','pk3']:
            band=bands[0];name=row['name'].removesuffix(' Rune')
            currencies.append({'code':code,'name':name,'value':(band['low']+band['high'])/2})
    assert 1000<len(entries)<16384 and len(currencies)>=40
    lines=['version = 1','author = "MadMike"','suffix_count = '+str(suffix_count),
           'database_sha256 = '+json.dumps(hashlib.sha256(database.read_bytes()).hexdigest())]
    for currency in currencies:
        lines+=['','[[currencies]]']+[k+' = '+core.value_text(v) for k,v in currency.items()]
    for entry in entries:
        lines+=['','[[entries]]']
        for key,value in entry.items():
            if key in ['bands','criteria']:continue
            lines.append(key+' = '+core.value_text(value))
        for key in ['bands','criteria']:
            lines.append(key+' = ['+', '.join('{ '+', '.join(k+' = '+core.value_text(v) for k,v in r.items())+' }' for r in entry[key])+']')
    output.parent.mkdir(parents=True,exist_ok=True);output.write_text('\n'.join(lines)+'\n',encoding='utf-8')
    print(json.dumps({'entries':len(entries),'currencies':len(currencies),'bytes':output.stat().st_size,'skipped':skipped}))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--database',type=Path,required=True);p.add_argument('--package',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--dataset',default='baseline');a=p.parse_args();build(a.database,a.package,a.output,a.dataset)
