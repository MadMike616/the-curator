#pragma once
// Included inside Market after its state/activity types. MIT, MadMike.
inline constexpr std::size_t MaxListingRecords=1024,MaxStateBytes=4*1024*1024;
inline constexpr std::size_t StockRecordBudget=MaxListingRecords-8,StockByteBudget=MaxStateBytes-128*1024;
inline std::string Serialize(const State&);
inline void ExpireOffers(State& state,std::int64_t now) {
    now=std::max(now,state.lastTime);
    for(auto& l:state.listings)if(!l.player&&l.status=="available"&&l.expires<=now)l.status="expired";
}
inline bool Compactable(const Listing& l) {
    if(l.player)return !l.owner.empty()&&(l.status=="claimed"||l.status=="cancelled");
    return (l.status=="expired"&&l.owner.empty())||(l.status=="purchased"&&!l.owner.empty());
}
inline bool Unresolved(const Listing& l) {
    return l.player?(l.status!="claimed"&&l.status!="cancelled"):(l.status!="available"&&l.status!="expired"&&l.status!="purchased");
}
inline bool RequestOwns(const State& state,const Fingerprint& f) {
    for(const auto& r:state.requests)if(r.status=="fulfilling"){
        if(std::any_of(r.inputs.begin(),r.inputs.end(),[&](const auto& i){return i.item==f;})
            ||std::find(r.outputs.begin(),r.outputs.end(),f)!=r.outputs.end())return true;
    }return false;
}
inline bool PendingReference(const State& state,const Listing& candidate,const Fingerprint& f) {
    if(!f.code)return false;
    return RequestOwns(state,f)||std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id!=candidate.id&&Unresolved(l)&&Owns(l,f);});
}
inline bool ProtectedTemporary(const State& state,const Fingerprint& f) {
    if(!f.code)return false;
    return RequestOwns(state,f)||std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){
        return (l.player||!l.owner.empty()||(l.status!="available"&&l.status!="expired"))&&Owns(l,f);
    });
}
inline std::size_t PruneWatchReceipts(State& state) {
    std::set<std::uint64_t> available;for(const auto& l:state.listings)if(l.status=="available"&&!l.player)available.insert(l.id);
    std::size_t removed=0;for(auto& watch:state.watches)for(auto* ids:{&watch.seen,&watch.pending}){
        const auto before=ids->size();std::erase_if(*ids,[&](auto id){return !available.contains(id);});removed+=before-ids->size();
    }return removed;
}
inline std::size_t Compact(State& state,const std::set<std::uint64_t>& verified) {
    const auto before=state.listings.size();
    // A caller's proof can never authorize active or unresolved journal deletion.
    std::set<std::uint64_t> approved;
    for(const auto& l:state.listings)if(Compactable(l)&&verified.contains(l.id)){
        const auto parts=Parts(l);if(std::none_of(parts.begin(),parts.end(),[&](const auto& f){return PendingReference(state,l,f);}))approved.insert(l.id);
    }
    std::erase_if(state.listings,[&](const auto& l){return approved.contains(l.id);});
    PruneWatchReceipts(state);return before-state.listings.size();
}
inline bool StockLimited(const State& state,const Settings& settings) {
    const auto available=static_cast<unsigned>(std::count_if(state.listings.begin(),state.listings.end(),[](const auto& l){return !l.player&&l.status=="available";}));
    return available<settings.listings&&(state.listings.size()>=StockRecordBudget||Serialize(state).size()>=StockByteBudget);
}
