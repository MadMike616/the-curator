#pragma once
// Active-mod recipe/base rules. Selection weights and component prices are
// simulation policy, never claimed to be measured trade frequencies. MIT, MadMike.
namespace TownVendor::MarketCompleted {
using Row=MarketDisplay::TableRow;
struct Base {
    std::uint32_t code{};unsigned level{},tier{},threshold1{},threshold2{};
    std::array<unsigned,3> sockets{};bool ethereal{},weapon{};std::string primary;std::unordered_set<std::string> types;
};
struct Recipe {unsigned record{};std::string key,name;std::vector<std::uint32_t> runes;std::vector<std::uint32_t> bases;bool offlineAllowed{true};short firstSeason{},lastSeason{};};
struct Definitions {std::map<std::uint32_t,Base> bases;std::map<unsigned,Recipe> recipes;unsigned singleSkillStat{UINT32_MAX};};
inline unsigned Integer(const Row& row,const std::string& field,unsigned fallback=0) {
    const auto at=row.find(field);if(at==row.end())throw std::runtime_error("Missing completed-runeword column: "+field);
    if(at->second.empty())return fallback;int n{};if(!Number(at->second,n)||n<0||n>1000000)throw std::runtime_error("Invalid completed-runeword integer: "+field);return static_cast<unsigned>(n);
}
inline unsigned Capacity(const Base& b,unsigned level) {return b.sockets[level<=b.threshold1?0:level<=b.threshold2?1:2];}
inline bool Compatible(const Base& b,const std::vector<std::string>& allowed,const std::vector<std::string>& excluded,unsigned sockets) {
    return Capacity(b,99)>=sockets&&std::any_of(allowed.begin(),allowed.end(),[&](const auto& t){return b.types.contains(t);})
        &&std::none_of(excluded.begin(),excluded.end(),[&](const auto& t){return b.types.contains(t);});
}
inline Definitions Read(const std::filesystem::path& package,const Scrap::Definitions& items) {
    const auto excel=package/"data/global/excel";Definitions result;std::unordered_map<std::string,Row> types;
    for(const auto& row:MarketDisplay::ReadDisplayTable(excel/"itemstatcost.txt"))if(row.at("Stat")=="item_singleskill") {
        const auto id=row.find("*ID");result.singleSkillStat=Integer(row,id!=row.end()?"*ID":"ID");}
    for(auto row:MarketDisplay::ReadDisplayTable(excel/"itemtypes.txt"))if(!row.at("Code").empty())if(!types.emplace(row.at("Code"),row).second)throw std::runtime_error("Duplicate completed-runeword item type.");
    for(const auto* file:{"weapons.txt","armor.txt"})for(auto row:MarketDisplay::ReadDisplayTable(excel/file)) {
        std::uint32_t code{};if(row.at("code").empty()||row.at("code")=="Expansion")continue;
        if(!PackItemCode(row.at("code"),code))throw std::runtime_error("Invalid completed-runeword base code.");
        const auto definition=items.find(code);if(definition==items.end()||definition->second.quest||row.at("spawnable")!="1"||!Integer(row,"gemsockets"))continue;
        const auto& type=types.at(row.at("type"));Base b;b.code=code;b.primary=row.at("type");b.types=definition->second.types;b.weapon=std::string_view(file)=="weapons.txt";
        b.level=std::clamp(Integer(row,"level",1),1u,99u);b.tier=row.at("code")==row.at("ultracode")?2:row.at("code")==row.at("ubercode")?1:0;
        b.threshold1=Integer(type,"MaxSocketsLevelThreshold1");b.threshold2=Integer(type,"MaxSocketsLevelThreshold2");
        if(!b.threshold1||b.threshold1>b.threshold2||b.threshold2>99)throw std::runtime_error("Invalid completed-runeword socket thresholds.");
        for(unsigned i=0;i<3;++i)b.sockets[i]=std::min(Integer(row,"gemsockets"),Integer(type,"MaxSockets"+std::to_string(i+1)));
        b.ethereal=!Integer(row,"nodurability")&&Integer(row,"durability")&&!b.types.contains("bow")&&!b.types.contains("xbow");
        if(!result.bases.emplace(code,std::move(b)).second)throw std::runtime_error("Duplicate completed-runeword base.");
    }
    const auto rows=MarketDisplay::ReadDisplayTable(excel/"runes.txt");
    for(unsigned record=0;record<rows.size();++record){const auto& row=rows[record];if(row.at("complete")!="1")continue;
        Recipe r;r.record=record;r.key=row.at("Name");r.name=row.at("*Rune Name");bool ended=false;
        r.offlineAllowed=row.at("disallowCraftingInNonLadder")!="1";
        auto season=[&](const char* key){const auto& text=row.at(key);int value=0;if(!text.empty()&&(!Number(text,value)||value<SHRT_MIN||value>SHRT_MAX))throw std::runtime_error("Invalid runeword season bound.");return static_cast<short>(value);};
        r.firstSeason=season("firstLadderSeason");r.lastSeason=season("lastLadderSeason");
        for(unsigned i=1;i<=6;++i){const auto& rune=row.at("Rune"+std::to_string(i));if(rune.empty()){ended=true;continue;}std::uint32_t code{};
            if(ended||!PackItemCode(rune,code)||!items.contains(code))throw std::runtime_error("Invalid completed-runeword rune sequence.");r.runes.push_back(code);}
        if(r.runes.size()<2)throw std::runtime_error("Invalid completed-runeword rune count.");
        std::vector<std::string> allowed,excluded;
        for(unsigned i=1;i<=6;++i)if(const auto& type=row.at("itype"+std::to_string(i));!type.empty()){if(!types.contains(type))throw std::runtime_error("Unknown completed-runeword type.");allowed.push_back(type);}
        for(unsigned i=1;i<=3;++i)if(const auto& type=row.at("etype"+std::to_string(i));!type.empty()){if(!types.contains(type))throw std::runtime_error("Unknown completed-runeword exclusion.");excluded.push_back(type);}
        for(const auto& [code,b]:result.bases)if(Compatible(b,allowed,excluded,static_cast<unsigned>(r.runes.size())))r.bases.push_back(code);
        if(!r.bases.empty())result.recipes.emplace(record,std::move(r));
    }return result;
}
inline bool Preferred(std::string_view name,std::uint32_t code) {
    // Choices supported by the existing diablo2.io recipe/trade research.
    static const std::map<std::string,std::vector<std::string>> preferred{
        {"Grief",{"7cr","7wa"}},{"Fortitude",{"utp","uui","uar"}},
        {"Infinity",{"7s8","7wc","7pa","7s7","7br","scy"}},
        {"Insight",{"7s8","7wc","7pa","7s7","9vo"}},
        {"Spirit",{"crs","uit","pab","pac"}},{"Enigma",{"utp","uui","xtp","mpl"}},
        {"Stealth",{"qui","lea"}},{"Lore",{"cap","skp"}},
        {"Heart of the Oak",{"fla"}},{"Call to Arms",{"fla","crs"}}};
    const auto found=preferred.find(std::string(name));if(found==preferred.end())return false;
    return std::find(found->second.begin(),found->second.end(),Market::CodeText(code))!=found->second.end();
}
inline double BaseWeight(const Recipe& r,const Base& b) {
    double weight=1.0+.5*b.tier;if(Preferred(r.name,b.code))weight+=60;
    if(r.name=="Fortitude"&&b.weapon)weight*=.08;return weight;
}
inline Market::CompletedPlan Select(const Definitions& definitions,const Recipe& r,std::uint64_t seed) {
    std::mt19937_64 random(seed);double total=0;for(auto code:r.bases)total+=BaseWeight(r,definitions.bases.at(code));
    auto roll=Market::UnitRandom(random)*total;const Base* selected=&definitions.bases.at(r.bases.back());
    for(auto code:r.bases){const auto& b=definitions.bases.at(code);roll-=BaseWeight(r,b);if(roll<=0){selected=&b;break;}}
    unsigned minimum=selected->level;while(minimum<99&&Capacity(*selected,minimum)<r.runes.size())++minimum;
    Market::CompletedPlan plan;plan.code=selected->code;plan.quality=random()%100<15?3u:2u;plan.level=minimum+static_cast<unsigned>(random()%(100-minimum));
    plan.flags=D2RL::Items::ItemStateIdentified|(selected->ethereal&&random()%100<25?D2RL::Items::ItemStateEthereal:0u);plan.sockets=static_cast<unsigned>(r.runes.size());return plan;
}
inline bool Valid(const Definitions& definitions,const Recipe& r,const Market::CompletedPlan& plan) {
    const auto base=definitions.bases.find(plan.code);return base!=definitions.bases.end()&&std::find(r.bases.begin(),r.bases.end(),plan.code)!=r.bases.end()
        &&plan.level>=1&&plan.level<=99&&(plan.quality==2||plan.quality==3)&&(plan.flags&D2RL::Items::ItemStateIdentified)&&!(plan.flags&~D2RL::Items::AllItemStates)
        &&(!(plan.flags&D2RL::Items::ItemStateEthereal)||base->second.ethereal)&&plan.sockets==r.runes.size()&&Capacity(base->second,plan.level)>=plan.sockets;
}
inline double ComponentPrice(const Market::Catalog& economy,const Definitions& definitions,const Recipe& r,const Market::CompletedPlan& plan,double fraction,unsigned staffmods) {
    double runes=0;for(auto code:r.runes){const auto* currency=Market::FindCurrency(economy,code);if(!currency)throw std::runtime_error("Missing completed-runeword rune value.");runes+=currency->value;}
    // Prefer a matching base condition. A general base estimate remains only a
    // simulation input; it does not claim a completed item's replacement floor.
    double base=0;unsigned best=0;
    for(const auto& e:economy.entries)if(e.kind=="base"&&e.code==plan.code&&std::count(e.id.begin(),e.id.end(),':')==3){const unsigned score=(e.sockets==plan.sockets?4u:0u)+(e.ethereal==((plan.flags&D2RL::Items::ItemStateEthereal)!=0)?2u:0u);
        const auto value=Market::Price(e,.5);if(score>best||(!base&&score==best)){best=score;base=value;}else if(score==best)base=std::min(base,value);}
    const auto& b=definitions.bases.at(plan.code);if(!base)base=.01*(1+b.tier);
    const auto utility=Preferred(r.name,plan.code)?1.0:.5+.15*b.tier;
    const auto roll=.6+.6*std::clamp(fraction,0.0,1.0);
    // Staffmod count is an explicitly modest placeholder rather than a perfect
    // skill premium. Exact coveted combinations still need comparable cohorts.
    const auto staff=std::min(staffmods,3u)*.03;
    return std::max(.01,runes*utility*roll+base*(plan.quality==3?1.1:1.0)+staff);
}
}
