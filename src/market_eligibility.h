#pragma once
// Market-only rules derived from this mod's active tables. MIT, MadMike.
namespace TownVendor::MarketEligibility {
using Row=MarketDisplay::TableRow;
struct Rule {bool quest{},spawnable{},blocked{},unusedScroll{};};
struct Named {std::uint32_t code{};bool enabled{},buyOnlyBlocked{};};
struct Definitions {
    std::map<std::uint32_t,Rule> codes;std::vector<Named> unique,set;
    std::set<std::uint32_t> questMaterials;
    static bool NeedsIdentification(unsigned quality){return quality>=4&&quality<=8;}
    bool Allowed(const D2RL::Items::ItemInfo& item,const std::set<std::uint32_t>& materials,bool buy=false) const {
        const auto at=codes.find(item.code);if(at==codes.end()||at->second.blocked)return false;
        const auto& rule=at->second;
        if(rule.quest&&(!questMaterials.contains(item.code)||!materials.contains(item.code)))return false;
        if(rule.unusedScroll&&!materials.contains(item.code))return false;
        const auto quality=static_cast<unsigned>(item.quality);
        if(quality<1||quality>8)return false;
        if(NeedsIdentification(quality)&&!(item.stateFlags&D2RL::Items::ItemStateIdentified))return false;
        const Named* named=nullptr;
        if(quality==5||quality==7){const auto& rows=quality==7?unique:set;
            if(item.qualityRecordId<0||static_cast<std::size_t>(item.qualityRecordId)>=rows.size())return false;
            named=&rows[item.qualityRecordId];if(!named->enabled||named->code!=item.code)return false;
            if(buy&&named->buyOnlyBlocked)return false;
        }
        // A non-droppable base can still be legitimate named reward gear or an
        // explicitly researched crafting material. Dead ordinary rows cannot.
        return rule.spawnable||rule.quest||named||materials.contains(item.code);
    }
    bool Offer(const Market::Entry& entry,const std::set<std::uint32_t>& materials) const {
        if(entry.kind=="runeword")return true; // Actual selected base is checked after construction.
        D2RL::Items::ItemInfo item{};item.code=entry.code;item.quality=static_cast<D2RL::Items::Quality>(entry.quality);item.qualityRecordId=entry.record;item.stateFlags=D2RL::Items::ItemStateIdentified;
        return Allowed(item,materials,true);
    }
};
inline std::string Field(const Row& row,const std::string& key){const auto at=row.find(key);return at==row.end()?std::string{}:at->second;}
inline Definitions Read(const std::filesystem::path& package,const Scrap::Definitions& items) {
    Definitions result;const auto excel=package/"data/global/excel";
    // These are the existing explicit recipe-material exceptions used by the
    // catalog compiler, not a blanket exception for anything labeled material.
    for(const auto* text:{"pk1","pk2","pk3","dhn","bey","mbr","toa","tes","ceh","bet","fed","xa1","xa2","xa3","xa4","xa5","je1","csz","rt1","rt2","rt3"}){
        std::uint32_t code{};if(PackItemCode(text,code))result.questMaterials.insert(code);
    }
    for(const auto* file:{"weapons.txt","armor.txt","misc.txt"})for(const auto& row:MarketDisplay::ReadDisplayTable(excel/file)){
        std::uint32_t code{};if(!PackItemCode(Field(row,"code"),code))continue;const auto d=items.find(code);if(d==items.end())continue;
        const auto& types=d->second.types;Rule r;r.quest=d->second.quest;r.spawnable=Field(row,"spawnable")=="1";
        const auto spell=Field(row,"pSpell");
        r.blocked=types.contains("mdye")||types.contains("gstu")||types.contains("play")||types.contains("gold")
            ||(Field(row,"useable")=="1"&&(spell=="10"||spell=="11"||spell=="12"));
        r.unusedScroll=types.contains("scro")&&Field(row,"useable")=="0"&&spell=="-1";
        result.codes.emplace(code,r);
    }
    for(const auto* file:{"uniqueitems.txt","setitems.txt"}){
        auto& rows=std::string_view(file)=="uniqueitems.txt"?result.unique:result.set;
        for(const auto& row:MarketDisplay::ReadDisplayTable(excel/file)){
            const auto key=Field(row,"index");if(key=="Expansion")continue;Named n;
            n.enabled=PackItemCode(Field(row,std::string_view(file)=="uniqueitems.txt"?"code":"item"),n.code)&&Field(row,"spawnable")=="1"&&Field(row,"disabled")!="1";
            const auto item=items.find(n.code);n.buyOnlyBlocked=item!=items.end()&&item->second.types.contains("char")&&(key=="Annihilus"||key=="Hellfire Torch");
            rows.push_back(n);
        }
    }return result;
}
}
