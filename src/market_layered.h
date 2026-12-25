#pragma once
// Layered skill rolls must not inherit the display item's example spell level.
// Render the real modifiers with a neutral item and retain the named header.
namespace TownVendor::MarketDisplay {
inline std::set<unsigned> ReadLayeredStats(const std::filesystem::path& package) {
    std::set<unsigned> result;
    for(auto row:ReadDisplayTable(package/"data/global/excel/itemstatcost.txt")){int id{},encoding{};
        if(Number(row["*ID"].empty()?row["ID"]:row["*ID"],id)&&id>=0&&id<=32767
            &&Number(row["Encode"],encoding)&&encoding>=1&&encoding<=3)result.insert(static_cast<unsigned>(id));
    }return result;
}
inline std::string LayeredKey(std::string_view line) {
    auto key=AnalyzeLine(line).skeleton;
    for(auto at=key.find("(#-#)");at!=std::string::npos;at=key.find("(#-#)"))key.replace(at,5,"#");
    return key;
}
inline std::string LayeredValues(std::string_view named,std::string_view actual,std::string_view without) {
    std::set<std::string> unchanged;for(const auto& line:Lines(without))unchanged.insert(Plain(line));
    std::map<std::string,std::vector<std::string>> replacements;
    for(const auto& line:Lines(actual))if(AnalyzeLine(line).leading=='3'&&!unchanged.contains(Plain(line)))replacements[LayeredKey(line)].push_back(line);
    std::vector<std::string> output;std::set<std::string> written;
    for(const auto& line:Lines(named)){const auto key=LayeredKey(line);const auto found=replacements.find(key);
        if(AnalyzeLine(line).leading!='3'||found==replacements.end())output.push_back(line);
        else if(written.insert(key).second)output.insert(output.end(),found->second.begin(),found->second.end());
    }
    for(const auto& [key,lines]:replacements)if(!written.contains(key))output.insert(output.end(),lines.begin(),lines.end());
    return JoinLines(output);
}
}
