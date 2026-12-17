#pragma once
#include "stock_config.h"
#include "catalog.h"
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include "scrap_lottery.h"

namespace TownVendor::Scrap {
struct Output {
    std::uint32_t code{};
    unsigned quality{2},minimum{1},maximum{1},chance{10000},weight{1},level{1};
    unsigned record{RandomRecord},nativeRecord{RandomRecord};std::string key;
};
struct Rule {
    std::string id;
    std::vector<std::uint32_t> codes;
    std::vector<std::string> types;
    std::vector<unsigned> qualities;
    std::vector<std::string> uniques,sets;
    std::vector<unsigned> uniqueRecords,setRecords;
    struct Named {unsigned quality{},record{};std::uint32_t code{};};std::vector<Named> named;
    unsigned failure{},rolls{1};
    bool enabled{true},weighted{},lottery{};
    std::vector<Output> outputs;
    Lottery rewards;
};
struct Settings {bool enabled{};std::vector<Rule> rules;Lottery lottery;};
struct ItemDefinition {std::unordered_set<std::string> types;bool quest{};unsigned width{1},height{1};bool equipment{},normalOnly{},magicOnly{},rare{true};};
using Definitions=std::unordered_map<std::uint32_t,ItemDefinition>;
inline bool QualityAllowed(const ItemDefinition& item,unsigned quality) {
    if(quality<1||quality>7)return false;
    if((quality<=3&&item.magicOnly)||(quality>=4&&item.normalOnly)||(quality==6&&!item.rare))return false;
    return (quality!=1&&quality!=3)||item.equipment;
}

inline bool Parse(std::string_view text,Settings& result,std::string& error) {
    try {
        const auto doc=toml::parse(text);Settings parsed;
        const auto node=doc["scrap"];
        if(!node) {result=parsed;return true;}
        if(!node.is_table())throw std::runtime_error("[scrap] must be a table.");
        for(const auto& [key,value]:*node.as_table()) {(void)value;
            if(key!="enabled"&&key!="rules"&&key!="lottery")throw std::runtime_error("Unknown scrap field: "+std::string(key.str()));
        }
        if(const auto enabled=node["enabled"];enabled) {
            if(!enabled.is_boolean())throw std::runtime_error("[scrap].enabled must be a boolean.");
            parsed.enabled=*enabled.value<bool>();
        }
        auto integer=[](const auto& table,const char* key,unsigned fallback,unsigned lo,unsigned hi) {
            auto n=table[key];if(!n)return fallback;
            auto v=n.template value<std::int64_t>();
            if(!n.is_integer()||!v||*v<lo||*v>hi)throw std::runtime_error(std::string("Invalid scrap integer: ")+key);
            return static_cast<unsigned>(*v);
        };
        auto chance=[](const auto& table,const char* key,unsigned fallback) {
            auto n=table[key];if(!n)return fallback;
            if(!n.is_number())throw std::runtime_error(std::string("Invalid scrap percentage: ")+key);
            auto v=n.template value<double>();
            if(!v||!std::isfinite(*v)||*v<0||*v>100)throw std::runtime_error(std::string("Scrap percentage must be 0..100: ")+key);
            return static_cast<unsigned>(std::lround(*v*100));
        };
        if(const auto list=node["rules"];list) {
            const auto* rules=list.as_array();if(!rules||rules->size()>128)throw std::runtime_error("Define at most 128 scrap rules.");
            std::unordered_set<std::string> ids;
            for(const auto& entry:*rules) {
                const auto* row=entry.as_table();if(!row)throw std::runtime_error("Each scrap rule must be a table.");
                for(const auto& [key,value]:*row) { (void)value;
                    if(key!="id"&&key!="enabled"&&key!="codes"&&key!="types"&&key!="qualities"&&key!="uniques"&&key!="sets"&&key!="unique_records"&&key!="set_records"&&key!="failure_chance_percent"&&key!="output_mode"&&key!="rolls"&&key!="outputs"&&key!="rewards")
                        throw std::runtime_error("Unknown scrap rule field: "+std::string(key.str()));
                }
                Rule rule;rule.id=(*row)["id"].value_or(std::string{});
                if(rule.id.empty()||rule.id.size()>64||!ids.insert(rule.id).second)throw std::runtime_error("Scrap rule IDs must be unique nonempty strings (maximum 64 bytes).");
                if(const auto enabled=(*row)["enabled"];enabled){if(!enabled.is_boolean())throw std::runtime_error("Recipe enabled must be boolean.");rule.enabled=*enabled.value<bool>();}
                for(const char* key:{"uniques","sets"})if(const auto namedList=(*row)[key];namedList){
                    const auto* values=namedList.as_array();if(!values||values->size()>256)throw std::runtime_error("Invalid named salvage input list.");
                    for(const auto& item:*values){const auto name=item.value<std::string>();if(!name||name->empty()||name->size()>256)throw std::runtime_error("Invalid named salvage input.");
                        (std::string_view(key)=="uniques"?rule.uniques:rule.sets).push_back(*name);}
                }
                for(unsigned kind=0;kind<2;++kind)if(const auto variants=(*row)[kind?"unique_records":"set_records"];variants){
                    const auto* values=variants.as_array();const auto& names=kind?rule.uniques:rule.sets;
                    if(!values||values->size()!=names.size())throw std::runtime_error("Named variant IDs must match their selected names.");
                    for(const auto& item:*values){const auto id=item.value<std::int64_t>();if(!item.is_integer()||!id||*id<0||*id>100000)throw std::runtime_error("Invalid named input variant.");(kind?rule.uniqueRecords:rule.setRecords).push_back(static_cast<unsigned>(*id));}
                }
                for(const char* key:{"codes","types"})if(const auto values=(*row)[key];values) {
                    const auto* array=values.as_array();if(!array||array->size()>256)throw std::runtime_error("Scrap codes/types must be arrays of at most 256 strings.");
                    for(const auto& v:*array) {
                        auto value=v.value<std::string>();std::uint32_t code{};
                        if(!value||!PackItemCode(*value,code))throw std::runtime_error("Invalid scrap match code/type.");
                        if(std::string_view(key)=="codes")rule.codes.push_back(code);else rule.types.push_back(*value);
                    }
                }
                if(const auto values=(*row)["qualities"];values) {
                    const auto* array=values.as_array();if(!array||array->size()>8)throw std::runtime_error("Scrap qualities must be an array of numbers 1..8.");
                    for(const auto& v:*array) {
                        auto q=v.value<std::int64_t>();if(!v.is_integer()||!q||*q<1||*q>8)throw std::runtime_error("Scrap qualities must be 1..8.");
                        rule.qualities.push_back(static_cast<unsigned>(*q));
                    }
                }
                rule.failure=chance(*row,"failure_chance_percent",0);
                const auto modeNode=(*row)["output_mode"];
                if(modeNode&&!modeNode.is_string())throw std::runtime_error("Scrap output_mode must be a string.");
                const auto mode=modeNode.value_or(std::string("independent"));
                if(mode!="independent"&&mode!="weighted"&&mode!="grouped")throw std::runtime_error("Unsupported salvage reward selection.");
                rule.weighted=mode=="weighted";rule.rolls=integer(*row,"rolls",1,1,16);
                if(mode=="grouped"){
                    rule.rewards=ParseLottery((*row)["rewards"]);
                    if(!rule.rewards.enabled||rule.rewards.failure||(*row)["outputs"])throw std::runtime_error("Grouped rewards must be enabled, use the recipe failure chance and have no direct outputs.");
                    parsed.rules.push_back(std::move(rule));continue;
                }
                if((*row)["rewards"])throw std::runtime_error("Grouped rewards require grouped selection.");
                const auto* outputs=(*row)["outputs"].as_array();
                if(!outputs||outputs->empty()||outputs->size()>32)throw std::runtime_error("A scrap rule needs 1..32 outputs.");
                for(const auto& o:*outputs) {
                    const auto* table=o.as_table();if(!table)throw std::runtime_error("A scrap output must be a table.");
                    for(const auto& [key,value]:*table) { (void)value;
                        if(key!="code"&&key!="quality"&&key!="quantity_min"&&key!="quantity_max"&&key!="chance_percent"&&key!="weight"&&key!="item_level"&&key!="record_id"&&key!="record_key")
                            throw std::runtime_error("Unknown scrap output field: "+std::string(key.str()));
                    }
                    Output output;const auto code=(*table)["code"].value<std::string>();
                    if(!code||!PackItemCode(*code,output.code))throw std::runtime_error("Scrap outputs need an existing 1..4 character item code.");
                    output.quality=integer(*table,"quality",2,1,8);output.minimum=integer(*table,"quantity_min",1,1,64);
                    if(output.quality==8)throw std::runtime_error("Crafted rewards require a crafting recipe; direct item creation cannot provide its fixed properties.");
                    output.maximum=integer(*table,"quantity_max",output.minimum,output.minimum,64);
                    output.chance=chance(*table,"chance_percent",10000);output.weight=integer(*table,"weight",1,1,1000000);
                    output.level=integer(*table,"item_level",1,1,99);
                    if((*table)["record_id"]||(*table)["record_key"]){
                        output.record=integer(*table,"record_id",RandomRecord,0,100000);output.key=(*table)["record_key"].value_or(std::string{});
                        if((output.quality!=5&&output.quality!=7)||output.record==RandomRecord||output.key.empty()||output.key.size()>256)throw std::runtime_error("Choose a complete exact unique/set reward identity.");
                    }
                    rule.outputs.push_back(output);
                }
                unsigned maximum=0;
                if(rule.weighted)for(const auto& o:rule.outputs)maximum=std::max(maximum,o.maximum*rule.rolls);
                else for(const auto& o:rule.outputs)maximum+=o.maximum;
                if(maximum>64)throw std::runtime_error("A single item may generate at most 64 scrap outputs.");
                parsed.rules.push_back(std::move(rule));
            }
        }
        parsed.lottery=ParseLottery(node["lottery"]);
        if(parsed.lottery.enabled){Rule rule;rule.id="Lottery preset";rule.qualities={5,7};rule.lottery=true;parsed.rules.push_back(std::move(rule));}
        result=std::move(parsed);error.clear();return true;
    } catch(const std::exception& e) {error=e.what();return false;}
}

inline bool ReadDefinitions(const std::filesystem::path& package,Definitions& result,std::string& error) {
    using Row=std::unordered_map<std::string,std::string>;
    auto read=[&](const char* file,auto callback) {
        std::ifstream input(package/"data/global/excel"/file,std::ios::binary);std::string line;
        if(!std::getline(input,line))throw std::runtime_error(std::string("Missing scrap item table: ")+file);
        if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
        if(!line.empty()&&line.back()=='\r')line.pop_back();auto columns=Cells(line);
        if(std::set<std::string>(columns.begin(),columns.end()).size()!=columns.size()
            ||std::find(columns.begin(),columns.end(),"")!=columns.end())throw std::runtime_error("Ambiguous item-table columns.");
        const auto required=std::string_view(file)=="itemtypes.txt"?std::vector<std::string>{"Code","Equiv1","Equiv2"}:
            std::vector<std::string>{"code","type","type2","quest","invwidth","invheight"};
        for(const auto& key:required)if(std::find(columns.begin(),columns.end(),key)==columns.end())
            throw std::runtime_error(std::string("Missing scrap catalog column: ")+file+"/"+key);
        while(std::getline(input,line)) {
            if(!line.empty()&&line.back()=='\r')line.pop_back();auto values=Cells(line);Row row;
            for(unsigned i=0;i<columns.size();++i)row[columns[i]]=i<values.size()?values[i]:"";
            callback(row);
        }
    };
    try {
        std::unordered_map<std::string,std::array<std::string,2>> parents;
        std::unordered_map<std::string,std::array<bool,3>> qualities;
        read("itemtypes.txt",[&](Row& row){if(!row["Code"].empty()){parents[row["Code"]]={row["Equiv1"],row["Equiv2"]};qualities[row["Code"]]={row["Normal"]=="1",row["Magic"]=="1",row["Rare"]=="1"};}});
        if(!parents.contains("ques"))throw std::runtime_error("ItemTypes must define ques to protect quest items.");
        Definitions items;
        for(const auto* file:{"weapons.txt","armor.txt","misc.txt"})read(file,[&](Row& row) {
            if(row["code"].empty()||row["code"]=="Expansion")return;
            std::uint32_t code{};if(!PackItemCode(row["code"],code))throw std::runtime_error("Invalid item code in scrap catalog.");
            ItemDefinition def;std::vector<std::string> pending{row["type"],row["type2"]};
            for(unsigned i=0;i<pending.size();++i) {
                if(pending[i].empty()||!def.types.insert(pending[i]).second)continue;
                const auto found=parents.find(pending[i]);if(found==parents.end())throw std::runtime_error("Unknown item type in scrap catalog.");
                pending.push_back(found->second[0]);pending.push_back(found->second[1]);
            }
            int quest=0;if(!row["quest"].empty()&&!Number(row["quest"],quest))throw std::runtime_error("Invalid quest-item flag.");
            def.quest=quest>0||def.types.contains("ques");
            const auto flags=qualities.at(row["type"]);def.normalOnly=flags[0];def.magicOnly=flags[1];def.rare=flags[2];def.equipment=std::string_view(file)!="misc.txt";
            int width=1,height=1;
            if(!Number(row["invwidth"],width)||!Number(row["invheight"],height)||width<1||height<1||width>16||height>16)throw std::runtime_error("Invalid item dimensions.");
            def.width=static_cast<unsigned>(width);def.height=static_cast<unsigned>(height);
            if(!items.emplace(code,std::move(def)).second)throw std::runtime_error("Duplicate item code in scrap catalog.");
        });
        if(items.empty())throw std::runtime_error("The scrap item catalog is empty.");
        result=std::move(items);error.clear();return true;
    } catch(const std::exception& e) {error=e.what();return false;}
}
struct NamedRecord {std::string key;std::uint32_t code{};unsigned native{};};
using NamedRecords=std::array<std::unordered_map<unsigned,NamedRecord>,2>;
inline NamedRecords ReadNamedRecords(const std::filesystem::path& package) {
        NamedRecords records;
        for(unsigned kind=0;kind<2;++kind) {
            std::ifstream input(package/"data/global/excel"/(kind?"uniqueitems.txt":"setitems.txt"),std::ios::binary);std::string line;
            if(!std::getline(input,line))throw std::runtime_error("Missing unique/set table for lottery validation.");
            if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            const auto columns=Cells(line);std::set<std::string> seen;
            for(const auto& column:columns)if(column.empty()||!seen.insert(column).second)throw std::runtime_error("Ambiguous unique/set columns.");
            auto column=[&](std::string_view key) {
                const auto found=std::find(columns.begin(),columns.end(),key);
                if(found==columns.end())throw std::runtime_error("Missing lottery record column.");return static_cast<unsigned>(found-columns.begin());
            };
            const auto id=column("*ID"),key=column("index"),code=column(kind?"code":"item"),spawn=column("spawnable"),disabled=column("disabled");
            unsigned native=0;
            while(std::getline(input,line)) {
                if(!line.empty()&&line.back()=='\r')line.pop_back();auto values=Cells(line);values.resize(columns.size());
                if(values[key]=="Expansion")continue;
                const auto compiled=native++; // Blank named rows remain compiled records; *ID is only a comment.
                if(values[id].empty())continue;
                int number=-1;std::uint32_t packed{};
                if(!Number(values[id],number)||number<0||!PackItemCode(values[code],packed))continue;
                if(values[spawn]!="1"||values[disabled]=="1")continue;
                if(!records[kind].emplace(static_cast<unsigned>(number),NamedRecord{values[key],packed,compiled}).second)throw std::runtime_error("Duplicate unique/set record ID.");
            }
        }
        return records;
}
inline bool ValidateLottery(const std::filesystem::path& package,Lottery& lottery,const Definitions& definitions,std::string& error,const NamedRecords* shared=nullptr) {
    if(!lottery.enabled)return true;
    try {
        const auto local=shared?NamedRecords{}:ReadNamedRecords(package);const auto& records=shared?*shared:local;
        for(auto& mode:lottery.modes)for(auto& pool:mode.pools)for(auto& group:pool.groups)for(auto& prize:group.prizes) {
            prize.nativeRecord=RandomRecord;
            if(!definitions.contains(prize.code))throw std::runtime_error("Lottery item code is missing from this mod.");
            if(!QualityAllowed(definitions.at(prize.code),prize.quality))throw std::runtime_error("Lottery quality is not legal for this item type: "+prize.name);
            if(prize.record!=RandomRecord) {
                const auto& table=records[prize.quality==7?1:0];const auto found=table.find(prize.record);
                if(found==table.end()||found->second.key!=prize.key||found->second.code!=prize.code)
                    throw std::runtime_error("Lottery unique/set record does not match this mod: "+prize.name);
                prize.nativeRecord=found->second.native;
            }
        }
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
inline bool ValidateRecipes(const std::filesystem::path& package,Settings& settings,const Definitions& definitions,std::string& error) {
    try {
        const bool needed=settings.lottery.enabled||std::any_of(settings.rules.begin(),settings.rules.end(),[](const auto& rule){return rule.rewards.enabled||!rule.uniques.empty()||!rule.sets.empty()||std::any_of(rule.outputs.begin(),rule.outputs.end(),[](const auto& o){return o.record!=RandomRecord;});});
        if(!needed)return true;
        const auto records=ReadNamedRecords(package);
        if(!ValidateLottery(package,settings.lottery,definitions,error,&records))return false;
        for(auto& rule:settings.rules) {
            if(!ValidateLottery(package,rule.rewards,definitions,error,&records))return false;
            rule.named.clear();
            for(unsigned kind=0;kind<2;++kind){const auto& names=kind?rule.uniques:rule.sets;const auto& variants=kind?rule.uniqueRecords:rule.setRecords;
                for(std::size_t n=0;n<names.size();++n){const auto& key=names[n];bool matched=false;
                    for(const auto& [id,record]:records[kind])if(record.key==key&&(variants.empty()||variants[n]==id)){
                        if(!definitions.contains(record.code))throw std::runtime_error("Named salvage input base is missing: "+key);
                        rule.named.push_back({kind?7u:5u,record.native,record.code});matched=true;
                    }
                    if(!matched)throw std::runtime_error("Named salvage input does not match this mod: "+key);
                }
            }
            for(auto& output:rule.outputs)if(output.record!=RandomRecord) {
                const auto& table=records[output.quality==7?1:0];const auto found=table.find(output.record);
                if(found==table.end()||found->second.key!=output.key||found->second.code!=output.code)throw std::runtime_error("Named salvage reward does not match this mod: "+output.key);
                output.nativeRecord=found->second.native;
            }
        }
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
inline const Rule* Match(const Settings& settings,const Definitions& definitions,std::uint32_t code,unsigned quality,unsigned record=RandomRecord) {
    const auto item=definitions.find(code);if(item==definitions.end()||item->second.quest)return nullptr;
    for(const auto& rule:settings.rules) {
        if(!rule.enabled)continue;
        if(!rule.qualities.empty()&&std::find(rule.qualities.begin(),rule.qualities.end(),quality)==rule.qualities.end())continue;
        if((!rule.uniques.empty()||!rule.sets.empty())&&std::none_of(rule.named.begin(),rule.named.end(),[&](const auto& n){return n.quality==quality&&n.record==record&&n.code==code;}))continue;
        bool matches=rule.codes.empty()&&rule.types.empty();
        matches=matches||std::find(rule.codes.begin(),rule.codes.end(),code)!=rule.codes.end();
        for(const auto& type:rule.types)matches=matches||item->second.types.contains(type);
        if(matches)return &rule;
    }
    return nullptr;
}
template<class Draw> RollResult Roll(const Rule& rule,Draw&& draw) {
    RollResult result;
    result.failed=draw(10000)<rule.failure;if(result.failed)return result;
    auto add=[&](const Output& output) {
        const auto count=output.minimum+static_cast<unsigned>(draw(output.maximum-output.minimum+1));
        for(unsigned i=0;i<count;++i)result.rewards.push_back({output.code,output.quality,output.level,output.nativeRecord});
    };
    if(rule.weighted) {
        unsigned total=0;for(const auto& output:rule.outputs)total+=output.weight;
        for(unsigned i=0;i<rule.rolls;++i) {
            auto value=draw(total);
            for(const auto& output:rule.outputs) {if(value<output.weight){add(output);break;}value-=output.weight;}
        }
    } else for(const auto& output:rule.outputs)if(draw(10000)<output.chance)add(output);
    return result;
}
template<class Draw> RollResult RollRecipe(const Rule& rule,Draw&& draw) {
    if(!rule.rewards.enabled)return Roll(rule,std::forward<Draw>(draw));
    if(draw(10000)<rule.failure){RollResult result;result.failed=true;return result;}
    return RollLottery(rule.rewards,std::forward<Draw>(draw));
}
}
