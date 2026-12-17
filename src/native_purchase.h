#pragma once
// Only exact units generated into this Curator's current native stock can
// bypass the native quest-item purchase restriction. Nothing is changed on
// the item or in the active game tables.
using PurchaseAllowedFn=int(__fastcall*)(void*) noexcept;
PurchaseAllowedFn originalPurchaseAllowed{};
struct GeneratedStockItem {void* unit{};Head head{};std::uint32_t code{};};
struct GeneratedStock {
    void* game{};void* npc{};unsigned npcId{},bank{};
    std::uint64_t generation{};unsigned count{};
    std::array<GeneratedStockItem,400> items{};
};
std::mutex generatedStockMutex;
std::array<GeneratedStock,5> generatedStock;
void ResetGeneratedStock() noexcept {
    std::lock_guard lock(generatedStockMutex);for(auto& stock:generatedStock)stock={};
}
extern "C" void TownVendorPurchaseBridge();
extern "C" int TownVendorPurchaseAllowed(void* item,void* npc,void* game) noexcept {
    if(!originalPurchaseAllowed)return 0;
    const auto normal=originalPurchaseAllowed(item);if(normal)return normal;
    Head head{},vendor{};unsigned char bank{};void* data{};unsigned flags{};
    if(!gameActive.load()||!game||!Read(game,0x106,bank)||!Enabled(bank)
        ||!Read(npc,0,vendor)||vendor.type!=1||!Read(item,0,head)||head.type!=4
        ||!Read(item,0x10,data)||!Read(data,0x18,flags)||(flags&0x1000))return 0;
    const auto town=MerchantTown(vendor.classId);if(town>=generatedStock.size())return 0;
    std::lock_guard lock(generatedStockMutex);const auto& stock=generatedStock[town];
    if(stock.game!=game||stock.npc!=npc||stock.npcId!=vendor.id||stock.bank!=bank
        ||stock.generation!=generation.load())return 0;
    for(unsigned i=0;i<stock.count;++i){const auto& known=stock.items[i];
        if(known.unit==item&&known.head.id==head.id&&known.head.classId==head.classId&&known.code!=0x20646c67u) {
            D2RL::DataTables::RowView row{};row.structSize=D2RL::DataTables::RowViewSize;
            if(!dataTables||!dataTables->getRow||dataTables->getRow(owner,static_cast<D2RL::DataTables::Bank>(bank),
                D2RL::DataTables::TableId::Items,head.classId,&row)!=D2RL::DataTables::Result::Success||row.rowSize!=0x1c0)return 0;
            unsigned char quest{};unsigned short type{};
            // The native predicate rejects either the quest marker OR the
            // Quest item type (39). Uber materials use type 39 with marker 0.
            return Read(row.row,0x13a,quest)&&Read(row.row,0x12e,type)&&(quest>=1||type==0x27);
        }
    }
    return 0;
}
