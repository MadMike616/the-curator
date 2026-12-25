#pragma once
// Included inside MarketRuntime. Eight immutable visible-offer snapshots avoid
// recreating and destroying the same native items on every five-second poll.
struct OfferSnapshot {std::uint64_t game{},session{};std::string identity;Row row;};
std::array<OfferSnapshot,8> offerSnapshots;
unsigned nextSnapshot{};
std::string SnapshotIdentity(const Market::Listing& listing) {
    Market::State state;state.listings.push_back(listing);return Market::Serialize(state);
}
bool RestoreSnapshot(const Market::Listing& listing,Row& row) {
    const auto identity=SnapshotIdentity(listing);
    for(const auto& saved:offerSnapshots)if(saved.game==generation.load()&&saved.session==epoch.load()&&saved.identity==identity){
        row.item=saved.row.item;row.item.handle=0;row.preview=saved.row.preview;row.previewStats=saved.row.previewStats;
        row.previewValid=saved.row.previewValid;row.maximumQuantity=saved.row.maximumQuantity;row.graphic=saved.row.graphic;return true;
    }
    return false;
}
void SaveSnapshot(const Market::Listing& listing,const Row& row) {
    if(!row.previewValid&&!row.randomJewels)return;
    auto& saved=offerSnapshots[nextSnapshot++%offerSnapshots.size()];
    saved={generation.load(),epoch.load(),SnapshotIdentity(listing),row};saved.row.item.handle=0;
    saved.row.preview.stats=nullptr; // Only the copied vector owns modifier data.
}
