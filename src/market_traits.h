#pragma once
// Active-table Market eligibility and conservative, exact modifier-roll badges.
// MIT, MadMike. No item mutation or price-band inference.
namespace TownVendor::MarketTraits {
using Row=MarketDisplay::TableRow;
struct Bound {std::int64_t best{};bool variable{};};
struct Profile {
    bool complete{true};std::map<unsigned,Bound> stats;std::set<unsigned> unknown;
    void Add(const Profile& other) {
        complete=complete&&other.complete;unknown.insert(other.unknown.begin(),other.unknown.end());
        for(const auto& [id,b]:other.stats){auto& to=stats[id];to.best+=b.best;to.variable=to.variable||b.variable;}
    }
};
struct Base {bool inherent{},basicShop{};unsigned gemType{};std::vector<Profile> superior;std::set<unsigned> superiorStats;};
struct Definitions {
    std::set<unsigned> sunderStats,sunderUnique;std::set<std::uint32_t> charms;
    std::vector<Profile> unique,set,prefix,suffix,runeword;
    std::map<std::uint32_t,Base> bases;
    std::map<std::uint32_t,std::array<Profile,3>> gems;
    std::map<unsigned,std::vector<std::uint32_t>> runes;
    unsigned suffixCount{};
    bool BasicShop(const Market::Entry& entry) const {
        const auto base=bases.find(entry.code);
        return entry.kind=="base"&&entry.quality==2&&!entry.ethereal&&!entry.sockets&&entry.record<0
            &&entry.prefixes.empty()&&entry.suffixes.empty()&&base!=bases.end()&&base->second.basicShop&&!base->second.inherent;
    }
    bool Sunder(const D2RL::Items::ItemInfo& item,std::span<const D2RL::Items::ItemStatValue> values={}) const {
        if(!charms.contains(item.code))return false;
        if(item.quality==D2RL::Items::Quality::Unique&&item.qualityRecordId>=0&&sunderUnique.contains(static_cast<unsigned>(item.qualityRecordId)))return true;
        return std::any_of(values.begin(),values.end(),[&](const auto& v){return v.value!=0&&sunderStats.contains(v.statId);});
    }
    bool Perfect(const D2RL::Items::ItemInfo& item,int recipe,std::span<const D2RL::Items::ItemStatValue> values) const {
        using Q=D2RL::Items::Quality;
        if(!(item.stateFlags&D2RL::Items::ItemStateIdentified)||item.quality==Q::Inferior||item.quality==Q::Crafted)return false;
        const auto base=bases.find(item.code);if(base==bases.end()||base->second.inherent)return false;
        Profile p;
        const auto add=[&](const auto& rows,int index){if(index<0||static_cast<std::size_t>(index)>=rows.size())p.complete=false;else p.Add(rows[index]);};
        if(recipe>=0) {
            add(runeword,recipe);const auto r=runes.find(static_cast<unsigned>(recipe));
            if(r==runes.end()||item.socketedItemCount!=r->second.size())return false;
            for(const auto code:r->second){const auto gem=gems.find(code);if(gem==gems.end()||base->second.gemType>=3)return false;p.Add(gem->second[base->second.gemType]);}
        }else {
            if(item.socketedItemCount)return false; // Unidentified filler contributions cannot certify a roll.
            if(item.quality==Q::Unique)add(unique,item.qualityRecordId);
            else if(item.quality==Q::Set)add(set,item.qualityRecordId);
            else if(item.quality==Q::Magic||item.quality==Q::Rare){
                for(const auto id:item.prefixIds)if(id){if(id<=suffixCount)return false;add(prefix,static_cast<int>(id-suffixCount-1));}
                for(const auto id:item.suffixIds)if(id)add(suffix,static_cast<int>(id-1));
            }
        }
        const auto matches=[&](const Profile& candidate){
            if(!candidate.complete)return false;bool variable=false;
            for(const auto& [id,b]:candidate.stats)if(b.variable){
                if(candidate.unknown.contains(id))return false;variable=true;std::int64_t actual=0;
                // Conditional set bonuses (STATLIST_SET) are not rolls on this
                // item. They must not make a near-max base modifier look maxed.
                for(const auto& v:values)if(v.statId==id&&v.layer==0&&!(v.listFlags&0x2000u))actual+=v.value;
                if(actual!=b.best)return false;
            }return variable;
        };
        if(item.quality!=Q::Superior)return matches(p);
        for(const auto& superior:base->second.superior){auto candidate=p;candidate.Add(superior);
            // Distinguish ED-only from ED+durability/AR: absent Superior bonuses
            // must really be absent, rather than silently accepting a partial max.
            for(const auto id:base->second.superiorStats)candidate.stats[id].variable=true;
            if(matches(candidate))return true;
        }return false;
    }
};
inline std::string Field(const Row& row,const std::string& key){const auto at=row.find(key);return at==row.end()?std::string{}:at->second;}
inline Definitions Read(const std::filesystem::path& package,const Scrap::Definitions& items) {
    using MarketDisplay::ReadDisplayTable;const auto excel=package/"data/global/excel";Definitions result;
    std::unordered_map<std::string,std::pair<unsigned,unsigned>> stats;std::unordered_map<std::string,Row> properties,types;
    for(auto row:ReadDisplayTable(excel/"itemstatcost.txt")){int id{},shift=0;
        if(!Number(Field(row,"*ID").empty()?Field(row,"ID"):Field(row,"*ID"),id)||id<0||id>32767)continue;
        if(!Field(row,"ValShift").empty()&&(!Number(Field(row,"ValShift"),shift)||shift<0||shift>16))continue;
        const auto name=Field(row,"Stat");stats[name]={static_cast<unsigned>(id),static_cast<unsigned>(shift)};
        if(name.starts_with("item_pierce_")&&name.ends_with("_immunity"))result.sunderStats.insert(static_cast<unsigned>(id));
    }
    for(auto row:ReadDisplayTable(excel/"properties.txt"))properties[Field(row,"code")]=std::move(row);
    for(auto row:ReadDisplayTable(excel/"itemtypes.txt"))types[Field(row,"Code")]=std::move(row);
    std::set<std::string> sunderProperties;
    for(const auto& [code,row]:properties)for(unsigned j=1;j<=7;++j)if(const auto s=stats.find(Field(row,"stat"+std::to_string(j)));s!=stats.end()&&result.sunderStats.contains(s->second.first))sunderProperties.insert(code);
    const auto property=[&](const std::string& code,const std::string& minimum,const std::string& maximum){
        Profile p;const auto found=properties.find(code);int low{},high{};
        if(found==properties.end()||!Number(minimum,low)||!Number(maximum,high)||std::abs(static_cast<std::int64_t>(low))>1000000||std::abs(static_cast<std::int64_t>(high))>1000000){p.complete=false;return p;}
        if(low>high)std::swap(low,high);const bool variable=low!=high;bool mapped=false;
        const auto stat=[&](const std::string& name,bool supported){const auto s=stats.find(name);if(s==stats.end()){if(variable)p.complete=false;return;}
            mapped=true;const auto [id,shift]=s->second;
            if(!supported){p.unknown.insert(id);if(variable)p.complete=false;return;}
            const auto best=name=="item_req_percent"?low:high;auto& b=p.stats[id];b.best+=static_cast<std::int64_t>(best)*(1ll<<shift);b.variable=b.variable||variable;};
        for(unsigned j=1;j<=7;++j){const auto i=std::to_string(j),func=Field(found->second,"func"+i);if(func.empty()||func=="0")continue;
            if(func=="7"){stat("item_mindamage_percent",low>0);stat("item_maxdamage_percent",low>0);}
            else {const auto name=Field(found->second,"stat"+i);const bool direct=func=="1"||func=="2"||func=="3"||func=="4"||(func=="13"&&code=="dur%"&&name=="item_maxdurability_percent");
                if(!name.empty())stat(name,direct);else if(variable)p.complete=false;}
        }if(variable&&!mapped)p.complete=false;return p;
    };
    const auto read=[&](const Row& row,const std::string& prefix,unsigned count,const std::string& codeSuffix,const std::string& minSuffix,const std::string& maxSuffix){Profile p;
        for(unsigned i=1;i<=count;++i){const auto key=prefix+std::to_string(i),code=Field(row,key+codeSuffix);if(code.empty())continue;
            p.Add(property(code,Field(row,(prefix=="prop"?"min":prefix)+std::to_string(i)+minSuffix),Field(row,(prefix=="prop"?"max":prefix)+std::to_string(i)+maxSuffix)));}return p;};
    for(auto row:ReadDisplayTable(excel/"uniqueitems.txt")){if(Field(row,"index")=="Expansion")continue;
        for(unsigned i=1;i<=12;++i)if(sunderProperties.contains(Field(row,"prop"+std::to_string(i))))result.sunderUnique.insert(static_cast<unsigned>(result.unique.size()));
        result.unique.push_back(read(row,"prop",12,"","",""));}
    for(auto row:ReadDisplayTable(excel/"setitems.txt"))if(Field(row,"index")!="Expansion")result.set.push_back(read(row,"prop",9,"","",""));
    for(const auto* file:{"magicprefix.txt","magicsuffix.txt"})for(auto row:ReadDisplayTable(excel/file))if(Field(row,"Name")!="Expansion")
        (std::string_view(file)=="magicprefix.txt"?result.prefix:result.suffix).push_back(read(row,"mod",3,"code","min","max"));
    result.suffixCount=static_cast<unsigned>(result.suffix.size());
    for(auto row:ReadDisplayTable(excel/"runes.txt")){Profile p;const auto record=static_cast<unsigned>(result.runeword.size());
        for(unsigned i=1;i<=7;++i){const auto n=std::to_string(i),code=Field(row,"T1Code"+n);if(!code.empty())p.Add(property(code,Field(row,"T1Min"+n),Field(row,"T1Max"+n)));}
        for(unsigned i=1;i<=6;++i)if(const auto text=Field(row,"Rune"+std::to_string(i));!text.empty()){std::uint32_t code{};if(PackItemCode(text,code))result.runes[record].push_back(code);else p.complete=false;}
        result.runeword.push_back(std::move(p));}
    for(auto row:ReadDisplayTable(excel/"gems.txt")){std::uint32_t code{};if(!PackItemCode(Field(row,"code"),code))continue;
        std::array<Profile,3> profiles;for(unsigned i=0;i<3;++i)profiles[i]=read(row,std::array<std::string,3>{"weaponMod","helmMod","shieldMod"}[i],3,"Code","Min","Max");result.gems[code]=std::move(profiles);}
    const auto qualities=ReadDisplayTable(excel/"qualityitems.txt");
    for(const auto* file:{"weapons.txt","armor.txt","misc.txt"})for(auto row:ReadDisplayTable(excel/file)){std::uint32_t code{};if(!PackItemCode(Field(row,"code"),code)||!items.contains(code))continue;
        const auto& item=items.at(code);if(item.types.contains("char"))result.charms.insert(code);
        Base b;b.inherent=!Field(row,"auto prefix").empty()&&Field(row,"auto prefix")!="0";
        for(const auto& type:item.types)if(types.contains(type)&&!Field(types.at(type),"StaffMods").empty()&&Field(types.at(type),"StaffMods")!="0")b.inherent=true;
        int baseLevel{};
        b.basicShop=std::string_view(file)!="misc.txt"&&Field(row,"normcode")==Field(row,"code")
            &&Number(Field(row,"level"),baseLevel)&&baseLevel>0&&baseLevel<=20;
        bool vendor=false;
        for(const auto* name:{"Charsi","Gheed","Akara","Fara","Lysander","Drognan","Elzix"})for(const auto* suffix:{"Min","Max"}){
            int count{};if(Number(Field(row,std::string(name)+suffix),count)&&count>0)vendor=true;
        }
        b.basicShop=b.basicShop&&vendor;
        int apply=0;if(!Field(row,"gemapplytype").empty()&&!Number(Field(row,"gemapplytype"),apply))apply=3;b.gemType=static_cast<unsigned>(apply);
        const std::string category=item.types.contains("shld")?"shield":item.types.contains("boot")?"boots":item.types.contains("glov")?"gloves":item.types.contains("belt")?"belt":item.types.contains("armo")?"armor":"weapon";
        if(std::string_view(file)!="misc.txt")for(const auto& q:qualities)if(Field(q,category)=="1"){auto p=read(q,"mod",2,"code","min","max");
            for(const auto& [id,bound]:p.stats){(void)bound;b.superiorStats.insert(id);}b.superiorStats.insert(p.unknown.begin(),p.unknown.end());b.superior.push_back(std::move(p));}
        result.bases[code]=std::move(b);
    }return result;
}
}
