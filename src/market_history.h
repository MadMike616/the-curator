#pragma once
// Included inside MarketRuntime. History never creates an item for its artwork.
const Market::Listing* HistoryOrigin(const Market::State& state,const Market::TradeRecord& record) {
    const auto at=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& listing){return listing.id==record.origin;});
    return at==state.listings.end()?nullptr:&*at;
}
char HistoryColor(const Items::ItemInfo& item,const Market::Entry* entry=nullptr) {
    if((entry&&entry->kind=="rune")||(categories.contains(item.code)&&categories.at(item.code).rune))return '8';
    if(entry&&entry->kind=="runeword")return '4';
    switch(item.quality){case Items::Quality::Magic:return '3';case Items::Quality::Rare:return '9';case Items::Quality::Set:return '2';
        case Items::Quality::Unique:return '4';case Items::Quality::Crafted:return '8';default:break;}
    return item.socketCount||(item.stateFlags&Items::ItemStateEthereal)?'5':'0';
}
void FillHistoryArt(const Market::State& state,Market::TradeRecord& record,const std::vector<Items::ItemInfo>& world) {
        if(record.color&&!record.icon.empty()&&(!MarketDisplay::JewelSprite(record.icon,record.code)||record.graphic>=0))return;
        const auto* origin=HistoryOrigin(state,record);const auto* entry=origin?Market::FindEntry(catalog,origin->entry):nullptr;
        if(origin){if(record.icon.empty())record.icon=origin->historyIcon;if(!record.color)record.color=origin->historyColor;if(record.graphic<0)record.graphic=origin->historyGraphic;}
        Items::ItemInfo metadata{};metadata.code=record.code;metadata.quality=static_cast<Items::Quality>(record.quality);
        if(origin&&entry)metadata=OfferMetadata(*origin);
        const Items::ItemInfo* live=nullptr;
        if(origin)for(const auto& item:world)if(Fingerprint(item)==origin->item){live=&item;metadata=item;break;}
        if(!record.color){record.color=origin&&Market::RandomJewels(*origin)?'0':HistoryColor(metadata,entry);
            if(live&&items&&items->getItemDetails&&IsRuneword(*live,entry))record.color='4';}
        if(record.icon.empty()){
            const auto artwork=displayItems.find(record.code);const auto icon=entry&&!entry->icon.empty()?entry->icon:artwork!=displayItems.end()?artwork->second.icon:std::string{};
            if(Market::HistoryIcon(icon))record.icon=icon;
        }
        if(record.graphic<0&&live&&MarketDisplay::JewelSprite(record.icon,record.code))record.graphic=Graphic(*live);
        // A sale and its later collection refer to one original. Keep its known
        // appearance after collection consumes that original atomically.
        if(record.graphic<0)for(const auto& prior:state.history)if(prior.origin==record.origin&&prior.owner==record.owner&&prior.graphic>=0&&prior.icon==record.icon){record.graphic=prior.graphic;break;}
}
void CaptureListingArt(const Market::State& state,Market::Listing& listing,const std::vector<Items::ItemInfo>& world) {
    Market::TradeRecord pending;pending.origin=listing.id;pending.owner=listing.owner;pending.code=listing.item.code;pending.quality=listing.item.quality;
    pending.icon=listing.historyIcon;pending.color=listing.historyColor;pending.graphic=listing.historyGraphic;FillHistoryArt(state,pending,world);
    listing.historyIcon=pending.icon;listing.historyColor=pending.color;listing.historyGraphic=pending.graphic;
}
void CaptureHistoryArt(Market::State& state,const std::vector<Items::ItemInfo>& world,const std::string& who) {
    for(auto& listing:state.listings)if(listing.player&&listing.owner==who&&listing.status!="claimed"&&listing.status!="cancelled")CaptureListingArt(state,listing,world);
    for(auto& record:state.history)if(record.owner==who)FillHistoryArt(state,record,world);
}
Row HistoryRow(const Market::TradeRecord& record) {
    Row row;row.id=record.id;row.name=record.name;row.item.code=record.code;row.item.quality=static_cast<Items::Quality>(record.quality);row.bundleCount=record.quantity;
    row.nameColor=record.color?record.color:HistoryColor(row.item);row.icon=record.icon;row.graphic=record.graphic;
    if(row.icon.empty())if(const auto artwork=displayItems.find(record.code);artwork!=displayItems.end())row.icon=artwork->second.icon;
    row.condition=std::string(L(record.event))+" / "+HistoryDate(record.at);row.price=Market::PaymentText(catalog,record.payment);row.status=record.event;
    row.tooltip=row.name+"\n"+MarketDisplay::Tag('0')+row.condition+"\n"+row.price;return row;
}
