#pragma once
namespace TownVendor::MarketDisplay {
struct SplashBounds {int low{},high{};bool present{};};
struct SplashRanges {
    unsigned stat{},shift{};bool valid{};
    std::vector<SplashBounds> unique,set,runeword,prefix,suffix;
    SplashBounds Bounds(const D2RL::Items::ItemPreviewSpec& spec) const {
        SplashBounds result;
        const auto add=[&](const auto& rows,unsigned index){if(index<rows.size()&&rows[index].present){result.low+=rows[index].low;result.high+=rows[index].high;result.present=true;}};
        if(spec.quality==D2RL::Items::Quality::Unique)add(unique,spec.qualityRecordId);
        else if(spec.quality==D2RL::Items::Quality::Set)add(set,spec.qualityRecordId);
        if(spec.runewordRecordId!=UINT32_MAX)add(runeword,spec.runewordRecordId);
        for(const auto id:spec.prefixIds)if(id)add(prefix,id-1);
        for(const auto id:spec.suffixIds)if(id)add(suffix,id-1);
        return result;
    }
};
inline SplashRanges ReadSplashRanges(const std::filesystem::path& package) {
    const auto excel=package/"data/global/excel";SplashRanges result;
    for(auto row:ReadDisplayTable(excel/"itemstatcost.txt"))if(row["Stat"]=="item_melee_splash"){
        int id{},shift=0;if(!Number(row["*ID"].empty()?row["ID"]:row["*ID"],id)||id<0||id>32767)continue;
        if(!row["ValShift"].empty()&&(!Number(row["ValShift"],shift)||shift<0||shift>16))continue;
        result.stat=static_cast<unsigned>(id);result.shift=static_cast<unsigned>(shift);result.valid=true;
    }
    if(!result.valid)return result;std::set<std::string> properties;
    for(auto row:ReadDisplayTable(excel/"properties.txt"))if(row["func1"]=="1"&&row["stat1"]=="item_melee_splash")properties.insert(row["code"]);
    const auto read=[&](const char* file,const char* marker,unsigned count,const auto& keys){std::vector<SplashBounds> rows;
        for(auto row:ReadDisplayTable(excel/file)){if(row[marker]=="Expansion")continue;SplashBounds bounds;
            for(unsigned n=1;n<=count;++n){const auto i=std::to_string(n);if(!properties.contains(row[keys[0]+i+keys[1]]))continue;
                int low{},high{};if(!Number(row[keys[2]+i+keys[3]],low)||!Number(row[keys[4]+i+keys[5]],high)||low<0||high<low||high>100)continue;
                bounds.low+=low;bounds.high+=high;bounds.present=true;}
            rows.push_back(bounds);
        }return rows;
    };
    const std::array<std::string,6> itemKeys{"prop","","min","","max",""},runeKeys{"T1Code","","T1Min","","T1Max",""},affixKeys{"mod","code","mod","min","mod","max"};
    result.unique=read("uniqueitems.txt","index",12,itemKeys);result.set=read("setitems.txt","index",9,itemKeys);
    result.runeword=read("runes.txt","Name",7,runeKeys);result.prefix=read("magicprefix.txt","Name",3,affixKeys);result.suffix=read("magicsuffix.txt","Name",3,affixKeys);
    return result;
}
}
