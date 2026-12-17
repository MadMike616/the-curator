#pragma once
D2RL::DataTables::Result __cdecl PurchaseRow(const D2RL::PluginContext*,D2RL::DataTables::Bank bank,D2RL::DataTables::TableId table,unsigned index,D2RL::DataTables::RowView* row) noexcept {
    Check(bank==D2RL::DataTables::Bank::Lod&&table==D2RL::DataTables::TableId::Items&&index==100,"purchase validates the exact generated class in its active compiled bank");
    row->row=itemRow.data();row->rowSize=static_cast<unsigned>(itemRow.size());return D2RL::DataTables::Result::Success;
}
void PurchaseCases(void* game) {
    using namespace TownVendor;
    originalPurchaseAllowed=PurchaseAllowed;const auto wasActive=gameActive.exchange(true);
    const auto previousTables=dataTables;D2RL::DataTableService service{};service.getRow=PurchaseRow;dataTables=&service;
    // Matches the active compiled Uber key, organ and token records: marker 0,
    // type 39. Gold is type 4; blank itemtypes rows still consume native IDs.
    itemRow[0x13a]=0;itemRow[0x12e]=39;
    auto stock=generatedStock[0];auto& fixture=generatedUnits.front();
    Check(stock.count==3&&stock.items[0].unit==&fixture,"native generation records the exact returned stock units");
    Check(TownVendorPurchaseAllowed(&fixture,&merchant,game)==1,"declared quest material can be bought from its generating Curator");
    itemRow[0x12e]=0;Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"exception requires either native quest rejection reason");
    itemRow[0x13a]=1;Check(TownVendorPurchaseAllowed(&fixture,&merchant,game)==1,"quest marker can qualify declared stock independently of the Quest type");
    itemRow[0x13a]=0;itemRow[0x12e]=4;Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"Gold type is not mistaken for Quest type");itemRow[0x12e]=39;
    Check(TownVendorPurchaseAllowed(&fixture,&gheed,game)==0,"other NPCs cannot borrow the quest-material exception");
    auto clone=fixture;clone.data=clone.itemData.data();
    Check(TownVendorPurchaseAllowed(&clone,&merchant,game)==0,"matching item ID and class at another pointer are not generated stock");
    ++fixture.head.id;Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"reused native pointer with another item ID is refused");--fixture.head.id;
    ++fixture.head.classId;Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"changed item class is refused");--fixture.head.classId;
    unsigned flags=0x1000;std::memcpy(fixture.itemData.data()+0x18,&flags,4);
    Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"native 0x1000 item prohibition remains enforced");
    flags=0;std::memcpy(fixture.itemData.data()+0x18,&flags,4);
    generatedStock[0].items[0].code=0x20646c67u;
    Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"gold retains native refusal even if configured as stock");generatedStock[0]=stock;
    generation.fetch_add(1);Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"prior game stock authorization cannot survive a generation change");generation.fetch_sub(1);
    auto different=std::array<unsigned char,0x108>{};different[0x106]=2;
    Check(!TownVendorPurchaseAllowed(&fixture,&merchant,different.data()),"different game cannot use the same NPC/item snapshot");
    single=false;Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"multiplayer retains native restrictions");single=true;
    configured=false;Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"disabled plugin retains native restrictions");configured=true;
    purchaseResult=1;Check(TownVendorPurchaseAllowed(&clone,&gheed,game)==1,"native-approved purchases are delegated unchanged");purchaseResult=0;
    ResetGeneratedStock();Check(!TownVendorPurchaseAllowed(&fixture,&merchant,game),"lifecycle cleanup removes generated stock authorizations");generatedStock[0]=stock;
    Check(purchaseDelegations==16,"every purchase check first preserves the native result");gameActive=wasActive;dataTables=previousTables;itemRow[0x13a]=0;itemRow[0x12e]=0;
}

