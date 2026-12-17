#pragma once
inline void TraitCases(const std::filesystem::path& package) {
    namespace T=TownVendor::MarketTraits;using Q=Items::Quality;
    TownVendor::Scrap::Definitions items;std::string error;Check(TownVendor::Scrap::ReadDefinitions(package,items,error),"badge/eligibility definitions use the actual item type ancestry");
    auto defs=T::Read(package,items);Check(defs.sunderStats.size()==6&&defs.sunderUnique.size()==18,"all six immunity-breaking stats and eighteen active Sunder variants are excluded");
    const auto uniques=TownVendor::MarketDisplay::ReadDisplayTable(package/"data/global/excel/uniqueitems.txt");unsigned nativeRecord=0,seen=0;
    for(const auto& row:uniques){if(row.at("index")=="Expansion")continue;
        auto item=Item(1,"cm3",Items::ItemContainer::Inventory);item.quality=Q::Unique;item.qualityRecordId=static_cast<int>(nativeRecord);
        if(defs.sunderUnique.contains(nativeRecord)){Check(defs.Sunder(item),"table properties exclude named and Latent Sunder variants without depending on localized names");++seen;}
        if(row.at("index")=="Gheed's Fortune")Check(!defs.Sunder(item),"ordinary Gheed's Fortune remains eligible");++nativeRecord;
    }Check(seen==18,"compiled unique nativeRecord positions retain all Sunder exclusions");
    auto charm=Item(1,"cm3",Items::ItemContainer::Inventory);charm.quality=Q::Magic;charm.stateFlags=Items::ItemStateIdentified;
    std::array<Items::ItemStatValue,1> immunity{{{*defs.sunderStats.begin(),0,1,0}}};
    Check(defs.Sunder(charm,immunity),"a custom magic Sunder charm is blocked by its actual stat");immunity[0].value=0;
    Check(!defs.Sunder(charm,immunity),"a zero immunity stat does not exclude an ordinary charm");
    auto weapon=Item(2,"axe",Items::ItemContainer::Inventory);immunity[0].value=1;
    Check(!defs.Sunder(weapon,immunity),"Sunder Charm restriction does not exclude equippable weapons carrying a custom immunity property");
    // Test actual endpoint matching independently of price criteria and averages.
    T::Definitions sample;sample.bases[charm.code]={};sample.suffixCount=1;sample.prefix.resize(1);sample.suffix.resize(1);
    sample.prefix[0].stats={{17,{15,true}},{21,{20,true}}};charm.prefixIds[0]=2;
    std::array<Items::ItemStatValue,3> values{{{17,0,5,0},{17,0,10,0},{21,0,20,0}}};
    Check(sample.Perfect(charm,-1,values),"perfect badge sums repeated raw stat entries and requires every variable endpoint");
    values[2].value=19;std::array<Items::ItemStatValue,4> bonusValues{{values[0],values[1],values[2],{21,0,1,0x2040}}};
    Check(!sample.Perfect(charm,-1,bonusValues),"conditional set bonuses cannot compensate for a nonmax item roll");values[2].value=20;
    values[2].value=19;Check(!sample.Perfect(charm,-1,values),"one nonmax modifier prevents a perfect badge even if another is maximum");values[2].value=21;
    Check(!sample.Perfect(charm,-1,values),"out-of-range values are not clamped into a perfect badge");values[2].value=20;values[2].layer=1;
    Check(!sample.Perfect(charm,-1,values),"an unrelated encoded layer cannot certify a plain modifier");values[2].layer=0;
    sample.prefix[0].complete=false;Check(!sample.Perfect(charm,-1,values),"an unsupported variable property prevents an incomplete perfect claim");sample.prefix[0].complete=true;
    sample.prefix[0].unknown.insert(17);Check(!sample.Perfect(charm,-1,values),"an unknown overlapping fixed contribution cannot produce a perfect badge");sample.prefix[0].unknown.clear();
    charm.stateFlags=0;Check(!sample.Perfect(charm,-1,values),"unidentified items cannot advertise perfect rolls");charm.stateFlags=Items::ItemStateIdentified;
    charm.socketedItemCount=1;Check(!sample.Perfect(charm,-1,values),"unverified socket fillers cannot inflate a perfect badge");charm.socketedItemCount=0;
    sample.bases[charm.code].inherent=true;Check(!sample.Perfect(charm,-1,values),"unresolved automods/staffmods cannot certify a complete perfect roll");sample.bases[charm.code].inherent=false;
    charm.quality=Q::Crafted;Check(!sample.Perfect(charm,-1,values),"unmodeled crafted bonuses cannot receive a perfect badge");
    auto superior=Item(3,"axe",Items::ItemContainer::Inventory);superior.quality=Q::Superior;superior.stateFlags=Items::ItemStateIdentified;
    T::Base b;b.superiorStats={17,18,75};T::Profile ed;ed.stats={{17,{15,true}},{18,{15,true}}};b.superior={ed};sample.bases[superior.code]=b;
    std::array<Items::ItemStatValue,3> superiorValues{{{17,0,15,0},{18,0,15,0},{75,0,0,0}}};
    Check(sample.Perfect(superior,-1,superiorValues),"max ED-only Superior items have perfect modifier rolls");superiorValues[2].value=12;
    Check(!sample.Perfect(superior,-1,superiorValues),"a nonmax durability roll is not mistaken for an ED-only Superior item");
    ed.stats[75]={15,true};sample.bases[superior.code].superior.push_back(ed);superiorValues[2].value=15;
    Check(sample.Perfect(superior,-1,superiorValues),"combined Superior bonuses must all be maximum");
    auto completed=Item(8,"axe",Items::ItemContainer::Inventory);completed.stateFlags=Items::ItemStateIdentified;completed.socketedItemCount=2;
    T::Definitions completedDefs;completedDefs.bases[completed.code]={};T::Profile rolled;rolled.stats[17]={15,true};completedDefs.runeword={rolled};
    const auto firstRune=Item(9,"r01",Items::ItemContainer::Inventory).code,secondRune=Item(10,"r02",Items::ItemContainer::Inventory).code;
    completedDefs.runes[0]={firstRune,secondRune};completedDefs.gems[firstRune][0].stats[17]={5,false};completedDefs.gems[secondRune]={};
    std::array<Items::ItemStatValue,1> completedValues{{{17,0,20,0}}};
    Check(completedDefs.Perfect(completed,0,completedValues),"completed max rolls account for fixed rune contributions to the same stat");completedValues[0].value=15;
    Check(!completedDefs.Perfect(completed,0,completedValues),"a runeword roll below maximum cannot pass by ignoring its rune contribution");completedValues[0].value=20;completed.socketedItemCount=1;
    Check(!completedDefs.Perfect(completed,0,completedValues),"an incomplete runeword socket tree cannot receive a perfect badge");
    completed.socketedItemCount=0;completed.quality=Q::Unique;completed.qualityRecordId=0;rolled.stats[17].variable=false;completedDefs.unique={rolled};completedValues[0].value=15;
    Check(!completedDefs.Perfect(completed,-1,completedValues),"a fixed-only item does not pretend to have rolled perfect modifiers");
    // Use real active rows, not just a synthetic profile, for normal max-roll items.
    unsigned certified=0;nativeRecord=0;
    for(const auto& row:uniques){if(row.at("index")=="Expansion")continue;
        const auto at=nativeRecord++;if(at>=defs.unique.size())continue;const auto& p=defs.unique[at];if(!p.complete)continue;
        auto item=Item(4,"rin",Items::ItemContainer::Inventory);if(!TownVendor::PackItemCode(row.at("code"),item.code))continue;
        item.quality=Q::Unique;item.qualityRecordId=static_cast<int>(at);item.stateFlags=Items::ItemStateIdentified;
        std::vector<Items::ItemStatValue> maximum;for(const auto& [id,bound]:p.stats)maximum.push_back({id,0,static_cast<int>(bound.best),0});
        if(defs.Perfect(item,-1,maximum)){++certified;for(auto& v:maximum)if(p.stats.at(v.statId).variable){--v.value;Check(!defs.Perfect(item,-1,maximum),"real active unique loses badge when any verified roll drops below maximum");break;}}
    }Check(certified>100,"active table coverage certifies common uniques rather than relying on an economy percentile");
    const auto oldId=TownVendor::stringId;const auto oldText=TownVendor::stringText;TownVendor::stringId=UiStringId;TownVendor::stringText=UiStringText;
    superior.socketCount=4;superior.stateFlags|=Items::ItemStateEthereal;
    Check(R::Condition(superior,true,true)=="Market, Market / Market / Market / 4 Market","row label keeps quality, Runeword, perfect-roll marker, ethereal and sockets in order");
    Check(R::Condition(superior)=="Market / Market / 4 Market","ordinary item condition wording stays unchanged");
    TownVendor::stringId=oldId;TownVendor::stringText=oldText;
    const auto previousTraits=std::move(R::traits);const auto previousPage=R::escrowIndex.load();const auto previousService=R::items;
    R::traits=defs;R::escrowIndex=12;ItemService service{};service.getItemDetails=Details;R::items=&service;
    auto oldSunder=Item(70,"cm3",Items::ItemContainer::CustomPage,12);oldSunder.quality=Q::Unique;oldSunder.qualityRecordId=static_cast<int>(*defs.sunderUnique.begin());
    M::State state;M::Listing legacy;legacy.player=true;legacy.owner="Tester";legacy.item=R::Fingerprint(oldSunder);legacy.fair=5;legacy.saleAt=1;
    for(const auto* status:{"active","listing","sold","claiming"}){legacy.status=status;state.listings.push_back(legacy);}
    const auto fingerprint=state.listings[0].item;R::WithdrawIneligibleSales(state,{oldSunder});
    Check(state.listings[0].status=="expired"&&state.listings[1].status=="expired"&&!state.listings[0].saleAt&&!state.listings[0].fair&&state.listings[0].item==fingerprint,"pending legacy Sunder sales stop with exact escrow identity retained for Return");
    Check(state.listings[2].status=="sold"&&state.listings[3].status=="claiming"&&state.listings[2].saleAt==1,"completed sales and pending claims preserve historical payout recovery");
    R::traits.sunderStats={17};Check(R::Sunder(charm),"Sell eligibility checks actual stats for unmatched custom Sunder charms");
    R::traits=std::move(previousTraits);R::escrowIndex=previousPage;R::items=previousService;
}
