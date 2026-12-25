#pragma once
unsigned layeredPreviewCalls{};bool layeredPreviewFails{};
Items::Result __cdecl LayeredPreview(const PluginContext*,const Items::ItemPreviewSpec* spec,char* out,unsigned capacity,unsigned*) noexcept {
    ++layeredPreviewCalls;
    Check(spec->quality==Items::Quality::Normal&&!spec->flags&&!spec->prefixIds[0]&&!spec->suffixIds[0]
        &&spec->qualityRecordId==UINT32_MAX&&spec->runewordRecordId==UINT32_MAX,"layered correction formats actual stats without applying example affixes");
    if(layeredPreviewFails)return Items::Result::Unsupported;
    std::string text;for(unsigned i=0;i<spec->statCount;++i)if(spec->stats[i].statId==204)
        text=TownVendor::MarketDisplay::Tag('3')+"Level 3 Teleport (17/27 Charges)\n";
    text+=TownVendor::MarketDisplay::Tag('0')+"Defense: 30\nCoronet";
    if(capacity<=text.size())return Items::Result::BufferTooSmall;std::memcpy(out,text.c_str(),text.size()+1);return Items::Result::Success;
}
inline void LayeredCases() {
    using namespace TownVendor::MarketDisplay;
    TownVendor::MarketGeneration::Definitions rules;rules.chargedStat=204;rules.suffixes.resize(1);rules.suffixes[0].charges[54]=1;
    Items::ItemInfo item{};item.quality=Items::Quality::Magic;item.suffixIds[0]=1;
    std::vector<Items::ItemStatValue> real{{204,3459,6929,0}};
    Check(rules.ChargeLayers(item,real),"one real charge layer is valid for one Teleport property source");
    real.push_back({204,3476,17929,0});Check(!rules.ChargeLayers(item,real),"an extra physical Teleport charge roll is rejected even if affix slots look legal");
    rules.suffixes[0].charges[54]=2;Check(rules.ChargeLayers(item,real),"two declared physical charge sources may retain their distinct rolls");
    rules.suffixes[0].charges[54]=1;real.back().listFlags=0x2000;Check(rules.ChargeLayers(item,real),"conditional set bonus statlists cannot count as extra base-item charge rolls");
    const auto base=Tag('0')+"Coronet\n"+Tag('0')+"Defense: 30";
    const auto exact=Tag('3')+"Level 3 Teleport (17/27 Charges)";
    const auto named=Tag('3')+"Coronet of Teleportation\n"+Tag('0')+"Required Level: 39\n"+Tag('3')+"Level 20 Teleport (9/70 Charges)\n"+exact;
    const auto expected=Tag('3')+"Coronet of Teleportation\n"+Tag('0')+"Required Level: 39\n"+exact;
    Check(LayeredValues(named,base+"\n"+exact,base)==expected,"preview example and actual charge layers collapse to the one real native charge roll");
    const auto french=Tag('3')+"Niveau 3 Téléportation (17/27 charges)";
    Check(LayeredValues(Tag('3')+"Niveau 20 Téléportation (9/70 charges)\n"+french,base+"\n"+french,base)==french,"skill-layer correction uses native localized text rather than English spell names");
    Check(LayeredValues(named,base+"\n"+exact+"\n"+Tag('3')+"Level 5 Teleport (8/20 Charges)",base).find("Level 5 Teleport")!=std::string::npos,"two real charge layers remain distinct instead of discarding legitimate modifiers");
    Check(LayeredKey(Tag('3')+"+# to skills")==LayeredKey(Tag('3')+"+(1-3) to skills"),"range notation maps to the same localized skill modifier family");
    const auto oldItems=R::items;const auto oldStats=R::layeredStats;ItemService service{};service.getItemPreviewTooltip=LayeredPreview;R::items=&service;R::layeredStats={204};R::layeredCache={};layeredPreviewCalls=0;
    R::Row row;row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.quality=Items::Quality::Magic;row.preview.suffixIds[0]=533;row.previewStats={{204,3459,6929}};
    Check(Plain(R::LayeredTooltip(row,named,0))==Plain(expected)&&layeredPreviewCalls==2,"production tooltip correction removes the extra Teleport charge line");
    Check(Plain(R::LayeredTooltip(row,named,0))==Plain(expected)&&layeredPreviewCalls==2,"unchanged layered snapshots reuse the correction");
    ++row.preview.itemLevel;layeredPreviewFails=true;Check(R::LayeredTooltip(row,named,0).empty(),"unverifiable synthetic skill tooltips stay hidden instead of showing invented modifiers");layeredPreviewFails=false;
    R::layeredStats.clear();const auto calls=layeredPreviewCalls;Check(R::LayeredTooltip(row,named,0)==named&&calls==layeredPreviewCalls,"ordinary unlayered previews retain their existing tooltip path");
    R::items=oldItems;R::layeredStats=oldStats;R::layeredCache={};
}
