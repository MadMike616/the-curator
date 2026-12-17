#pragma once
unsigned damagePreviewCalls{};bool damagePreviewFails{};
Items::Result __cdecl DamagePreview(const PluginContext*,const Items::ItemPreviewSpec* spec,char* out,unsigned capacity,unsigned*) noexcept {
    ++damagePreviewCalls;
    Check(spec->flags==0&&spec->quality==Items::Quality::Normal&&spec->qualityRecordId==UINT32_MAX&&spec->runewordRecordId==UINT32_MAX,"exact damage headers use value-only neutral previews");
    Check(!spec->prefixIds[0]&&!spec->suffixIds[0]&&spec->statCount==2&&spec->stats[0].value==237&&spec->stats[1].value==237,"neutral header keeps actual modifier totals while clearing named/affix roll templates");
    if(damagePreviewFails)return Items::Result::Unsupported;
    using namespace TownVendor::MarketDisplay;
    const auto text=Tag('3')+"+237% Enhanced Damage\n"+Tag('0')+"One-Hand Damage: "+Tag('3')+"37 to 74\n"+Tag('0')+"Throw Damage: "+Tag('3')+"60 to 111\n"+Tag('0')+"Francisca";
    if(capacity<=text.size())return Items::Result::BufferTooSmall;std::memcpy(out,text.c_str(),text.size()+1);return Items::Result::Success;
}
inline void DamageCases() {
    using namespace TownVendor::MarketDisplay;
    const auto header=Tag('0')+"Throw Damage: "+Tag('U')+"(60-63)"+Tag('3')+" to "+Tag('U')+"(111-115)"+Tag('3');
    const auto melee=Tag('0')+"One-Hand Damage: "+Tag('U')+"(37-38)"+Tag('3')+" to "+Tag('U')+"(74-77)"+Tag('3');
    const auto named=Tag('4')+"Despicable Behavior (99)\n"+Tag('4')+"Francisca\n"+header+"\n"+melee+"\n"+Tag('3')+"+237% Enhanced Damage";
    const auto exact=Tag('0')+"Francisca\n"+Tag('0')+"Throw Damage: "+Tag('3')+"60 to 111\n"+Tag('0')+"One-Hand Damage: "+Tag('3')+"37 to 74\n"+Tag('3')+"+237% Enhanced Damage";
    const auto corrected=ExactDamageHeader(named,exact);
    Check(HasRangedDamageHeader(named)&&!HasRangedDamageHeader(corrected),"value tooltip replaces both roll intervals in throw and melee damage headers");
    Check(Plain(corrected).find("Throw Damage: 60 to 111")!=std::string::npos&&Plain(corrected).find("One-Hand Damage: 37 to 74")!=std::string::npos,"exact minimum and maximum damage are retained, not collapsed to one number");
    Check(Name(corrected)=="Despicable Behavior"&&corrected.find("+237% Enhanced Damage")!=std::string::npos,"header repair preserves the unique name and actual modifier lines");
    const auto rangedModifier=Tag('3')+"Adds "+Tag('U')+"(1-5)"+Tag('3')+" to "+Tag('U')+"(10-20)"+Tag('3')+" Fire Damage";
    Check(ExactDamageHeader(rangedModifier,Tag('3')+"Adds 3 to 15 Fire Damage")==rangedModifier,"modifier ranges are outside the header-only correction");
    Check(ExactDamageHeader(named,Tag('0')+"Wrong label: 60 to 111")==named,"unmatched localized headers retain native output rather than inventing a damage value");
    const auto german=Tag('0')+"Wurfschaden: "+Tag('U')+"(60-63)"+Tag('3')+" bis "+Tag('U')+"(111-115)"+Tag('3');
    Check(Plain(ExactDamageHeader(german,Tag('0')+"Wurfschaden: "+Tag('3')+"60 bis 111"))=="Wurfschaden: 60 bis 111","localized header matching does not depend on English labels or separators");
    for(const auto* label:{"Bow damage: ","Crossbow damage: ","Two-Hand Damage: "}) {
        const auto text=Tag('0')+label+Tag('U')+"(10-20)"+Tag('3')+" to "+Tag('U')+"(30-40)"+Tag('3');
        Check(Plain(ExactDamageHeader(text,Tag('0')+label+Tag('3')+"15 to 35"))==std::string(label)+"15 to 35","the same correction covers bows, crossbows and two-hand weapon headers");
    }
    const auto oldItems=R::items;const auto oldDefinitions=R::definitions;ItemService service{};service.getItemPreviewTooltip=DamagePreview;R::items=&service;
    R::Row row;row.item=Item(1,"9ta",Items::ItemContainer::Inventory);row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.code=row.item.code;row.preview.quality=Items::Quality::Unique;row.preview.qualityRecordId=850;row.preview.prefixIds[0]=42;row.preview.suffixIds[0]=43;
    row.previewStats={{17,0,237},{18,0,237}};R::definitions[row.item.code].types.insert("weap");R::damageCache={};damagePreviewCalls=0;
    Check(Plain(R::ExactDamageTooltip(row,named,0))==Plain(corrected)&&damagePreviewCalls==1,"named weapon header uses the SDK's exact-value calculation");
    Check(Plain(R::ExactDamageTooltip(row,named,0))==Plain(corrected)&&damagePreviewCalls==1,"unchanged weapon snapshots reuse the corrected header");
    ++row.preview.itemLevel;R::ExactDamageTooltip(row,named,0);Check(damagePreviewCalls==2,"changed preview identity invalidates the damage cache");
    R::damageCache={};damagePreviewFails=true;Check(R::ExactDamageTooltip(row,named,0)==named,"an unavailable neutral preview preserves native output safely");damagePreviewFails=false;
    R::items=oldItems;R::definitions=oldDefinitions;R::damageCache={};
}
