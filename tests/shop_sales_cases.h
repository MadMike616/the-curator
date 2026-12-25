#pragma once
namespace ShopSalesTests {
inline bool control{},held{};inline unsigned delegated{};
inline bool Control() noexcept{return control;}
inline D2RL::Inventory::Result __cdecl Local(const D2RL::PluginContext*,D2RL::PlayerHandle* out) noexcept {*out=77;return D2RL::Inventory::Result::Success;}
inline D2RL::Inventory::Result __cdecl Cursor(const D2RL::PluginContext*,D2RL::PlayerHandle,D2RL::ItemHandle* out) noexcept {*out=held?88:0;return held?D2RL::Inventory::Result::Success:D2RL::Inventory::Result::NotFound;}
inline void __fastcall Activate(void*,TownVendor::ScrapRuntime::Cell) noexcept {++delegated;}
inline bool __fastcall Put(void*,const TownVendor::ScrapRuntime::Cell*) noexcept {++delegated;return true;}
inline void Run() {
    using namespace TownVendor;namespace S=ShopSales;
    const auto oldReady=S::ready.load();const auto oldInventory=S::inventory;const auto oldControl=S::controlHeld;const auto oldHasShop=stockSettings.hasShop;
    const auto oldActivate=ScrapRuntime::nextActivate;const auto oldPut=ScrapRuntime::nextPut;
    D2RL::InventoryService service{};service.serviceSize=D2RL::InventoryServiceSize;service.getLocalPlayer=Local;service.getCursorItem=Cursor;
    S::ready=true;S::inventory=&service;S::controlHeld=Control;stockSettings.hasShop=true;ScrapRuntime::nextActivate=Activate;ScrapRuntime::nextPut=Put;
    *At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=merchant.id;*At<unsigned*>(0x2a486a4)=2;gameActive=true;
    std::array<unsigned char,0x640> grid{};unsigned char page=0;unsigned width=10,height=8;
    const auto bind=[&](void* unit,const Head& head){auto* actor=&player;(void)unit;std::memcpy(grid.data()+0x5d0,&actor,8);std::memcpy(grid.data()+0x5c4,&head.id,4);std::memcpy(grid.data()+0x5c8,&head.type,4);std::memcpy(grid.data()+0x628,&width,4);std::memcpy(grid.data()+0x62c,&height,4);std::memcpy(grid.data()+0x630,&page,1);};
    bind(&player,player);control=true;held=false;delegated=0;
    ScrapRuntime::Activate(grid.data(),{1,2});Check(!delegated,"Ctrl-inventory selling to Curator is consumed before native activation or a waiting transaction");
    control=false;ScrapRuntime::Activate(grid.data(),{1,2});Check(delegated==1,"ordinary inventory pickup remains available at Curator");
    control=true;held=true;ScrapRuntime::Activate(grid.data(),{1,2});Check(delegated==2,"placing a held item with Ctrl is not mistaken for a shortcut sale");held=false;
    *At<unsigned*>(0x2a4875c)=gheed.id;ScrapRuntime::Activate(grid.data(),{1,2});Check(delegated==3,"Ctrl-selling to other native merchants delegates unchanged");*At<unsigned*>(0x2a4875c)=merchant.id;
    page=6;bind(&player,player);Check(!S::Shortcut(grid.data(),1,2),"custom inventory pages are outside the Curator shortcut guard");page=0;bind(&player,player);
    Check(!S::Shortcut(grid.data(),-1,2)&&!S::Shortcut(grid.data(),10,2),"invalid cells cannot trigger the sale guard");
    stockSettings.hasShop=false;Check(!S::Shortcut(grid.data(),1,2),"disabled Trade never intercepts inventory actions");stockSettings.hasShop=true;
    single=false;Check(!S::Shortcut(grid.data(),1,2),"multiplayer input remains outside Curator's offline sale policy");single=true;
    bind(&merchant,merchant);const ScrapRuntime::Cell cell{1,2};Check(!ScrapRuntime::Put(grid.data(),&cell)&&delegated==3,"dropping an item onto the exact Curator grid is refused before native sale processing");
    bind(&gheed,gheed);Check(ScrapRuntime::Put(grid.data(),&cell)&&delegated==4,"item drops onto other vendor grids still delegate once");
    bind(&player,player);Check(ScrapRuntime::Put(grid.data(),&cell)&&delegated==5,"inventory placement remains available while Curator Trade is open");
    S::ready=oldReady;S::inventory=oldInventory;S::controlHeld=oldControl;stockSettings.hasShop=oldHasShop;ScrapRuntime::nextActivate=oldActivate;ScrapRuntime::nextPut=oldPut;control=held=false;
}
}
