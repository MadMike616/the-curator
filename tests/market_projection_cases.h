#pragma once
std::array<unsigned char,0x1c0> escrowClientUnit{};std::array<unsigned char,0xc0> escrowClientData{};
unsigned mirroredPage{},mirrorCalls{};
void __fastcall MirrorPlacement(unsigned short,unsigned short,unsigned char page,void*,void*) noexcept {mirroredPage=page;++mirrorCalls;}
void* __fastcall EscrowClient(unsigned id,unsigned type) noexcept {return id==300&&type==4?escrowClientUnit.data():nullptr;}
inline void ProjectionCases() {
    using namespace TownVendor;const auto oldThreads=threads;const auto oldInventory=R::inventory;const auto oldLocal=localUnit;const auto oldSlot=localSlot;const auto oldClient=clientUnit;const auto oldOffline=offline;
    const bool oldReady=R::ready.load(),oldInstalled=installed.load(),oldGame=gameActive.load(),oldSingle=single;const auto oldPageGame=R::pageGame.load();const auto oldEscrow=R::escrowIndex.load();
    const auto oldScrapReady=ScrapRuntime::ready.load();ScrapRuntime::ready=false;const auto oldPlace=ScrapRuntime::nextClientPlace.load();const auto oldRoute=ScrapRuntime::marketPlacement.load();const auto oldDefinitions=R::definitions;
    ThreadService ts{};ts.runOnUiThread=ScheduleUi;threads=&ts;InventoryService is{};is.getLocalPlayer=LocalPlayer;is.forEachInventoryItem=Enumerate;R::inventory=&is;
    R::ResetEscrowMirror();R::ready=true;R::pageGame=generation.load();R::escrowIndex=9;installed=true;gameActive=true;single=true;offline=Offline;localUnit=Local;localSlot=Slot;clientUnit=EscrowClient;
    ScrapRuntime::nextClientPlace=MirrorPlacement;ScrapRuntime::marketPlacement=R::RouteEscrow;
    auto server=Item(300,"skl",Items::ItemContainer::CustomPage,9);server.classId=41;server.generationSeed=0;server.itemSeed=123;server.x=server.y=0;R::definitions[server.code].width=R::definitions[server.code].height=1;
    Head head{4,41,300};std::memcpy(escrowClientUnit.data(),&head,sizeof(head));auto* data=escrowClientData.data();std::memcpy(escrowClientUnit.data()+0x10,&data,sizeof(data));
    auto input=server;input.container=Items::ItemContainer::Inventory;input.inventoryPage=0;
    Check(R::TrackEscrow(input,true),"Market tracks an authorized escrow move before its native client packet");
    ScrapRuntime::ClientPlace(0,0,6,&player,escrowClientUnit.data());Check(mirroredPage==9,"page-six client alias routes to actual Market escrow page nine");
    ScrapRuntime::ClientPlace(0,0,6,&player,escrowClientUnit.data());Check(mirroredPage==6,"a later unrelated page-six update cannot reuse a settled Market destination");
    R::TrackEscrow(input,true);ScrapRuntime::ClientPlace(0,0,6,&merchant,escrowClientUnit.data());Check(mirroredPage==6,"another player's placement is delegated unchanged");
    unsigned wrongSeed=999;std::memcpy(escrowClientData.data()+0x10,&wrongSeed,4);ScrapRuntime::ClientPlace(0,0,6,&player,escrowClientUnit.data());Check(mirroredPage==6,"known mismatched native item seed cannot borrow escrow routing");escrowClientData.fill(0);
    ScrapRuntime::ClientPlace(16,0,6,&player,escrowClientUnit.data());Check(mirroredPage==6,"outside-grid coordinates cannot redirect a client placement");
    ScrapRuntime::ClientPlace(0,0,0,&player,escrowClientUnit.data());Check(mirroredPage==0,"ordinary inventory updates are preserved");R::UntrackEscrow(300);
    auto client=server;client.inventoryPage=6;client.generationSeed=client.itemSeed=0;world={client};R::QueueEscrowMirror({server});Check(uiCallback==R::MirrorEscrow,"game-side escrow ownership queues native client synchronization on the UI thread");
    mirrorCalls=0;uiCallback(owner,uiToken);Check(mirrorCalls==1&&mirroredPage==9,"UI repair uses the full native placement helper to match the verified server escrow page");
    const auto oldGeneration=generation.load();R::QueueEscrowMirror({server});++generation;mirrorCalls=0;R::MirrorEscrow(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(oldGeneration)));generation=oldGeneration;Check(mirrorCalls==0,"stale-session page repair cannot touch client items");
    R::ResetEscrowMirror();world.clear();R::definitions=oldDefinitions;R::ready=oldReady;R::pageGame=oldPageGame;R::escrowIndex=oldEscrow;ScrapRuntime::ready=oldScrapReady;ScrapRuntime::nextClientPlace=oldPlace;ScrapRuntime::marketPlacement=oldRoute;
    threads=oldThreads;R::inventory=oldInventory;localUnit=oldLocal;localSlot=oldSlot;clientUnit=oldClient;offline=oldOffline;installed=oldInstalled;gameActive=oldGame;single=oldSingle;uiCallback=nullptr;
}
