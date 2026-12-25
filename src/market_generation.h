#pragma once
// Generation constraints come from the active mod, not vanilla item lists.
// Native generation owns stat rolls, automods and Superior variants. MIT, MadMike.
namespace TownVendor::MarketGeneration {
using Row=MarketDisplay::TableRow;
inline std::string Text(const Row& r,const std::string& k){const auto i=r.find(k);return i==r.end()?std::string{}:i->second;}
inline unsigned Num(const Row& r,const std::string& k,unsigned fallback=0){const auto s=Text(r,k);int n{};if(s.empty())return fallback;if(!Number(s,n)||n<0)throw std::runtime_error("Invalid item-generation column: "+k);return static_cast<unsigned>(n);}
inline const std::map<std::string,int>& JunkCaps() {
    static const std::map<std::string,int> caps{{"ac",8},{"stam",15},{"att",40},{"light",1},{"mana",10},
        {"dex",3},{"str",3},{"enr",5},{"hp",8},{"gold%",30},{"thorns",3},{"regen-stam",10},{"dur",15},
        {"dmg%",10},{"res-cold",5},{"res-fire",5},{"res-ltng",5},{"res-pois",5},{"res-all",3}};
    return caps;
}
inline bool LowJewelAffix(const Row& row) {
    const auto& caps=JunkCaps();
    bool any=false;for(unsigned i=1;i<=3;++i){const auto key="mod"+std::to_string(i);const auto code=Text(row,key+"code");if(code.empty())continue;
        const auto cap=caps.find(code);int low{},high{};
        if(cap==caps.end()||!Number(Text(row,key+"min"),low)||!Number(Text(row,key+"max"),high)||low<0||high<low||high>cap->second)return false;any=true;}
    return any;
}
struct JunkRange {std::int64_t low{},high{},cap{};};
struct Affix {bool enabled{},rare{};unsigned level{},maximum{},group{},sockets{};std::string restricted;std::set<std::string> allowed,excluded;bool junkJewel{};
    std::map<unsigned,JunkRange> junkStats;double junkChance{1};std::map<unsigned,unsigned> charges;};
struct Base {unsigned level{},magic{},threshold1{},threshold2{},sockets{};std::array<unsigned,3> caps{};bool ethereal{},equipment{},normalOnly{},magicOnly{},rare{},stackable{};std::unordered_set<std::string> types;std::map<unsigned,unsigned> charges;};
struct Named {std::uint32_t code{};std::string key;bool enabled{},ethereal{};unsigned sockets{};std::map<unsigned,unsigned> charges;};
struct Definitions {
    std::map<std::uint32_t,Base> bases;std::vector<Affix> prefixes,suffixes;std::vector<Named> unique,set;
    unsigned chargedStat{UINT32_MAX};
    std::map<unsigned,unsigned> ChargeLimits(const D2RL::Items::ItemInfo& item) const {
        std::map<unsigned,unsigned> result;const auto add=[&](const auto& source){for(const auto& [skill,count]:source)result[skill]+=count;};
        if(const auto b=bases.find(item.code);b!=bases.end())add(b->second.charges);
        const auto q=static_cast<unsigned>(item.quality);if(const auto* n=Record(q,item.qualityRecordId))add(n->charges);
        if(q==4||q==6){for(auto id:item.prefixIds)if(id>suffixes.size()&&id-suffixes.size()<=prefixes.size())add(prefixes[id-suffixes.size()-1].charges);
            for(auto id:item.suffixIds)if(id&&id<=suffixes.size())add(suffixes[id-1].charges);}
        // An unavailable optional automod/skill definition must not make a
        // legitimate custom inherent source look like an invented charge.
        if(result.contains(UINT32_MAX))return {};return result;
    }
    bool ChargeLayers(const D2RL::Items::ItemInfo& item,std::span<const D2RL::Items::ItemStatValue> values) const {
        const auto limits=ChargeLimits(item);if(chargedStat==UINT32_MAX||limits.empty())return true;
        std::map<unsigned,std::set<unsigned>> layers;
        for(const auto& value:values)if(value.statId==chargedStat&&value.value&&!(value.listFlags&0x2000u))layers[value.layer>>6].insert(value.layer);
        for(const auto& [skill,rolls]:layers){const auto at=limits.find(skill);if(at==limits.end()||rolls.size()>at->second)return false;}return true;
    }
    unsigned Capacity(const Base& b,unsigned level) const {return std::min(b.sockets,b.caps[level<=b.threshold1?0:level<=b.threshold2?1:2]);}
    bool Commodity(const Market::Entry& e) const {const auto at=bases.find(e.code);if(at==bases.end())return false;const auto& b=at->second;
        return e.quality==2&&(e.kind=="rune"||e.kind=="material")&&!e.ethereal&&!e.sockets&&e.record<0&&e.prefixes.empty()&&e.suffixes.empty()
            &&!b.equipment&&(b.types.contains("gem")||b.types.contains("rune")||b.types.contains("key")||e.code==0x20316b70u||e.code==0x20326b70u||e.code==0x20336b70u);}
    unsigned AffixLevel(const Base& b,unsigned level) const {const auto v=std::max(level,b.level),half=b.level/2;return std::clamp(b.magic?v+b.magic:v<99-half?v-half:2*v-99,1u,99u);}
    const Named* Record(unsigned quality,int id) const {const auto& rows=quality==7?unique:set;return (quality==5||quality==7)&&id>=0&&static_cast<std::size_t>(id)<rows.size()?&rows[id]:nullptr;}
    bool Affixes(const Base& b,unsigned quality,unsigned level,const std::vector<unsigned>& pre,const std::vector<unsigned>& suf,unsigned* sockets=nullptr) const {
        if(quality!=4&&quality!=6)return pre.empty()&&suf.empty();
        const unsigned limit=quality==4?1:3;if(pre.size()>limit||suf.size()>limit||pre.empty()&&suf.empty())return false;
        if(quality==6&&b.types.contains("jewl")&&pre.size()+suf.size()>4)return false;
        const auto alvl=AffixLevel(b,level);std::set<unsigned> groups;
        for(unsigned side=0;side<2;++side)for(auto id:side?suf:pre){const auto& rows=side?suffixes:prefixes;const auto offset=side?0u:static_cast<unsigned>(suffixes.size());
            if(id<=offset||id-offset>rows.size())return false;const auto& a=rows[id-offset-1];
            if(!a.enabled||(quality==6&&!a.rare)||alvl<a.level||(a.maximum&&alvl>a.maximum)||!groups.insert(a.group).second)return false;
            if(std::none_of(a.allowed.begin(),a.allowed.end(),[&](const auto& t){return b.types.contains(t);})||std::any_of(a.excluded.begin(),a.excluded.end(),[&](const auto& t){return b.types.contains(t);}))return false;
            if(!a.restricted.empty()&&b.types.contains("clas")&&!b.types.contains(a.restricted))return false;
            if(a.sockets&&!Capacity(b,level))return false;if(sockets)*sockets=std::max(*sockets,a.sockets);
        }return true;
    }
    bool Offer(const Market::Entry& e) const {
        if(e.kind=="runeword")return e.prefixes.empty()&&e.suffixes.empty();
        const auto at=bases.find(e.code);if(at==bases.end())return false;const auto& b=at->second;
        const auto* n=Record(e.quality,e.record);
        if((e.quality==5||e.quality==7)&&(!n||!n->enabled||n->code!=e.code||n->key!=e.key))return false;
        if(e.record>=0&&!n)return false;
        if((e.quality<=3&&b.magicOnly)||(e.quality>=4&&b.normalOnly)||(e.quality==6&&!b.rare))return false;
        if(e.quality==3&&!b.equipment)return false;
        if(e.ethereal&&!(n&&n->ethereal)&&(!b.ethereal||e.quality==5))return false;
        if(e.sockets>Capacity(b,e.level))return false;
        return Affixes(b,e.quality,e.level,e.prefixes,e.suffixes);
    }
    bool Actual(const D2RL::Items::ItemInfo& item,const D2RL::Items::ItemCreateSpec& spec,const Market::Entry& e,unsigned ruleLimit) const {
        const auto at=bases.find(item.code);if(at==bases.end()||item.code!=spec.code||item.quality!=spec.quality||item.itemLevel!=spec.itemLevel||item.socketedItemCount)return false;const auto& b=at->second;
        const auto q=static_cast<unsigned>(item.quality);const auto* n=Record(q,item.qualityRecordId);
        if((q<=3&&b.magicOnly)||(q>=4&&b.normalOnly)||(q==6&&!b.rare))return false;
        if((q==5||q==7)&&(!n||!n->enabled||n->code!=item.code||static_cast<unsigned>(item.qualityRecordId)!=spec.qualityRecordId))return false;
        if((item.stateFlags&D2RL::Items::ItemStateEthereal)!=(spec.stateFlags&D2RL::Items::ItemStateEthereal))return false;
        if((item.stateFlags&D2RL::Items::ItemStateEthereal)&&!(n&&n->ethereal)&&(!b.ethereal||q==5))return false;
        unsigned inherent=n?n->sockets:0;std::vector<unsigned> pre,suf;
        // Books/scrolls use a suffix slot for their spell, not a magic affix.
        if(q==4||q==6){for(auto id:item.prefixIds)if(id)pre.push_back(id);for(auto id:item.suffixIds)if(id)suf.push_back(id);
            if(!Affixes(b,q,item.itemLevel,pre,suf,&inherent))return false;
            for(auto id:e.prefixes)if(std::find(pre.begin(),pre.end(),id)==pre.end())return false;
            for(auto id:e.suffixes)if(std::find(suf.begin(),suf.end(),id)==suf.end())return false;
        }
        if(item.socketCount>Capacity(b,item.itemLevel)||item.socketCount>std::max(ruleLimit,inherent))return false;
        if(spec.socketCount&&item.socketCount!=spec.socketCount)return false;
        if(!spec.socketCount&&q<=3&&item.socketCount)return false;
        // With no requested sockets, magical/named items may only receive their
        // own socket property. Later player socketing is outside this guard.
        if(!spec.socketCount&&q>=4&&item.socketCount>inherent)return false;
        return true;
    }
};
inline void Requalify(Market::State& state,const Market::Catalog& economy) {
    if(state.offerPolicy>=6)return;
    for(auto& listing:state.listings)if(!listing.player&&listing.status=="available"&&listing.item.code){
        const auto* entry=Market::FindEntry(economy,listing.entry);
        if(entry&&(entry->quality==4||entry->quality==6)&&entry->level<99){listing.status="expired";state.nextRefresh=0;}
    }
    state.offerPolicy=6;
}
inline Definitions Read(const std::filesystem::path& package,const Scrap::Definitions& items) {
    Definitions result;const auto excel=package/"data/global/excel";std::map<std::string,Row> types;
    std::map<std::string,std::pair<unsigned,unsigned>> junkStats;std::map<std::string,Row> junkProperties;
    for(const auto& r:MarketDisplay::ReadDisplayTable(excel/"itemstatcost.txt")){int id{},shift=0;
        if(!Number(Text(r,"*ID").empty()?Text(r,"ID"):Text(r,"*ID"),id)||id<0||id>32767)continue;
        if(!Text(r,"ValShift").empty()&&(!Number(Text(r,"ValShift"),shift)||shift<0||shift>16))continue;
        junkStats[Text(r,"Stat")]={static_cast<unsigned>(id),static_cast<unsigned>(shift)};}
    if(const auto stat=junkStats.find("item_charged_skill");stat!=junkStats.end())result.chargedStat=stat->second.first;
    for(const auto& r:MarketDisplay::ReadDisplayTable(excel/"properties.txt"))junkProperties[Text(r,"code")]=r;
    std::map<std::string,unsigned> skillIds;if(std::filesystem::exists(excel/"skills.txt"))for(const auto& r:MarketDisplay::ReadDisplayTable(excel/"skills.txt")){const auto key=Text(r,"skill");if(!key.empty())skillIds[key]=Num(r,"*Id",Num(r,"Id"));}
    const auto charge=[&](const std::string& code,const std::string& parameter,auto& counts){const auto property=junkProperties.find(code);if(property==junkProperties.end())return;
        bool charged=false;for(unsigned i=1;i<=7;++i)if(Text(property->second,"func"+std::to_string(i))=="19"&&Text(property->second,"stat"+std::to_string(i))=="item_charged_skill")charged=true;
        if(!charged)return;int id{};if(Number(parameter,id)&&id>=0&&id<=1023)++counts[static_cast<unsigned>(id)];else if(const auto at=skillIds.find(parameter);at!=skillIds.end()&&at->second<=1023)++counts[at->second];else counts[UINT32_MAX]=1;};
    std::map<unsigned,std::map<unsigned,unsigned>> autoCharges;
    const bool automodsKnown=std::filesystem::exists(excel/"automagic.txt");
    if(automodsKnown)for(const auto& r:MarketDisplay::ReadDisplayTable(excel/"automagic.txt")){std::map<unsigned,unsigned> counts;
        for(unsigned i=1;i<=3;++i){const auto key="mod"+std::to_string(i);charge(Text(r,key+"code"),Text(r,key+"param"),counts);}
        for(const auto& [skill,count]:counts){auto& maximum=autoCharges[Num(r,"group")][skill];maximum=std::max(maximum,count);}}
    const std::map<std::string,std::set<std::string>> junkNames{{"ac",{"armorclass"}},{"stam",{"maxstamina"}},{"att",{"tohit"}},
        {"light",{"item_lightradius"}},{"mana",{"maxmana"}},{"dex",{"dexterity"}},{"str",{"strength"}},{"enr",{"energy"}},
        {"hp",{"maxhp"}},{"gold%",{"item_goldbonus"}},{"thorns",{"item_attackertakesdamage"}},{"regen-stam",{"staminarecoverybonus"}},
        {"dur",{"maxdurability"}},{"dmg%",{"item_mindamage_percent","item_maxdamage_percent"}},{"res-cold",{"coldresist"}},
        {"res-fire",{"fireresist"}},{"res-ltng",{"lightresist"}},{"res-pois",{"poisonresist"}},
        {"res-all",{"coldresist","fireresist","lightresist","poisonresist"}}};
    const auto qualifyJunk=[&](const Row& row,Affix& affix){bool any=false;double chance=1;std::map<unsigned,JunkRange> ranges;
        for(unsigned i=1;i<=3;++i){const auto key="mod"+std::to_string(i),code=Text(row,key+"code");if(code.empty())continue;
            const auto cap=JunkCaps().find(code);const auto property=junkProperties.find(code);int low{},high{};
            if(cap==JunkCaps().end()||property==junkProperties.end()||!Number(Text(row,key+"min"),low)||!Number(Text(row,key+"max"),high)
                ||low<0||high<low||low>cap->second)return false;
            bool mapped=false;const auto add=[&](const std::string& name){const auto names=junkNames.find(code);const auto stat=junkStats.find(name);
                if(names==junkNames.end()||!names->second.contains(name)||stat==junkStats.end())return false;
                const auto [id,shift]=stat->second;const auto scale=1ll<<shift;auto& range=ranges[id];range.low+=low*scale;range.high+=high*scale;range.cap=cap->second*scale;mapped=true;return true;};
            for(unsigned j=1;j<=7;++j){const auto n=std::to_string(j),func=Text(property->second,"func"+n);if(func.empty()||func=="0")continue;
                if(func=="7"&&code=="dmg%"){if(!add("item_mindamage_percent")||!add("item_maxdamage_percent"))return false;}
                else if(func!="1"||!add(Text(property->second,"stat"+n)))return false;}
            if(!mapped)return false;any=true;chance*=std::min(1.0,static_cast<double>(cap->second-low+1)/(static_cast<double>(high)-low+1));
        }
        if(!any||chance<.08)return false;affix.junkStats=std::move(ranges);affix.junkChance=chance;return true;};
    for(const auto& r:MarketDisplay::ReadDisplayTable(excel/"itemtypes.txt"))if(!Text(r,"Code").empty())types.emplace(Text(r,"Code"),r);
    for(const auto* file:{"weapons.txt","armor.txt","misc.txt"})for(const auto& r:MarketDisplay::ReadDisplayTable(excel/file)){
        std::uint32_t code{};if(!PackItemCode(Text(r,"code"),code))continue;const auto item=items.find(code);if(item==items.end())continue;
        const auto t=types.find(Text(r,"type"));if(t==types.end())throw std::runtime_error("Unknown generation item type.");Base b;b.level=std::clamp(Num(r,"level",1),1u,99u);b.magic=Num(r,"magic lvl");b.types=item->second.types;
        b.sockets=Num(r,"gemsockets");b.threshold1=Num(t->second,"MaxSocketsLevelThreshold1");b.threshold2=Num(t->second,"MaxSocketsLevelThreshold2");
        b.normalOnly=Text(t->second,"Normal")=="1";b.magicOnly=Text(t->second,"Magic")=="1";b.rare=Text(t->second,"Rare")=="1";
        b.stackable=Text(r,"stackable")=="1";
        if(const auto inherent=autoCharges.find(Num(r,"auto prefix"));inherent!=autoCharges.end())b.charges=inherent->second;
        if(!automodsKnown&&Num(r,"auto prefix"))b.charges[UINT32_MAX]=1;
        for(unsigned i=0;i<3;++i)b.caps[i]=Num(t->second,"MaxSockets"+std::to_string(i+1));
        b.equipment=std::string_view(file)!="misc.txt";b.ethereal=b.equipment&&!Num(r,"nodurability")&&Num(r,"durability")&&!b.types.contains("bow")&&!b.types.contains("xbow");
        if(!result.bases.emplace(code,std::move(b)).second)throw std::runtime_error("Duplicate generation base.");
    }
    const std::map<std::string,std::string> classes{{"ama","amaz"},{"sor","sorc"},{"nec","necr"},{"pal","pala"},{"bar","barb"},{"dru","drui"},{"ass","assn"}};
    for(const auto* file:{"magicprefix.txt","magicsuffix.txt"}){
        auto& rows=std::string_view(file)=="magicprefix.txt"?result.prefixes:result.suffixes;
        for(const auto& r:MarketDisplay::ReadDisplayTable(excel/file)){if(Text(r,"Name")=="Expansion")continue;Affix a;
            a.enabled=Text(r,"spawnable")=="1"&&Num(r,"frequency")>0;a.rare=Text(r,"rare")=="1";a.level=Num(r,"level");a.maximum=Num(r,"maxlevel");a.group=Num(r,"group");
            a.junkJewel=a.enabled&&a.rare&&qualifyJunk(r,a);
            const auto cls=classes.find(Text(r,"classspecific"));if(cls!=classes.end())a.restricted=cls->second;
            for(unsigned i=1;i<=7;++i)if(auto t=Text(r,"itype"+std::to_string(i));!t.empty())a.allowed.insert(t);
            for(unsigned i=1;i<=5;++i)if(auto t=Text(r,"etype"+std::to_string(i));!t.empty())a.excluded.insert(t);
            for(unsigned i=1;i<=3;++i){const auto key="mod"+std::to_string(i);if(Text(r,key+"code")=="sock")a.sockets=std::max(a.sockets,Num(r,key+"max"));charge(Text(r,key+"code"),Text(r,key+"param"),a.charges);}
            rows.push_back(std::move(a));
        }
    }
    for(const auto* file:{"uniqueitems.txt","setitems.txt"}){
        const bool unique=std::string_view(file)=="uniqueitems.txt";auto& rows=unique?result.unique:result.set;
        for(const auto& r:MarketDisplay::ReadDisplayTable(excel/file)){if(Text(r,"index")=="Expansion")continue;Named n;n.key=Text(r,"index");
            n.enabled=PackItemCode(Text(r,unique?"code":"item"),n.code)&&Text(r,"spawnable")=="1"&&Text(r,"disabled")!="1";
            for(unsigned i=1;i<=12;++i){const auto prop=Text(r,"prop"+std::to_string(i));if(prop=="ethereal")n.ethereal=Num(r,"min"+std::to_string(i))>0;if(prop=="sock")n.sockets=std::max(n.sockets,Num(r,"max"+std::to_string(i)));charge(prop,Text(r,"par"+std::to_string(i)),n.charges);}
            rows.push_back(std::move(n));
        }
    }return result;
}
}
