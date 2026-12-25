#pragma once
#include "market_generation.h"
namespace TownVendor::MarketJewelPacks {
inline void Add(Market::Catalog& economy,const MarketGeneration::Definitions& rules) {
    std::uint32_t jewel{};PackItemCode("jew",jewel);
    std::vector<unsigned> prefixes,suffixes;std::vector<double> prices;
    for(const auto& e:economy.entries)if(e.code==jewel&&e.quality==4&&e.offerable&&!e.bundleOnly&&!e.ethereal&&!e.sockets
        &&e.prefixes.size()+e.suffixes.size()==1&&rules.Offer(e)) {
        double high=0;for(const auto& b:e.bands)high=std::max(high,b.high);if(high>.08)continue;
        prices.push_back(Market::Price(e,.5));
    }
    for(unsigned side=0;side<2;++side){const auto& rows=side?rules.suffixes:rules.prefixes;auto& ids=side?suffixes:prefixes;
        for(unsigned i=0;i<rows.size()&&ids.size()<24;++i)if(rows[i].junkJewel){Market::Entry e;e.code=jewel;e.quality=4;e.level=99;
            const auto id=i+1+(side?0:static_cast<unsigned>(rules.suffixes.size()));(side?e.suffixes:e.prefixes).push_back(id);
            if(rules.Offer(e))ids.push_back(id);}}
    if(prefixes.empty()||suffixes.empty())return;
    if(prices.empty()){double smallest=1;for(const auto& currency:economy.currencies)smallest=std::min(smallest,currency.value);prices.push_back(smallest*2);}
    std::sort(prices.begin(),prices.end());const auto unit=std::clamp(prices[prices.size()/2],.005,.05);
    auto add=[&](unsigned quality,const std::vector<unsigned>& pre,const std::vector<unsigned>& suf,bool legacy=false){Market::Entry e;
        e.code=jewel;e.quality=quality;e.kind=quality==6?"rare_pattern":"magic_pattern";e.level=99;e.name="Random Jewels";
        e.id="bundle:jewel:"+std::to_string(quality);for(auto id:pre)e.id+=":p"+std::to_string(id);for(auto id:suf)e.id+=":s"+std::to_string(id);
        e.prefixes=pre;e.suffixes=suf;e.bands={{.5,unit,unit}};e.automaticQuote=false;e.bundleOnly=e.junkJewel=true;
        double chance=1;for(unsigned side=0;side<2;++side)for(auto id:side?suf:pre){const auto offset=side?0u:static_cast<unsigned>(rules.suffixes.size());
            const auto& affix=(side?rules.suffixes:rules.prefixes)[id-offset-1];chance*=affix.junkChance;
            for(const auto& [stat,range]:affix.junkStats){auto [at,inserted]=e.junkRollBounds.try_emplace(stat,std::pair<std::int64_t,std::int64_t>{0,range.cap});
                at->second.first+=range.low;if(!inserted)at->second.second=std::min(at->second.second,range.cap);}}
        if(chance<.08||std::any_of(e.junkRollBounds.begin(),e.junkRollBounds.end(),[](const auto& bound){return bound.second.first>bound.second.second;}))return;
        // Keep old six-affix IDs as non-offerable tombstones so saved pack
        // histories can still be parsed and their known stock reclaimed.
        e.offerable=!legacy;
        if((legacy||rules.Offer(e))&&!Market::FindEntry(economy,e.id))economy.entries.push_back(std::move(e));};
    unsigned made=0;for(auto p:prefixes){for(auto s:suffixes){const auto before=economy.entries.size();add(4,{p},{s});made+=economy.entries.size()!=before;if(made>=64)break;}if(made>=64)break;}
    auto triples=[&](const std::vector<unsigned>& ids,bool prefix){std::vector<std::vector<unsigned>> result;
        const auto offset=prefix?static_cast<unsigned>(rules.suffixes.size()):0u;const auto& rows=prefix?rules.prefixes:rules.suffixes;
        for(std::size_t a=0;a<ids.size();++a)for(std::size_t b=a+1;b<ids.size();++b)for(std::size_t c=b+1;c<ids.size();++c)
            if(rows[ids[a]-offset-1].group!=rows[ids[b]-offset-1].group&&rows[ids[a]-offset-1].group!=rows[ids[c]-offset-1].group
                &&rows[ids[b]-offset-1].group!=rows[ids[c]-offset-1].group){result.push_back({ids[a],ids[b],ids[c]});if(result.size()>=128)return result;}return result;};
    const auto pre=triples(prefixes,true),suf=triples(suffixes,false);made=0;
    for(const auto& p:pre){for(const auto& s:suf){const auto before=economy.entries.size();add(6,p,s,true);made+=economy.entries.size()!=before;if(made>=64)break;}if(made>=64)break;}
    const auto pairs=[](const std::vector<unsigned>& ids){std::vector<std::vector<unsigned>> result;
        for(std::size_t a=0;a<ids.size();++a)for(std::size_t b=a+1;b<ids.size();++b)result.push_back({ids[a],ids[b]});return result;};
    const auto pp=pairs(prefixes),ss=pairs(suffixes);made=0;
    const auto offer=[&](const auto& p,const auto& s){if(made>=64)return;const auto before=economy.entries.size();add(6,p,s);made+=economy.entries.size()!=before;};
    for(const auto& p:pp){for(const auto& s:ss)offer(p,s);if(made>=64)break;}
    if(made<64)for(const auto& p:pre){for(auto s:suffixes)offer(p,std::vector<unsigned>{s});if(made>=64)break;}
    if(made<64)for(auto p:prefixes){for(const auto& s:suf)offer(std::vector<unsigned>{p},s);if(made>=64)break;}
}
inline bool ExactAffixes(const Market::Entry& e,const D2RL::Items::ItemInfo& item) {
    if(!e.junkJewel)return true;
    for(auto id:item.prefixIds)if(id&&std::find(e.prefixes.begin(),e.prefixes.end(),id)==e.prefixes.end())return false;
    for(auto id:item.suffixIds)if(id&&std::find(e.suffixes.begin(),e.suffixes.end(),id)==e.suffixes.end())return false;
    return true; // Required affixes and groups are also verified by generationRules.Actual.
}
inline bool WorthlessRolls(const Market::Entry& e,std::span<const D2RL::Items::ItemStatValue> values) {
    for(const auto& [id,bound]:e.junkRollBounds){std::int64_t actual=0;
        for(const auto& v:values)if(v.statId==id&&v.layer==0&&!(v.listFlags&0x2000u))actual+=v.value;
        if(actual<bound.first||actual>bound.second)return false;}
    return true;
}
inline const Market::Entry* Member(const Market::Catalog& economy,const Market::Listing& lot,unsigned index) {
    if(index>=lot.bundleCount)return nullptr;
    if(Market::RandomJewels(lot)){
        if(lot.bundleEntries.size()!=lot.bundleCount)return nullptr;
        const auto* entry=Market::FindEntry(economy,lot.bundleEntries[index]);return entry&&entry->junkJewel?entry:nullptr;
    }
    return Market::FindEntry(economy,lot.entry);
}
}
