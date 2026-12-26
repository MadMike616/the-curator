#pragma once
unsigned damagePreviewCalls{};bool damagePreviewFails{};
bool damageRenderCtrl{};unsigned damageRenderNeutralCalls{};
bool DamageRenderHeld() noexcept {return damageRenderCtrl;}
Items::Result __cdecl DamageRenderPreview(const PluginContext*,const Items::ItemPreviewSpec* spec,char* out,unsigned capacity,unsigned*) noexcept {
    using namespace TownVendor::MarketDisplay;
    const bool neutral=spec->quality==Items::Quality::Normal;
    if(neutral){++damageRenderNeutralCalls;Check(!spec->flags&&spec->statCount==2&&spec->stats[0].value==237&&spec->stats[1].value==237,"single-endpoint correction requests the actual captured modifier totals without range flags");}
    const auto damage=neutral?Tag('3')+"2 to 57":(spec->flags&Items::ItemPreviewShowStatRanges)?Tag('U')+"(2-3)"+Tag('3')+" to "+Tag('U')+"(56-58)":Tag('3')+"2 to "+Tag('U')+"(56-58)";
    const auto text=Tag('3')+"+237% Enhanced Damage\n"+Tag('0')+"One-Hand Damage: "+damage+"\n"+(neutral?Tag('0')+"Flail":Tag('4')+"Single Endpoint Weapon (99)");
    if(capacity<=text.size())return Items::Result::BufferTooSmall;std::memcpy(out,text.c_str(),text.size()+1);return Items::Result::Success;
}
inline void DamageRenderCases() {
    using namespace TownVendor;using namespace MarketDisplay;
    const auto oldItems=R::items;const auto oldWidgets=widgets;const auto oldPanels=R::panels;const auto oldView=R::view;const auto oldMode=R::mode;
    const auto oldReady=R::ready.load(),oldOpened=R::opened.load(),oldSelection=R::hasSelection,oldRangesFlag=R::tooltipRanges;
    const auto oldRangeHeld=R::rangeHeld;const auto oldDefinitions=R::definitions;const auto oldPreviewCache=R::previewCache,oldDamageCache=R::damageCache;
    const auto oldStringId=stringId;const auto oldStringText=stringText;stringId=UiStringId;stringText=UiStringText;
    WidgetService ui{};ui.findPanel=UiPanel;ui.findWidget=UiFind;ui.setWidgetVisible=UiFlag;ui.setWidgetEnabled=UiFlag;ui.setText=UiText;ui.setTooltipText=UiText;ui.releaseHandle=UiRelease;widgets=&ui;
    PanelService panelService{};panelService.getPanelInfo=UiInfo;R::panels=&panelService;ItemService service{};service.getItemPreviewTooltip=DamageRenderPreview;R::items=&service;
    R::ready=true;R::opened=true;R::hasSelection=false;R::mode=R::Mode::Buy;R::rangeHeld=DamageRenderHeld;
    R::view={};R::view.game=generation.load();R::view.session=R::epoch.load();R::view.mode=R::mode;
    R::Row row;row.id=889;row.item=Item(1,"fla",Items::ItemContainer::CustomPage,11);row.item.handle=0;row.item.quality=Items::Quality::Unique;row.item.stateFlags|=Items::ItemStateIdentified;row.name="Single Endpoint Weapon";row.status="available";
    row.previewValid=true;row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.code=row.item.code;row.preview.quality=Items::Quality::Unique;row.preview.qualityRecordId=850;row.previewStats={{17,0,237},{18,0,237}};
    R::definitions[row.item.code].types.insert("weap");R::view.rows={row};R::previewCache={};R::damageCache={};damageRenderNeutralCalls=0;
    for(bool ctrl:{false,true,false}){damageRenderCtrl=ctrl;R::Render(owner,nullptr);const auto& text=inputText[nameHandles.at("row0")];
        Check(ctrl?HasRangedDamageHeader(text)&&Plain(text).find("(2-3) to (56-58)")!=std::string::npos:!HasRangedDamageHeader(text)&&Plain(text).find("One-Hand Damage: 2 to 57")!=std::string::npos,"actual Buy row rendering shows one-endpoint exact values without Ctrl and native roll intervals only while Ctrl is held");
        Check(Name(text)=="Single Endpoint Weapon"&&text.find("+237% Enhanced Damage")!=std::string::npos,"Ctrl toggling preserves the item's native name and modifier text");
    }
    Check(damageRenderNeutralCalls==1,"Ctrl release reuses the immutable exact-damage result without repeated preview construction");
    R::items=oldItems;widgets=oldWidgets;R::panels=oldPanels;R::view=oldView;R::mode=oldMode;R::ready=oldReady;R::opened=oldOpened;R::hasSelection=oldSelection;R::tooltipRanges=oldRangesFlag;R::rangeHeld=oldRangeHeld;R::definitions=oldDefinitions;R::previewCache=oldPreviewCache;R::damageCache=oldDamageCache;stringId=oldStringId;stringText=oldStringText;
}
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
    const auto singleMaximum=Tag('0')+"One-Hand Damage: "+Tag('3')+"2 to "+Tag('U')+"(56-58)"+Tag('3');
    const auto flailValue=Tag('0')+"One-Hand Damage: "+Tag('3')+"2 to 57";
    Check(HasRangedDamageHeader(singleMaximum)&&ExactDamageHeader(singleMaximum,flailValue)==flailValue,"fixed-minimum and ranged-maximum damage from the reported Flail uses the neutral preview's actual value");
    const auto singleMinimum=Tag('0')+"One-Hand Damage: "+Tag('U')+"(2-4)"+Tag('3')+" to 57";
    Check(HasRangedDamageHeader(singleMinimum)&&ExactDamageHeader(singleMinimum,flailValue)==flailValue,"ranged-minimum and fixed-maximum damage is corrected too");
    const auto singleModifier=Tag('3')+"Adds 2 to "+Tag('U')+"(56-58)"+Tag('3')+" Fire Damage";
    Check(!HasRangedDamageHeader(singleModifier)&&ExactDamageHeader(singleModifier,flailValue)==singleModifier,"a single ranged magic-property endpoint is not mistaken for a base damage header");
    Check(!HasRangedDamageHeader(flailValue)&&ExactDamageHeader(flailValue,singleMaximum)==flailValue,"already exact damage is stable and never replaced with a range");
    Check(ExactDamageHeader(singleMaximum,Tag('0')+"Required Strength: 41")==singleMaximum,"a single ranged endpoint still requires a matching localized exact header");
    const auto oldItems=R::items;const auto oldDefinitions=R::definitions;ItemService service{};service.getItemPreviewTooltip=DamagePreview;R::items=&service;
    R::Row row;row.item=Item(1,"9ta",Items::ItemContainer::Inventory);row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.code=row.item.code;row.preview.quality=Items::Quality::Unique;row.preview.qualityRecordId=850;row.preview.prefixIds[0]=42;row.preview.suffixIds[0]=43;
    row.previewStats={{17,0,237},{18,0,237}};R::definitions[row.item.code].types.insert("weap");R::damageCache={};damagePreviewCalls=0;
    Check(Plain(R::ExactDamageTooltip(row,named,0))==Plain(corrected)&&damagePreviewCalls==1,"named weapon header uses the SDK's exact-value calculation");
    Check(Plain(R::ExactDamageTooltip(row,named,0))==Plain(corrected)&&damagePreviewCalls==1,"unchanged weapon snapshots reuse the corrected header");
    ++row.preview.itemLevel;R::ExactDamageTooltip(row,named,0);Check(damagePreviewCalls==2,"changed preview identity invalidates the damage cache");
    R::damageCache={};damagePreviewFails=true;Check(R::ExactDamageTooltip(row,named,0)==named,"an unavailable neutral preview preserves native output safely");damagePreviewFails=false;
    R::items=oldItems;R::definitions=oldDefinitions;R::damageCache={};
    DamageRenderCases();
}
