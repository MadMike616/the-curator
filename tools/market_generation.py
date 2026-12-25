"""Audit requested native items against the target mod's tables. MIT, MadMike."""
import editor_core as core

def number(row,key,default=0):return int(row.get(key) or default)

class Rules:
    def __init__(self,package):
        self.items=core.load_catalog(package);excel=package/'data/global/excel'
        def table(name):return core.read_table(excel/(name+'.txt'),())
        self.bases={r['code']:r for name in ['weapons','armor','misc'] for r in table(name) if r.get('code') in self.items}
        self.types={r['Code']:r for r in table('itemtypes') if r.get('Code')}
        self.prefix=[r for r in table('magicprefix') if r.get('Name')!='Expansion']
        self.suffix=[r for r in table('magicsuffix') if r.get('Name')!='Expansion']
        self.named={q:[r for r in table(name) if r.get('index')!='Expansion'] for q,name in [(5,'setitems'),(7,'uniqueitems')]}
    def affix_level(self,code,level):
        b=self.bases[code];qlvl=number(b,'level',1);v=max(level,qlvl);magic=number(b,'magic lvl')
        return max(1,min(99,v+magic if magic else v-qlvl//2 if v<99-qlvl//2 else 2*v-99))
    def reasons(self,e):
        if e['kind']=='runeword':return []  # Dedicated recipe/base/component audit.
        code=e['code'];b=self.bases.get(code)
        if b is None:return ['unknown_base']
        item=self.items[code];q=e['quality'];why=[];chosen=[];n=None
        if q==6 and 'jewl' in item.types and len(e['prefixes'])+len(e['suffixes'])>4:why.append('rare_jewel_affix_limit')
        t=self.types[b['type']]
        if q<=3 and t.get('Magic')=='1' or q>=4 and t.get('Normal')=='1' or q==6 and t.get('Rare')!='1':why.append('quality_item_type')
        if q in self.named:
            at=e['record'];rows=self.named[q];n=rows[at] if 0<=at<len(rows) else None
            if not n or n.get('index')!=e['record_key'] or n.get('code',n.get('item'))!=code or n.get('spawnable')!='1' or n.get('disabled')=='1':why.append('named_mapping')
        elif e['record']!=-1:why.append('record_on_wrong_quality')
        for label,ids,rows,offset in [('prefix',e['prefixes'],self.prefix,len(self.suffix)),('suffix',e['suffixes'],self.suffix,0)]:
            if len(ids)>(1 if q==4 else 3):why.append('too_many_affixes')
            for identity in ids:
                at=identity-offset-1
                if not 0<=at<len(rows):why.append('affix_id');continue
                a=rows[at];chosen.append(a)
                if a.get('spawnable')!='1' or number(a,'frequency')<=0:why.append('disabled_affix')
                if q==6 and a.get('rare')!='1':why.append('magic_only_on_rare')
                alvl=self.affix_level(code,e['level'])
                if number(a,'level')>alvl or number(a,'maxlevel') and alvl>number(a,'maxlevel'):why.append('affix_level')
                allowed={a.get('itype'+str(i)) for i in range(1,8)}-{None,''};excluded={a.get('etype'+str(i)) for i in range(1,6)}-{None,''}
                if not allowed&item.types or excluded&item.types:why.append('affix_item_type')
                restricted={'ama':'amaz','sor':'sorc','nec':'necr','pal':'pala','bar':'barb','dru':'drui','ass':'assn'}.get(a.get('classspecific'))
                if restricted and 'clas' in item.types and restricted not in item.types:why.append('affix_class')
        if q not in [4,6] and chosen or q in [4,6] and not chosen:why.append('affix_quality')
        groups=[number(a,'group') for a in chosen]
        if len(set(groups))!=len(groups):why.append('duplicate_affix_group')
        intrinsic=any(n.get('prop'+str(i))=='ethereal' and number(n,'min'+str(i))>0 for i in range(1,13)) if n else False
        if e['ethereal'] and not intrinsic and (number(b,'nodurability') or not number(b,'durability') or item.types&{'bow','xbow'} or q==5):why.append('ethereal')
        t=self.types[b['type']];bucket=1 if e['level']<=number(t,'MaxSocketsLevelThreshold1') else 2 if e['level']<=number(t,'MaxSocketsLevelThreshold2') else 3
        if e['sockets']>min(number(b,'gemsockets'),number(t,'MaxSockets'+str(bucket))):why.append('socket_capacity')
        return sorted(set(why))
    def correct(self,entry):
        """Keep researched valuations; choose a legal level or withdraw the offer."""
        reasons=self.reasons(entry)
        if reasons==['affix_level']:
            for level in range(99,0,-1):
                candidate=dict(entry,level=level)
                if not self.reasons(candidate):entry['level']=level;return
        if reasons:entry['offerable']=False
