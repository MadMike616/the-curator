#pragma once
namespace TownVendor::MarketDisplay {
struct SuperiorRange {std::string property;int low{},high{};std::vector<std::pair<unsigned,unsigned>> stats;};
using SuperiorRanges=std::vector<SuperiorRange>;
using TableRow=std::unordered_map<std::string,std::string>;
inline std::vector<TableRow> ReadDisplayTable(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);std::string line;if(!std::getline(input,line))throw std::runtime_error("Missing Superior preview definitions.");
    if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);if(!line.empty()&&line.back()=='\r')line.pop_back();const auto columns=Cells(line);std::set<std::string> unique;
    for(const auto& column:columns)if(column.empty()||!unique.insert(column).second)throw std::runtime_error("Invalid Superior preview columns.");
    std::vector<TableRow> rows;
    while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();const auto values=Cells(line);TableRow row;
        for(std::size_t i=0;i<columns.size();++i)row[columns[i]]=i<values.size()?values[i]:"";rows.push_back(std::move(row));
        if(rows.size()>32768)throw std::runtime_error("Oversized Superior preview definitions.");}
    return rows;
}
inline SuperiorRanges ReadSuperiorRanges(const std::filesystem::path& package) {
    const auto excel=package/"data/global/excel";const auto qualities=ReadDisplayTable(excel/"qualityitems.txt"),properties=ReadDisplayTable(excel/"properties.txt"),costs=ReadDisplayTable(excel/"itemstatcost.txt");
    std::unordered_map<std::string,TableRow> propertyMap;std::unordered_map<std::string,std::pair<unsigned,unsigned>> statMap;
    for(const auto& row:properties)if(const auto at=row.find("code");at!=row.end())propertyMap[at->second]=row;
    for(auto row:costs){int id{},shift=0;if(!Number(row["*ID"].empty()?row["ID"]:row["*ID"],id)||id<0||id>32767)continue;
        if(!row["ValShift"].empty()&&(!Number(row["ValShift"],shift)||shift<0||shift>16))continue;
        statMap[row["Stat"]]={static_cast<unsigned>(id),static_cast<unsigned>(shift)};}
    SuperiorRanges result;std::set<std::string> ambiguous;
    for(auto row:qualities)for(const auto* index:{"1","2"}){
        const auto key=std::string("mod")+index;const auto property=row[key+"code"];if(property.empty())continue;
        int low{},high{};if(!Number(row[key+"min"],low)||!Number(row[key+"max"],high)||low<0||high<low||high>32767)continue;
        const auto p=propertyMap.find(property);if(p==propertyMap.end())continue;SuperiorRange range{property,low,high,{}};
        if(p->second.at("func1")=="7") { // Native Enhanced Damage property couples min/max percentages.
            for(const auto* name:{"item_mindamage_percent","item_maxdamage_percent"})if(statMap.contains(name))range.stats.push_back(statMap.at(name));
        }else for(unsigned n=1;n<=7;++n){const auto name=p->second.find("stat"+std::to_string(n));if(name!=p->second.end()&&statMap.contains(name->second))range.stats.push_back(statMap.at(name->second));}
        if(range.stats.empty())continue;
        const auto found=std::find_if(result.begin(),result.end(),[&](const auto& r){return r.property==property;});
        if(found==result.end())result.push_back(std::move(range));else if(found->low!=low||found->high!=high||found->stats!=range.stats)ambiguous.insert(property);
    }
    std::erase_if(result,[&](const auto& range){return ambiguous.contains(range.property);});return result;
}
struct NumericLine {std::string skeleton,number;std::size_t at{},size{};unsigned count{};char color{'0'},leading{'0'};};
inline NumericLine AnalyzeLine(std::string_view text) {
    NumericLine result;char color='0';bool visible=false;
    for(std::size_t i=0;i<text.size();){if(const auto n=Marker(text,i)){color=text[i+n-1];i+=n;continue;}
        if(!visible){result.leading=color;visible=true;}
        if(text[i]>='0'&&text[i]<='9'){const auto begin=i;while(i<text.size()&&text[i]>='0'&&text[i]<='9')++i;
            if(++result.count==1){result.at=begin;result.size=i-begin;result.number=text.substr(begin,result.size);result.color=color;}result.skeleton+='#';
        }else result.skeleton+=text[i++];
    }return result;
}
inline std::vector<std::string> Lines(std::string_view text) {std::vector<std::string> lines;std::istringstream input{std::string(text)};std::string line;while(std::getline(input,line))lines.push_back(std::move(line));return lines;}
inline std::string JoinLines(const std::vector<std::string>& lines) {std::string result;for(const auto& line:lines){if(!result.empty())result+='\n';result+=line;}return result;}
// Compare localized native printf labels with actual numeric tooltip lines.
// This keeps durability among base attributes without matching English text or
// mistaking a blue magic property for the item's defense/damage header.
inline std::string FormatSkeleton(std::string_view format) {
    auto plain=Plain(std::string(format));std::string result;
    for(std::size_t i=0;i<plain.size();){
        if(plain[i]!='%'){result+=plain[i++];continue;}
        if(i+1<plain.size()&&plain[i+1]=='%'){result+='%';i+=2;continue;}
        auto end=i+1;while(end<plain.size()&&std::string_view("0123456789$-+ .hl").find(plain[end])!=std::string_view::npos)++end;
        if(end<plain.size()&&std::string_view("diu").find(plain[end])!=std::string_view::npos){result+='#';i=end+1;}
        else result+=plain[i++];
    }return result;
}
inline std::string PlaceDurability(std::string text,std::string line,const std::vector<std::string>& combatFormats,std::string_view durabilityFormat) {
    auto lines=Lines(text);std::size_t at=0;
    const auto wear=FormatSkeleton(durabilityFormat);
    for(std::size_t i=1;i<lines.size();++i){
        const auto value=AnalyzeLine(lines[i]);
        if(value.leading!='0'||!value.count)continue;
        if(!wear.empty()&&value.skeleton==wear)return text; // A native counter already exists.
        for(const auto& format:combatFormats)if(!format.empty()&&value.skeleton==FormatSkeleton(format)){at=i+1;break;}
    }
    if(!at)return text; // Unknown native attribute layout: do not invent its order.
    lines.insert(lines.begin()+at,Tag('0')+line);return JoinLines(lines);
}
inline std::string NumericPrefix(std::string_view text) {
    auto plain=Plain(std::string(text));auto at=plain.find_first_of("0123456789");if(at&&at!=std::string::npos&&plain[at-1]=='(')--at;return at==std::string::npos?std::string{}:plain.substr(0,at);
}
inline bool RangedDamageLine(std::string_view line) {
    const auto value=AnalyzeLine(line);
    // Either endpoint can be fixed. One roll interval contributes two numbers,
    // so fixed/ranged headers have three numbers and ranged/ranged have four.
    return value.leading=='0'&&(value.count==3||value.count==4)&&line.find(Tag('U')+"(")!=std::string_view::npos;
}
inline bool HasRangedDamageHeader(std::string_view tooltip) {
    for(const auto& line:Lines(tooltip))if(RangedDamageLine(line))return true;return false;
}
inline std::string ExactDamageHeader(std::string_view named,std::string_view neutral) {
    auto lines=Lines(named);const auto values=Lines(neutral);
    for(auto& line:lines)if(RangedDamageLine(line)){
        const auto prefix=NumericPrefix(line);if(prefix.empty())continue;
        for(const auto& value:values){const auto n=AnalyzeLine(value);
            if(n.leading=='0'&&n.count==2&&value.find(Tag('U')+"(")==std::string::npos&&NumericPrefix(value)==prefix){line=value;break;}}
    }return JoinLines(lines);
}
inline std::string SuperiorValues(std::string_view named,std::string_view modifiers) {
    auto header=Lines(named);const auto values=Lines(modifiers);
    const auto start=[](const auto& lines){return std::find_if(lines.begin(),lines.end(),[](const auto& line){return !Plain(line).empty()&&AnalyzeLine(line).leading=='3';});};
    const auto body=start(values),old=start(header);
    if(body!=values.end()){header.erase(old,header.end());header.insert(header.end(),body,values.end());return JoinLines(header);}
    auto result=std::string(modifiers);if(!named.empty()&&!result.empty())result=std::string(named.substr(0,named.find('\n')))+result.substr(result.find('\n')==std::string::npos?result.size():result.find('\n'));return result;
}
inline std::string SuperiorSpan(std::string actual,std::string_view low,std::string_view high) {
    auto values=Lines(actual);const auto lows=Lines(low),highs=Lines(high);
    for(auto& line:values){const auto value=AnalyzeLine(line);if(value.leading!='3'||value.count!=1)continue;
        for(const auto& lo:lows){const auto a=AnalyzeLine(lo);if(a.count!=1||a.leading!='3'||a.skeleton!=value.skeleton)continue;
            for(const auto& hi:highs){const auto b=AnalyzeLine(hi);if(b.count==1&&b.leading=='3'&&b.skeleton==value.skeleton&&a.number!=b.number){
                line.replace(value.at,value.size,Tag('U')+"("+a.number+"-"+b.number+")"+Tag(value.color));break;}}
            break;
        }
    }return JoinLines(values);
}
}
