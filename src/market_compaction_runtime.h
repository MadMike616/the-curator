#pragma once
// Included inside MarketRuntime after recovery and History artwork. MIT, MadMike.
bool CleanupCandidate(const Market::Listing& l,const std::string& who) {
    return Market::Compactable(l)&&((!l.player&&l.status=="expired")||l.owner==who);
}
bool VerifiedForCompaction(const Market::State& state,const Market::Listing& l,const std::vector<Items::ItemInfo>& world,const std::string& who) {
    if(!CleanupCandidate(l,who))return false;
    if(l.status!="expired"&&!l.item.code)return false;
    for(const auto& part:Market::Parts(l))if(part.code){
        if(Market::PendingReference(state,l,part))return false;
        for(const auto& item:world)if(Fingerprint(item)==part){
            // An expired NPC item outside stock is unexpected and needs review.
            if(!l.player&&l.status=="expired")return false;
            if(item.container==Items::ItemContainer::CustomPage&&(item.inventoryPage==stockIndex||item.inventoryPage==escrowIndex))return false;
        }
    }return true;
}
std::size_t CompactMarketState(PlayerHandle player,Market::State& state,const std::string& who,std::vector<Items::ItemInfo>& world,bool stockCleared=false) {
    if(!std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){return CleanupCandidate(l,who);})){Market::PruneWatchReceipts(state);return 0;}
    if(!player||who.empty())throw std::runtime_error("Market cleanup could not verify the current character.");
    EnsurePages(player,generation.load());
    if(stockIndex<6||escrowIndex<6||stockIndex==escrowIndex||pageGame.load()!=generation.load())throw std::runtime_error("Market cleanup page ownership could not be verified.");
    if(stockFault.load()||(!stockCleared&&!ClearTemporaryStock(player,state)))throw std::runtime_error("Market cleanup retained its records because stock cleanup failed.");
    world=ReadItems(player,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::Equipment)|Items::ContainerBit(Items::ItemContainer::CustomPage));
    CaptureHistoryArt(state,world,who);
    std::set<std::uint64_t> verified;for(const auto& l:state.listings)if(VerifiedForCompaction(state,l,world,who))verified.insert(l.id);
    return Market::Compact(state,verified);
}
