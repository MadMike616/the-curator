#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#pragma warning(push,0)
#include "../third_party/toml.hpp"
#pragma warning(pop)

namespace TownVendor {
inline constexpr unsigned MaxStockEntries=128;
struct StockEntry {std::uint32_t code{};unsigned quantity{1};unsigned category{};int quality{2};};
struct StockSettings {
    bool enabled{true};
    int alternateGoldPrice{}; // Zero preserves native pricing.
    bool hasShop{true},hasSalvage{true},hasMarket{};
    std::vector<std::string> categories{"Runes/Gems","Gear","Misc"};
    std::vector<StockEntry> entries,alternateEntries;
    const std::vector<StockEntry>& Stock(unsigned profile) const noexcept {return profile?alternateEntries:entries;}
};
inline unsigned CategoryPage(unsigned category,unsigned count) noexcept {
    return count==3&&category==2?3:category;
}
inline bool PackItemCode(std::string_view code,std::uint32_t& result) noexcept {
    if(code.empty()||code.size()>4)return false;
    result=0x20202020;
    for(unsigned i=0;i<code.size();++i) {
        const auto c=static_cast<unsigned char>(code[i]);
        if(c<0x21||c>0x7e)return false;
        result=(result&~(0xffu<<(8*i)))|(std::uint32_t(c)<<(8*i));
    }
    return true;
}
inline bool ParseStockSettings(std::string_view text,StockSettings& output,std::string& error) {
    try {
        const auto document=toml::parse(text);
        StockSettings settings;
        if(const auto feature=document["features"];feature) {
            if(!feature.is_table()){error="[features] must be a table.";return false;}
            for(const auto& [key,value]:*feature.as_table()) {
                (void)value;if(key!="shop"&&key!="salvage"&&key!="market"){error="Unknown feature choice.";return false;}
            }
        }
        for(const auto& option:std::array<std::pair<const char*,bool*>,3>{{{"shop",&settings.hasShop},{"salvage",&settings.hasSalvage},{"market",&settings.hasMarket}}}) {
            if(const auto feature=document["features"][option.first];feature) {
                if(!feature.is_boolean()){error="Feature choices must be boolean.";return false;}*option.second=*feature.value<bool>();
            }
        }
        if(const auto enabled=document["town-vendor"]["enabled"];enabled) {
            const auto value=enabled.value<bool>();
            if(!enabled.is_boolean()||!value) {error="[town-vendor].enabled must be true or false.";return false;}
            settings.enabled=*value;
        }
        if(const auto price=document["town-vendor"]["alternate_gold_price"];price) {
            const auto value=price.value<std::int64_t>();
            if(!price.is_integer()||!value||*value<0||*value>2000000000) {error="Alternate gold price must be an integer from 0 to 2000000000 (0 uses native prices).";return false;}
            settings.alternateGoldPrice=static_cast<int>(*value);
        }
        if(const auto exclude=document["iht"]["exclude"];exclude&&!exclude.is_boolean()) {
            error="[iht].exclude must be true or false.";return false;
        }
        if(const auto categories=document["town-vendor"]["categories"];categories) {
            const auto* values=categories.as_array();
            if(!values||values->empty()||values->size()>4) {error="Define one to four category names.";return false;}
            settings.categories.clear();
            for(const auto& node:*values) {
                const auto name=node.value<std::string>();
                if(!name||name->empty()||name->size()>32||name->find_first_not_of(" \t\r\n")==std::string::npos
                    ||std::find(settings.categories.begin(),settings.categories.end(),*name)!=settings.categories.end()) {
                    error="Category names must be distinct, nonempty strings of at most 32 UTF-8 bytes.";return false;
                }
                settings.categories.push_back(*name);
            }
        }
        for(unsigned profile=0;profile<2u;++profile) {
          if(const auto stock=document[profile?"alternate-stock":"stock"];stock) {
            const auto* values=stock.as_array();
            if(!values||values->size()>MaxStockEntries) {error="stock must be an array of at most 128 item tables.";return false;}
            auto& destination=profile?settings.alternateEntries:settings.entries;
            destination.clear();unsigned total=0;
            for(const auto& node:*values) {
                const auto* row=node.as_table();
                if(!row) {error="Each [[stock]] entry must be an item table.";return false;}
                for(const auto& [key,value]:*row) {
                    (void)value;
                    if(key!="code"&&key!="category"&&key!="quantity"&&key!="quality") {error="Unknown stock setting: "+std::string(key.str());return false;}
                }
                const auto code=(*row)["code"].value<std::string>();
                const auto category=(*row)["category"].value<std::string>();
                const auto quantityNode=(*row)["quantity"];
                const auto quantity=quantityNode?quantityNode.value<std::int64_t>():std::optional<std::int64_t>{1};
                StockEntry entry;
                const auto qualityNode=(*row)["quality"];
                if(qualityNode) {
                    const auto quality=qualityNode.value<std::int64_t>();
                    if(!qualityNode.is_integer()||!quality||(*quality!=2&&*quality!=4&&*quality!=6&&*quality!=7)) {
                        error="Stock quality must be 2 normal, 4 magic, 6 rare or 7 unique.";return false;
                    }
                    entry.quality=static_cast<int>(*quality);
                }
                if(!code||!PackItemCode(*code,entry.code)) {error="Each stock code must contain one to four printable ASCII characters.";return false;}
                if(!category) {error="Each stock entry needs a category name.";return false;}
                const auto found=std::find(settings.categories.begin(),settings.categories.end(),*category);
                if(found==settings.categories.end()) {error="Unknown stock category: "+*category;return false;}
                if((quantityNode&&!quantityNode.is_integer())||!quantity||*quantity<1||*quantity>100||(total+=static_cast<unsigned>(*quantity))>400) {
                    error="Stock quantity must be 1..100 per entry, with at most 400 item copies in total.";return false;
                }
                entry.quantity=static_cast<unsigned>(*quantity);
                entry.category=static_cast<unsigned>(found-settings.categories.begin());
                destination.push_back(entry);
            }
          }
        }
        if(!settings.hasShop){settings.entries.clear();settings.alternateEntries.clear();}
        for(const auto* entries:{&settings.entries,&settings.alternateEntries})for(const auto& entry:*entries)
            if(entry.category>=settings.categories.size()) {error="Custom categories need matching stock entries.";return false;}
        output=std::move(settings);error.clear();return true;
    } catch(const toml::parse_error& exception) {
        error="Invalid TOML: "+std::string(exception.description());return false;
    }
}
}
