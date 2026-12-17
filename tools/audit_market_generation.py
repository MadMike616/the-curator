"""Read-only requested-item legality report for a target mod. MIT, MadMike."""
from pathlib import Path
import argparse,collections,hashlib,json,tomllib
from market_generation import Rules

def audit(package,catalog):
    rules=Rules(package);data=tomllib.loads(catalog.read_text(encoding='utf-8'));findings=[];kinds=collections.Counter();offered=0
    if data['suffix_count']!=len(rules.suffix):raise ValueError('Catalog suffix offset does not match the target mod.')
    for entry in data['entries']:
        kinds[entry['kind']]+=1;offered+=bool(entry['offerable'])
        reasons=rules.reasons(entry)
        if reasons:findings.append({'id':entry['id'],'offerable':entry['offerable'],'reasons':reasons})
    return {'author':'MadMike','catalog_sha256':hashlib.sha256(catalog.read_bytes()).hexdigest(),'entries':len(data['entries']),'offered':offered,'kinds':dict(kinds),
            'invalid_offers':sum(f['offerable'] for f in findings),'findings':findings,
            'scope':'Requested base, native named identity, forced affix eligibility/level/class/group/count, ethereal and table socket capacity. Completed runewords have a separate recipe/component audit. Native runtime validates returned items before purchase.'}

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--package',type=Path,required=True);p.add_argument('--catalog',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    result=audit(a.package,a.catalog);a.report.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');print(json.dumps({k:v for k,v in result.items() if k not in ['findings','scope','kinds']}));raise SystemExit(bool(result['invalid_offers']))
