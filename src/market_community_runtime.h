#pragma once
// Included inside MarketRuntime. Old request journals are reconciled read-only.
std::string Substitution(std::string text,std::string_view key,std::string_view value) {
    for(auto at=text.find(key);at!=std::string::npos;at=text.find(key,at+value.size()))text.replace(at,key.size(),value);return text;
}
std::string StatusText(std::string_view key,std::string_view detail={}) {return Substitution(L(key),"{items}",detail);}
Items::ItemInfo OfferMetadata(const Market::Listing& l) {
    Items::ItemInfo item{};const auto* e=Market::FindEntry(catalog,l.entry);if(!e)return item;
    item.code=l.item.code?l.item.code:e->code;item.quality=static_cast<Items::Quality>(l.item.code?l.item.quality:e->quality);
    item.stateFlags=l.itemFlags!=UINT32_MAX?l.itemFlags:Items::ItemStateIdentified|(e->ethereal?Items::ItemStateEthereal:0u);item.socketCount=e->sockets;
    if(l.completed.code){item.code=l.completed.code;item.quality=static_cast<Items::Quality>(l.completed.quality);item.stateFlags=l.completed.flags;item.socketCount=l.completed.sockets;}
    return item;
}
bool WatchMatch(const Market::SavedSearch& w,const Market::Listing& l) {
    if(l.player||l.status!="available")return false;const auto* e=Market::FindEntry(catalog,l.entry);if(!e||!e->offerable)return false;
    auto item=OfferMetadata(l);if(Market::RandomJewels(l)&&(w.quality==4||w.quality==6))item.quality=static_cast<Items::Quality>(w.quality);
    const auto name=Market::RandomJewels(l)?RandomJewelLabel():l.name;const auto condition=l.condition.empty()?Condition(item,e->kind=="runeword"):l.condition;
    const bool runeword=e->kind=="runeword";return MarketSearch::MatchesFilter(categories,static_cast<MarketSearch::Filter>(w.quality),item.code,static_cast<unsigned>(item.quality),runeword)
        &&SearchMatches(MarketSearch::Parse(w.query),name,item,e,condition,runeword,l.bundleCount);
}
void ObserveWatches(Market::State& s,const std::string& who) {
    for(auto& w:s.watches)if(w.owner==who){
        std::erase_if(w.seen,[&](auto id){return std::none_of(s.listings.begin(),s.listings.end(),[&](const auto& l){return l.id==id&&l.status=="available";});});
        std::erase_if(w.pending,[&](auto id){return std::none_of(s.listings.begin(),s.listings.end(),[&](const auto& l){return l.id==id&&WatchMatch(w,l);});});
        for(const auto& l:s.listings)if(WatchMatch(w,l)&&std::find(w.seen.begin(),w.seen.end(),l.id)==w.seen.end()&&std::find(w.pending.begin(),w.pending.end(),l.id)==w.pending.end())w.pending.push_back(l.id);
    }
}
void SaveWatch(Market::State& s,const Job& job) {
    if(job.search.empty()&&!job.quality)throw TradeFailure("NeedSearch");
    if(job.search.size()>256||job.quality>=static_cast<unsigned>(MarketSearch::Filter::Count)||std::any_of(job.search.begin(),job.search.end(),[](char x){return static_cast<unsigned char>(x)<32;}))throw TradeFailure("NeedSearch");
    if(std::any_of(s.watches.begin(),s.watches.end(),[&](const auto& w){return w.owner==job.character&&w.query==job.search&&w.quality==job.quality;}))throw TradeFailure("SearchExists");
    if(s.watches.size()>=128||std::count_if(s.watches.begin(),s.watches.end(),[&](const auto& w){return w.owner==job.character;})>=12)throw TradeFailure("SearchLimit");
    Market::SavedSearch w;w.id=s.nextId++;w.owner=job.character;w.query=job.search;w.quality=job.quality;
    for(const auto& l:s.listings)if(WatchMatch(w,l))w.seen.push_back(l.id);s.watches.push_back(std::move(w));
}
void RequestComplete(Market::BuyingRequest& r,Market::State& state) {
    r.status="completed";r.completed=Market::Now();const auto* e=Market::FindEntry(catalog,r.entry);
    if(e)Market::RecordTrade(state,r.id,"Fulfilled",r.owner,r.name,r.condition,e->code,e->quality,r.quantity,r.reward,r.completed);
}
void RecoverRequests(Market::State& state,const std::vector<Items::ItemInfo>& world,const std::string& who) {
    for(auto& r:state.requests)if(r.status=="fulfilling"&&r.owner==who){
        const auto inputPresent=[&](const auto& input){return std::any_of(world.begin(),world.end(),[&](const auto& item){return item.container==Items::ItemContainer::Inventory&&Fingerprint(item)==input.item;});};
        const auto outputPresent=[&](const auto& output){return std::any_of(world.begin(),world.end(),[&](const auto& item){return item.container==Items::ItemContainer::Inventory&&Fingerprint(item)==output;});};
        if(!r.inputs.empty()&&std::all_of(r.inputs.begin(),r.inputs.end(),inputPresent)&&std::none_of(r.outputs.begin(),r.outputs.end(),outputPresent)){
            r.status="open";r.owner.clear();r.inputs.clear();r.outputs.clear();
        }else if(!r.outputs.empty()&&std::all_of(r.outputs.begin(),r.outputs.end(),outputPresent)&&std::none_of(r.inputs.begin(),r.inputs.end(),inputPresent))RequestComplete(r,state);
    }
}
std::string HistoryDate(std::int64_t at) {
    const std::time_t value=static_cast<std::time_t>(at);std::tm local{};if(localtime_s(&local,&value))return {};std::array<char,32> text{};
    if(!std::strftime(text.data(),text.size(),"%Y-%m-%d %H:%M",&local))return {};return text.data();
}
