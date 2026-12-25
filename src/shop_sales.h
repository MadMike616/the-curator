#pragma once
// Included after ScrapRuntime. Reuses its witnessed grid routes before native
// activation/drop processing, so a refused sale never starts a waiting trade.
namespace TownVendor::ShopSales {
const D2RL::InventoryService* inventory{};
std::atomic_bool ready{};
bool PhysicalControl() noexcept {return (GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;}
bool (*controlHeld)() noexcept=PhysicalControl;
bool Initialize(const D2RL::PluginContext* context,bool layoutContract) noexcept {
    ready=false;
    if(!layoutContract||!context||context->QueryService(&inventory)!=D2RL::ServiceQueryResult::Success
        ||!D2RL::HasInventoryServiceField(inventory,D2RL::InventoryServiceRequiredSize)||!inventory->getLocalPlayer||!inventory->getCursorItem)return false;
    ready=true;return true;
}
void* Merchant() noexcept {
    if(!ready.load()||!installed.load()||!configured.load()||!stockSettings.hasShop||!gameActive.load()||!offline||!offline())return nullptr;
    unsigned active{},id{},mode{};
    if(!Read(At<void*>(0x2a48760),0,active)||!active||!Read(At<void*>(0x2a4875c),0,id)||!Read(At<void*>(0x2a486a4),0,mode)||mode!=2)return nullptr;
    auto* unit=clientUnit(id,1);return IsMerchant(unit)&&Enabled(unitBank(unit))?unit:nullptr;
}
// Native vendor grids identify their stock owner at +5c4/+5c8, but keep
// the interacting player at +5d0 (VendorGridBinding witness).
bool Bound(void* grid,void* unit,unsigned type,unsigned char& page,unsigned& width,unsigned& height) noexcept {
    void* bound{};Head head{};unsigned id{},actualType{};
    return unit&&Read(unit,0,head)&&head.type==type&&Read(grid,0x5d0,bound)&&bound==LocalUnit()
        &&Read(grid,0x5c4,id)&&id==head.id&&Read(grid,0x5c8,actualType)&&actualType==type
        &&Read(grid,0x630,page)&&Read(grid,0x628,width)&&width>0&&width<=16&&Read(grid,0x62c,height)&&height>0&&height<=16;
}
bool Shortcut(void* grid,int x,int y) noexcept {
    if(!controlHeld||!controlHeld()||!Merchant())return false;
    unsigned char page{};unsigned width{},height{};
    if(!Bound(grid,LocalUnit(),0,page,width,height)||page!=0||x<0||y<0||static_cast<unsigned>(x)>=width||static_cast<unsigned>(y)>=height)return false;
    D2RL::PlayerHandle player{};D2RL::ItemHandle held{};
    // A held item's placement is not a shortcut sale. On a service failure,
    // refuse this exact Ctrl-inventory action rather than risk selling it.
    if(!inventory||inventory->getLocalPlayer(owner,&player)!=D2RL::Inventory::Result::Success)return true;
    const auto result=inventory->getCursorItem(owner,player,&held);
    return result!=D2RL::Inventory::Result::Success||!held;
}
bool Drop(void* grid) noexcept {
    auto* merchant=Merchant();unsigned char page{};unsigned width{},height{};
    return merchant&&Bound(grid,merchant,1,page,width,height);
}
}
