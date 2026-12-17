#pragma once
namespace TownVendor::MarketSearch {
using Index=std::unordered_map<std::uint32_t,std::string>;
enum class Filter:unsigned {All,Inferior,Normal,Superior,Magic,Set,Rare,Unique,Crafted,Runeword,Runes,Miscellaneous,Count};
struct Category {bool equippable{},rune{};};
using Categories=std::unordered_map<std::uint32_t,Category>;
inline Categories BuildCategories(const std::filesystem::path& package,const Scrap::Definitions& definitions) {
    std::set<std::string> equipment;
    for(const auto& row:MarketDisplay::ReadDisplayTable(package/"data/global/excel/itemtypes.txt")) {
        const auto code=row.find("Code");if(code==row.end()||code->second.empty())continue;
        for(const auto* key:{"BodyLoc1","BodyLoc2"})if(const auto value=row.find(key);value!=row.end()&&!value->second.empty()&&value->second!="none")equipment.insert(code->second);
    }
    Categories result;for(const auto& [code,item]:definitions){Category c;c.rune=item.types.contains("rune");
        c.equippable=std::any_of(item.types.begin(),item.types.end(),[&](const auto& type){return equipment.contains(type);});result.emplace(code,c);}
    return result;
}
inline bool MatchesFilter(const Categories& categories,Filter filter,std::uint32_t code,unsigned quality,bool runeword) {
    if(filter==Filter::All)return true;
    if(filter==Filter::Runeword)return runeword;
    if(filter==Filter::Runes||filter==Filter::Miscellaneous){const auto item=categories.find(code);if(item==categories.end())return false;
        return filter==Filter::Runes?item->second.rune:!item->second.equippable;}
    return static_cast<unsigned>(filter)<=8&&static_cast<unsigned>(filter)==quality;
}
inline std::string Normalize(std::string_view input) {
    auto text=MarketDisplay::Plain(std::string(input));
    const auto count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0);
    if(count>0){std::wstring wide(count,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),wide.data(),count);
        const auto n=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,wide.data(),count,nullptr,0,nullptr,nullptr,0);
        if(n>0){std::wstring lowered(n,L'\0');LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,wide.data(),count,lowered.data(),n,nullptr,nullptr,0);
            const auto bytes=WideCharToMultiByte(CP_UTF8,0,lowered.data(),n,nullptr,0,nullptr,nullptr);
            if(bytes>0){text.resize(bytes);WideCharToMultiByte(CP_UTF8,0,lowered.data(),n,text.data(),bytes,nullptr,nullptr);}}}
    text=Market::Lower(std::move(text));for(auto& c:text)if(c=='-'||c=='_'||c=='/')c=' ';return text;
}
struct Query {std::vector<std::string> terms;std::vector<unsigned> sockets;};
inline Query Parse(std::string_view text) {
    std::istringstream input(Normalize(text));std::vector<std::string> words;std::string word;while(input>>word)words.push_back(word);Query query;
    const auto number=[](std::string_view value,unsigned& result){if(value.empty()||value.size()>2||!std::all_of(value.begin(),value.end(),[](char c){return c>='0'&&c<='9';}))return false;result=0;for(char c:value)result=result*10+static_cast<unsigned>(c-'0');return true;};
    for(std::size_t i=0;i<words.size();++i){unsigned count{};const auto& value=words[i];
        if(number(value,count)&&i+1<words.size()&&(words[i+1]=="socket"||words[i+1]=="sockets")){query.sockets.push_back(count);++i;}
        else if(value.size()>2&&value.ends_with("os")&&number(std::string_view(value).substr(0,value.size()-2),count))query.sockets.push_back(count);
        else query.terms.push_back(value);
    }return query;
}
inline Index Build(const std::filesystem::path& package,const Scrap::Definitions& definitions,const MarketDisplay::Catalog& display) {
    std::unordered_map<std::string,std::string> labels;std::unordered_map<std::string,std::set<std::string>> slots;
    const std::unordered_map<std::string,std::string> bodySlots{{"tors","tors"},{"head","helm"},{"feet","boot"},{"glov","glov"},{"belt","belt"},{"rrin","ring"},{"lrin","ring"},{"neck","amul"}};
    for(const auto& row:MarketDisplay::ReadDisplayTable(package/"data/global/excel/itemtypes.txt")){
        const auto code=row.find("Code"),name=row.find("ItemType");if(code!=row.end()&&name!=row.end())labels[code->second]=name->second;
        if(code!=row.end())for(const auto* column:{"BodyLoc1","BodyLoc2"})if(const auto value=row.find(column);value!=row.end())if(const auto slot=bodySlots.find(value->second);slot!=bodySlots.end())slots[code->second].insert(slot->second);
    }
    const std::unordered_map<std::string,std::string> aliases{
        {"tors","armor armour torso body chest bodyarmor bodyarmour"},{"helm","helmet helmets helm helms head headgear"},
        {"boot","boot boots feet foot footwear"},{"glov","glove gloves hands hand gauntlets"},{"belt","belt belts waist"},
        {"shld","shield shields offhand off hand"},{"ring","ring rings finger fingers"},{"amul","amulet amulets necklace necklaces neck"},
        {"weap","weapon weapons"},{"staf","staff staffs staves"},{"knif","knife knives dagger daggers"},{"h2h","claw claws"},
        {"amaz","amazon"},{"sorc","sorceress"},{"necr","necromancer necro"},{"pala","paladin"},{"barb","barbarian barb"},{"drui","druid"},{"assn","assassin"}};
    Index result;
    for(const auto& [code,definition]:definitions){std::string text=Market::CodeText(code);
        if(const auto item=display.find(code);item!=display.end())text+=" "+item->second.key+" "+item->second.baseName;
        for(const auto& type:definition.types){
            // armo is the broad defensive-equipment parent. The user's armor
            // category means torso; do not make every boot/helmet match it.
            if(type=="armo")continue;text+=" "+type;
            if(const auto label=labels.find(type);label!=labels.end())text+=" "+label->second+" "+label->second+"s";
            if(const auto alias=aliases.find(type);alias!=aliases.end())text+=" "+alias->second;
            if(const auto found=slots.find(type);found!=slots.end())for(const auto& slot:found->second)if(const auto alias=aliases.find(slot);alias!=aliases.end())text+=" "+alias->second;
        }result.emplace(code,Normalize(text));
    }return result;
}
struct Candidate {std::uint32_t code{};unsigned quality{},sockets{};bool ethereal{},runeword{};std::string_view name,baseName,condition;};
inline bool Matches(const Index& index,const Query& query,const Candidate& item) {
    for(const auto count:query.sockets)if(item.sockets!=count)return false;
    if(query.terms.empty())return true;
    const char* qualities[]{"","inferior low quality","normal","superior","magic magical","set","rare","unique","crafted"};
    std::string text=std::string(item.name)+" "+std::string(item.baseName)+" "+std::string(item.condition)+" "+qualities[std::min(item.quality,8u)];
    if(item.ethereal)text+=" ethereal eth";if(item.runeword)text+=" runeword rune word";
    if(item.sockets)text+=" socket socketed sockets "+std::to_string(item.sockets)+"os";
    text=Normalize(text);if(const auto found=index.find(item.code);found!=index.end())text+=" "+found->second;
    return std::all_of(query.terms.begin(),query.terms.end(),[&](const auto& term){return text.find(term)!=std::string::npos;});
}
}
