#pragma once
#include "vendor_policy.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace TownVendor {
inline std::vector<std::string> Cells(std::string_view text) {
    std::vector<std::string> values;
    for(std::size_t start=0;;) {
        const auto end=text.find('\t',start);
        values.emplace_back(text.substr(start,end==text.npos?end:end-start));
        if(end==text.npos)return values;
        start=end+1;
    }
}
inline bool Number(std::string_view s,int& value) noexcept {
    auto [end,error]=std::from_chars(s.data(),s.data()+s.size(),value);
    return !s.empty()&&error==std::errc{}&&end==s.data()+s.size();
}
struct Catalog { int npcClass{-1}; std::array<int,5> npcClasses{-1,-1,-1,-1,-1},markerClasses{-1,-1,-1,-1,-1}; unsigned monsterRows{}; };
inline bool ReadCatalog(const std::filesystem::path& package,Catalog& out) {
    std::ifstream input(package/L"data/global/excel/monstats.txt",std::ios::binary);
    std::string line;
    if(!std::getline(input,line))return false;
    if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    auto columns=Cells(line);
    if(std::set<std::string>(columns.begin(),columns.end()).size()!=columns.size())return false;
    auto col=[&](std::string_view key) {
        for(std::size_t i=0;i<columns.size();++i)if(columns[i]==key)return i;
        return columns.size();
    };
    const auto id=col("Id"),name=col("NameStr"),base=col("BaseId"),interact=col("interact"),inventory=col("inventory");
    if(id==columns.size()||name==columns.size()||base==columns.size()||interact==columns.size()||inventory==columns.size())return false;
    Catalog found;
    while(std::getline(input,line)) {
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        auto cells=Cells(line);
        cells.resize(columns.size());
        if(cells[id].empty()||cells[id]=="Expansion")continue;
        for(unsigned i=0;i<NpcIds.size();++i)if(cells[id]==NpcIds[i]) {
            if(found.npcClasses[i]!=-1||cells[name]!=NpcNameKey||cells[base]!=NpcIds[i]||cells[interact]!="1"||cells[inventory]!="1")return false;
            found.npcClasses[i]=static_cast<int>(found.monsterRows);
            if(i==0)found.npcClass=found.npcClasses[0];
        }
        for(unsigned i=0;i<TownMarkers.size();++i)if(cells[id]==TownMarkers[i]) {
            if(found.markerClasses[i]!=-1)return false;
            found.markerClasses[i]=static_cast<int>(found.monsterRows);
        }
        ++found.monsterRows;
    }
    if(found.npcClass<=0||found.npcClass>=32767)return false;
    for(const auto npc:found.npcClasses)if(npc<=0||npc>=32767)return false;
    for(const auto marker:found.markerClasses)if(marker<=0)return false;
    out=found;
    return true;
}
}
