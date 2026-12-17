#pragma once
// Display definitions are independent of whether an item has researched pricing.
namespace TownVendor::MarketDisplay {
struct Item {std::string key,name,icon,baseName;};
using Catalog=std::unordered_map<std::uint32_t,Item>;
inline bool JewelSprite(std::string_view icon,std::uint32_t code) noexcept {
    return (code==0x2077656au||code==0x20776a63u)&&icon=="ITEMS/misc/gem/perfect_diamond";
}
inline std::string Icon(std::string icon,std::uint32_t code,int graphic) {
    // The six numbered sub-sprites use the actual native inventory index.
    // An unavailable index must never advertise an invented jewel color.
    if(JewelSprite(icon,code)) {
        if(graphic<0||graphic>=6)return {};
        icon+=std::to_string(graphic+1);
    }
    return icon;
}
// Current D2R widgets use U+E07E plus one style byte. Legacy snapshots may
// contain FF/c or UTF-8 y-diaeresis/c instead; normalize those on input only.
inline std::size_t Marker(std::string_view text,std::size_t at) {
    if(text.substr(at,3)=="\xee\x81\xbe"&&at+3<text.size())return 4;
    if(text.substr(at,3)=="\xc3\xbf" "c"&&at+3<text.size())return 4;
    if(static_cast<unsigned char>(text[at])==255&&at+2<text.size()&&text[at+1]=='c')return 3;
    return 0;
}
inline std::string Tag(char color) {return std::string("\xee\x81\xbe")+color;}
inline std::string Plain(std::string text) {
    for(std::size_t i=0;i<text.size();) {
        if(const auto count=Marker(text,i))text.erase(i,count);else ++i;
    }
    return text;
}
inline std::string Tooltip(std::string_view native) {
    // D2R's item snapshot lists lines from the bottom upward. Widget hover text
    // lays lines out from the top downward; keep each line's native color tags.
    std::vector<std::string> lines;std::istringstream input{std::string(native)};std::string line;
    char color='0';
    while(std::getline(input,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        // Materialize the inherited style BEFORE reversing the native lines.
        // Names and most modifier lines have no explicit marker of their own.
        std::string normalized=Tag(color);
        for(std::size_t i=0;i<line.size();)if(const auto count=Marker(line,i)){
            color=line[i+count-1];normalized+=Tag(color);i+=count;
        }else normalized+=line[i++];
        lines.push_back(std::move(normalized));
    }
    while(!lines.empty()&&Plain(lines.back()).empty())lines.pop_back();
    std::reverse(lines.begin(),lines.end());std::string result;
    for(const auto& part:lines){if(!result.empty())result+='\n';result+=part;}
    return result;
}
inline std::string Name(std::string_view tooltip) {
    auto text=Plain(std::string(tooltip.substr(0,tooltip.find('\n'))));
    // The loader may append the item level to the first line.
    const auto at=text.rfind(" (");if(at!=std::string::npos&&text.back()==')'&&at+2<text.size()-1&&std::all_of(text.begin()+at+2,text.end()-1,[](char c){return c>='0'&&c<='9';}))text.resize(at);
    return text;
}
inline char NameColor(std::string_view tooltip) {
    char color='0';const auto end=tooltip.find('\n');
        for(std::size_t i=0;i<std::min(end,tooltip.size());++i){if(const auto count=Marker(tooltip,i)){color=tooltip[i+count-1];i+=count-1;}else if(tooltip[i]!=' '&&tooltip[i]!='\t'&&tooltip[i]!='\r')return color;}
    return color;
}
inline Catalog Read(const std::filesystem::path& package) {
    std::ifstream input(package/"data/hd/items/items.json",std::ios::binary);
    const std::string json(std::istreambuf_iterator<char>(input),{});
    if(json.empty()||json.size()>8*1024*1024)throw std::runtime_error("Missing or oversized Market item artwork definitions.");
    const std::regex pattern(R"ITEM("([^"\\]{1,4})"\s*:\s*\{[^{}]*"asset"\s*:\s*"([a-zA-Z0-9_/-]+)")ITEM");
    std::unordered_map<std::string,std::string> assets;
    for(auto at=std::sregex_iterator(json.begin(),json.end(),pattern);at!=std::sregex_iterator();++at)assets[(*at)[1].str()]=(*at)[2].str();
    Catalog result;
    for(const auto& part:std::array<std::pair<const char*,const char*>,3>{{{"weapons.txt","weapon"},{"armor.txt","armor"},{"misc.txt","misc"}}}) {
        std::ifstream file(package/"data/global/excel"/part.first,std::ios::binary);std::string line;
        if(!std::getline(file,line))throw std::runtime_error("Missing Market item display table.");
        if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);if(!line.empty()&&line.back()=='\r')line.pop_back();const auto columns=Cells(line);
        const auto col=[&](const char* key){const auto at=std::find(columns.begin(),columns.end(),key);if(at==columns.end())throw std::runtime_error("Missing Market item name column.");return static_cast<std::size_t>(at-columns.begin());};
        const auto codeColumn=col("code"),nameColumn=col("namestr"),baseColumn=col("name");
        while(std::getline(file,line)) {
            if(!line.empty()&&line.back()=='\r')line.pop_back();auto values=Cells(line);values.resize(columns.size());std::uint32_t code{};
            if(values[codeColumn].empty()||values[codeColumn]=="Expansion")continue;
            if(!PackItemCode(values[codeColumn],code))throw std::runtime_error("Invalid Market display code.");
            Item item;item.key=values[nameColumn];item.name=item.key;item.baseName=values[baseColumn];
            if(const auto found=assets.find(values[codeColumn]);found!=assets.end())item.icon=std::string("ITEMS/")+part.second+"/"+found->second;
            result.emplace(code,std::move(item));
        }
    }
    return result;
}
}
