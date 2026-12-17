#pragma once
#include "stock_config.h"
#include <limits>
#include <cmath>
#include <stdexcept>
#include <random>

namespace TownVendor::Scrap {
inline constexpr unsigned RandomRecord=std::numeric_limits<unsigned>::max();
struct LotteryPrize {
    std::uint32_t code{};
    unsigned quality{2},level{1},minimum{1},maximum{1},record{RandomRecord},nativeRecord{RandomRecord};
    std::uint64_t weight{1};std::string key,name;
};
struct LotteryGroup {std::string id;std::uint64_t weight{1};std::vector<LotteryPrize> prizes;};
struct LotteryPool {std::string id;std::uint64_t weight{1};std::vector<LotteryGroup> groups;};
struct LotteryMode {std::string id;std::uint64_t weight{1};std::vector<std::uint64_t> counts;std::vector<LotteryPool> pools;};
struct Lottery {bool enabled{};unsigned failure{3000};std::vector<LotteryMode> modes;};
struct Reward {std::uint32_t code{};unsigned quality{},level{},record{RandomRecord};};
struct RollResult {bool failed{};std::vector<Reward> rewards;};

inline std::uint64_t LotteryInteger(const toml::table& table,const char* key,std::uint64_t fallback,std::uint64_t lo,std::uint64_t hi) {
    const auto node=table[key];if(!node)return fallback;const auto value=node.value<std::int64_t>();
    if(!node.is_integer()||!value||*value<0||static_cast<std::uint64_t>(*value)<lo||static_cast<std::uint64_t>(*value)>hi)
        throw std::runtime_error(std::string("Invalid lottery integer: ")+key);
    return static_cast<std::uint64_t>(*value);
}
inline void LotteryFields(const toml::table& table,std::initializer_list<std::string_view> allowed) {
    for(const auto& [key,value]:table) {(void)value;
        if(std::find(allowed.begin(),allowed.end(),key.str())==allowed.end())throw std::runtime_error("Unknown lottery field: "+std::string(key.str()));
    }
}
inline std::string LotteryName(const toml::table& table,const char* key) {
    const auto value=table[key].value<std::string>();
    if(!value||value->empty()||value->size()>256)throw std::runtime_error(std::string("Invalid lottery name: ")+key);
    return *value;
}
inline const toml::array& LotteryArray(const toml::table& table,const char* key,unsigned maximum) {
    const auto* values=table[key].as_array();
    if(!values||values->empty()||values->size()>maximum)throw std::runtime_error(std::string("Invalid lottery array: ")+key);
    return *values;
}
template<class T> inline std::uint64_t LotteryTotal(const std::vector<T>& values) {
    std::uint64_t total=0;
    for(const auto& value:values) {
        if(!value.weight||value.weight>1000000000000ull||total>9000000000000000ull-value.weight)throw std::runtime_error("Lottery weight overflow.");
        total+=value.weight;
    }
    if(!total)throw std::runtime_error("Empty lottery weights.");return total;
}
inline Lottery ParseLottery(const toml::node_view<const toml::node>& node) {
    Lottery lottery;if(!node)return lottery;
    const auto* table=node.as_table();if(!table)throw std::runtime_error("scrap.lottery must be a table.");
    LotteryFields(*table,{"enabled","failure_chance_percent","modes"});
    if(const auto enabled=(*table)["enabled"];enabled&&!enabled.is_boolean())throw std::runtime_error("Lottery enabled must be boolean.");
    lottery.enabled=(*table)["enabled"].value_or(false);
    const auto failure=(*table)["failure_chance_percent"].value<double>();
    if(!failure||!std::isfinite(*failure)||*failure<0||*failure>100)throw std::runtime_error("Invalid lottery failure chance.");
    lottery.failure=static_cast<unsigned>(std::lround(*failure*100));
    unsigned prizeCount=0;
    for(const auto& m:LotteryArray(*table,"modes",8)) {
        const auto* mt=m.as_table();if(!mt)throw std::runtime_error("Invalid lottery mode.");
        LotteryFields(*mt,{"id","weight","count_weights","pools"});LotteryMode mode;mode.id=LotteryName(*mt,"id");mode.weight=LotteryInteger(*mt,"weight",1,1,1000000000000ull);
        unsigned maximumCount=0;std::uint64_t countTotal=0;
        for(const auto& n:LotteryArray(*mt,"count_weights",16)) {
            const auto v=n.value<std::int64_t>();if(!n.is_integer()||!v||*v<0||*v>1000000)throw std::runtime_error("Invalid lottery output-count weight.");
            mode.counts.push_back(static_cast<std::uint64_t>(*v));countTotal+=static_cast<std::uint64_t>(*v);
            if(*v)maximumCount=static_cast<unsigned>(mode.counts.size());
        }
        if(!countTotal)throw std::runtime_error("Lottery output-count weights are empty.");
        unsigned maximumCopies=0;
        for(const auto& p:LotteryArray(*mt,"pools",64)) {
            const auto* pt=p.as_table();if(!pt)throw std::runtime_error("Invalid lottery pool.");
            LotteryFields(*pt,{"id","weight","groups"});LotteryPool pool;pool.id=LotteryName(*pt,"id");pool.weight=LotteryInteger(*pt,"weight",1,1,1000000000000ull);
            for(const auto& g:LotteryArray(*pt,"groups",32)) {
                const auto* gt=g.as_table();if(!gt)throw std::runtime_error("Invalid lottery group.");
                LotteryFields(*gt,{"id","weight","prizes"});LotteryGroup group;group.id=LotteryName(*gt,"id");group.weight=LotteryInteger(*gt,"weight",1,1,1000000000000ull);
                for(const auto& o:LotteryArray(*gt,"prizes",4096)) {
                    if(++prizeCount>8192)throw std::runtime_error("Too many lottery prizes.");
                    const auto* ot=o.as_table();if(!ot)throw std::runtime_error("Invalid lottery prize.");
                    LotteryFields(*ot,{"code","quality","item_level","quantity_min","quantity_max","weight","record_id","record_key","name"});
                    LotteryPrize prize;const auto code=(*ot)["code"].value<std::string>();
                    if(!code||!PackItemCode(*code,prize.code))throw std::runtime_error("Invalid lottery item code.");
                    prize.weight=LotteryInteger(*ot,"weight",1,1,1000000000000ull);
                    prize.quality=static_cast<unsigned>(LotteryInteger(*ot,"quality",2,1,8));
                    if(prize.quality==8)throw std::runtime_error("Crafted rewards require a crafting recipe; direct item creation cannot provide its fixed properties.");
                    prize.level=static_cast<unsigned>(LotteryInteger(*ot,"item_level",1,1,99));
                    prize.minimum=static_cast<unsigned>(LotteryInteger(*ot,"quantity_min",1,1,64));
                    prize.maximum=static_cast<unsigned>(LotteryInteger(*ot,"quantity_max",prize.minimum,prize.minimum,64));
                    if(prize.quality==5||prize.quality==7) {
                        prize.record=static_cast<unsigned>(LotteryInteger(*ot,"record_id",RandomRecord,0,100000));
                        if(prize.record==RandomRecord)throw std::runtime_error("Unique/set lottery prizes need an exact record ID.");
                        prize.key=LotteryName(*ot,"record_key");
                    } else if((*ot)["record_id"]||(*ot)["record_key"])throw std::runtime_error("Only unique/set prizes can select a record.");
                    prize.name=LotteryName(*ot,"name");maximumCopies=std::max(maximumCopies,prize.maximum);group.prizes.push_back(std::move(prize));
                }
                (void)LotteryTotal(group.prizes);pool.groups.push_back(std::move(group));
            }
            (void)LotteryTotal(pool.groups);mode.pools.push_back(std::move(pool));
        }
        if(maximumCount*maximumCopies>64)throw std::runtime_error("Lottery batch exceeds 64 output items.");
        (void)LotteryTotal(mode.pools);lottery.modes.push_back(std::move(mode));
    }
    (void)LotteryTotal(lottery.modes);return lottery;
}
template<class T,class Draw> inline const T& LotteryChoose(const std::vector<T>& values,Draw& draw) {
    auto value=draw(LotteryTotal(values));
    for(const auto& entry:values){if(value<entry.weight)return entry;value-=entry.weight;}
    throw std::runtime_error("Lottery RNG returned an out-of-range value.");
}
template<class Draw> inline RollResult RollLottery(const Lottery& lottery,Draw&& draw) {
    RollResult result;result.failed=draw(10000)<lottery.failure;if(result.failed)return result;
    const auto& mode=LotteryChoose(lottery.modes,draw);std::uint64_t total=0;for(auto w:mode.counts)total+=w;
    auto rolled=draw(total);unsigned count=0;
    for(unsigned i=0;i<mode.counts.size();++i){if(rolled<mode.counts[i]){count=i+1;break;}rolled-=mode.counts[i];}
    if(!count)throw std::runtime_error("Invalid lottery output count.");
    for(unsigned i=0;i<count;++i) {
        const auto& pool=LotteryChoose(mode.pools,draw);const auto& group=LotteryChoose(pool.groups,draw);const auto& prize=LotteryChoose(group.prizes,draw);
        const auto copies=prize.minimum+static_cast<unsigned>(draw(prize.maximum-prize.minimum+1));
        if(prize.record!=RandomRecord&&prize.nativeRecord==RandomRecord)throw std::runtime_error("Lottery record has not been validated against the active tables.");
        for(unsigned n=0;n<copies;++n)result.rewards.push_back({prize.code,prize.quality,prize.level,prize.nativeRecord});
    }
    return result;
}
}
