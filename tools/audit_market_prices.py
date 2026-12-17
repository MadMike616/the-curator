"""Audit catalog provenance, bounds, recipes and native currency conversion. MIT, MadMike.

Recipe-cost ratios are review signals, not appraisals: bases, rolls and staffmods
can have value. This audit never changes estimates, flags, inventory or ledgers.
"""
from pathlib import Path
import argparse,collections,csv,hashlib,json,math,sqlite3,tomllib

def audit(catalog_path,database,package,native_path):
    catalog=tomllib.loads(catalog_path.read_text(encoding='utf-8'));errors=[];warnings=[]
    db=sqlite3.connect(database.resolve().as_uri()+'?mode=ro',uri=True)
    source={r['id']:r for (raw,) in db.execute("select record_json from items where dataset='baseline'") for r in [json.loads(raw)]};db.close()
    if catalog['database_sha256']!=hashlib.sha256(database.read_bytes()).hexdigest():errors.append('Research database digest differs from the compiled catalog.')
    def table(name):
        with (package/'data/global/excel'/(name+'.txt')).open(encoding='utf-8-sig',newline='') as stream:return list(csv.DictReader(stream,delimiter='\t'))
    native={name:[r for r in table(name) if r.get('index')!='Expansion'] for name in ['uniqueitems','setitems']}
    runes=table('runes');stat_ids={int(r.get('*ID',r.get('ID',''))) for r in table('itemstatcost') if r.get('*ID',r.get('ID','')).isdigit()}
    rates={c['code']:c['value'] for c in catalog['currencies']}
    if len(rates)!=len(catalog['currencies']) or any(not math.isfinite(v) or v<=0 for v in rates.values()):errors.append('Duplicate or invalid payment currencies.')
    ids=set();recipes=[];denomination=[];flags=collections.Counter();monotonic=[]
    for entry in catalog['entries']:
        eid=entry['id'];original=source.get(eid);flags[(entry['kind'],entry['automatic_quote'])]+=1
        if eid in ids:errors.append(eid+': duplicate ID')
        ids.add(eid)
        if not original:errors.append(eid+': missing source record');continue
        if entry['automatic_quote'] is not original.get('automatic_quote_recommended',True):errors.append(eid+': automatic-quote decision differs from source')
        expected=[{'fraction':float(p.get('stat_fraction',.5)),'low':float(p['price']['low_ist']),'high':float(p['price']['high_ist'])} for p in original.get('profiles',[]) if 'price' in p]
        if not expected and 'price' in original:expected=[{'fraction':.5,'low':float(original['price']['low_ist']),'high':float(original['price']['high_ist'])}]
        if entry['bands']!=sorted(expected,key=lambda p:p['fraction']):errors.append(eid+': price bands differ from source')
        mids=[]
        for band in entry['bands']:
            if not all(math.isfinite(band[k]) for k in ['fraction','low','high']) or not 0<=band['fraction']<=1 or not 0<band['low']<=band['high']:errors.append(eid+': invalid band')
            mids.append(math.sqrt(band['low']*band['high']))
        if any(a>b for a,b in zip(mids,mids[1:])):monotonic.append(eid)
        for criterion in entry['criteria']:
            if criterion['stat'] not in stat_ids or not 0<=criterion['shift']<=16 or not math.isfinite(criterion['low']) or not math.isfinite(criterion['high']) or criterion['high']<=criterion['low']:errors.append(eid+': invalid native roll criterion')
        typical=min(entry['bands'],key=lambda p:abs(p['fraction']-.5));mid=math.sqrt(typical['low']*typical['high'])
        if entry['automatic_quote'] and mid<min(rates.values()):denomination.append({'id':eid,'name':entry['name'],'modeled_mid_ist':mid,'smallest_payment_ist':min(rates.values())})
        if entry['quality'] in [5,7]:
            rows=native['uniqueitems' if entry['quality']==7 else 'setitems'];index=entry['record']
            if index<0 or index>=len(rows) or rows[index]['index']!=entry['record_key']:errors.append(eid+': named record does not match the current mod')
        if entry['kind']=='runeword':
            row=runes[entry['runeword']]
            if row['Name']!=original['native_key']:errors.append(eid+': runeword native record mismatch')
            codes=[row['Rune'+str(i)] for i in range(1,7) if row.get('Rune'+str(i))]
            if codes!=original['rune_codes'] or any(code not in rates for code in codes):errors.append(eid+': recipe or currency mismatch');continue
            cost=sum(rates[code] for code in codes)
            recipes.append({'id':eid,'name':entry['name'],'automatic_quote':entry['automatic_quote'],'custom':original.get('custom',False),'confidence':original.get('confidence'),'modeled_mid_ist':mid,'rune_cost_ist':cost,'mid_to_runes_ratio':mid/cost,'runes':codes,'allowed_bases':original.get('allowed_bases',[]),'source_review_flags':original.get('review_flags',[])})
    if monotonic:warnings.append({'type':'nonmonotonic_roll_bands','ids':monotonic})
    payments=list(csv.DictReader(native_path.open(encoding='utf-8-sig',newline='')))
    if {r['id'] for r in payments}!=ids or len(payments)!=len(ids):errors.append('Native payment audit does not cover every catalog entry exactly once.')
    converted=sum(int(r['conversions']) for r in payments);rejected=sum(int(r['rejected']) for r in payments);invalid=sum(int(r['invalid']) for r in payments)
    if invalid:errors.append('Native payment audit produced invalid payment structures.')
    if rejected:warnings.append({'type':'unrepresentable_payments','count':rejected})
    native_by_id={r['id']:r for r in payments}
    for entry in denomination:entry['payment_to_model_ratio']=float(native_by_id[entry['id']]['max_ratio'])
    candidates=sorted([r for r in recipes if r['automatic_quote'] and r['mid_to_runes_ratio']>5],key=lambda r:r['mid_to_runes_ratio'],reverse=True)
    return {'author':'MadMike','units':'Ist equivalents from this plugin catalog; not independently observed market prices','catalog_entries':len(ids),'currencies':len(rates),'source_flags_preserved':not any('automatic-quote' in e for e in errors),'by_kind':[{'kind':kind,'automatic_quote':flag,'count':count} for (kind,flag),count in sorted(flags.items())],'structural_errors':errors,'warnings':warnings,'native_payment_audit':{'conversions':converted,'refused':rejected,'invalid':invalid,'seeds_per_band':128,'csv_sha256':hashlib.sha256(native_path.read_bytes()).hexdigest()},'runewords_audited':len(recipes),'automatic_runewords':sum(r['automatic_quote'] for r in recipes),'review_threshold':'Typical modeled midpoint >5 times rune costs; screening only, base/staffmod/roll value not subtracted','runeword_review_candidates':candidates,'below_smallest_denomination':denomination,'runewords':recipes,'limitations':['Checks provenance and arithmetic, not economic fairness.','Runeword quote matching currently ignores the actual base and its staffmods.','Some layered and implicit native properties are not represented in roll-fraction criteria.','NPC seller asks still use modeled bands, including entries disabled for automatic Sell quotes; seller variation is separate.','No replacement prices, quote flags, active data or saved trades were modified by this audit.']}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ['catalog','database','package','native_csv','output']:p.add_argument('--'+name.replace('_','-'),type=Path,required=True)
    a=p.parse_args();result=audit(a.catalog,a.database,a.package,a.native_csv);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:result[k] for k in ['catalog_entries','currencies','structural_errors','native_payment_audit','runewords_audited','automatic_runewords']},indent=2))
    raise SystemExit(1 if result['structural_errors'] else 0)
if __name__=='__main__':main()
