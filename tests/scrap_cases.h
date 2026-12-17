#pragma once
#include <unordered_set>

namespace ScrapTests {
using namespace D2RL;
namespace S=TownVendor::Scrap;
namespace R=TownVendor::ScrapRuntime;
std::vector<Items::ItemInfo> world;
std::vector<Threads::Callback> gameQueue;
bool onGame{},queueFails{},shown{},placementFails{},saveProtected=true;
bool misrouteCursor{},aliasClientPages{},misrouteRewards{};
unsigned rewardSlots=~0u;
std::unordered_set<unsigned> repairedClientItems;
unsigned clientPlacements{};unsigned char lastClientPage{};std::unordered_map<unsigned,unsigned> clientGridPages;
std::array<unsigned char,0x80> nativeClientItem{},nativeClientData{};
std::array<unsigned char,0x20> nativeClientPath{};
TownVendor::ClientUnitFn previousClientLookup{};
void* __fastcall NativeClientLookup(unsigned id,unsigned type) noexcept {
    TownVendor::Head head{};std::memcpy(&head,nativeClientItem.data(),sizeof(head));
    if(type==4&&id==head.id)return nativeClientItem.data();
    return previousClientLookup?previousClientLookup(id,type):nullptr;
}
void __fastcall NativeClientPlace(unsigned short x,unsigned short y,unsigned char selected,void*,void* item) noexcept {
    ++clientPlacements;lastClientPage=selected;TownVendor::Head head{};std::memcpy(&head,item,sizeof(head));
    clientGridPages[head.id]=selected;if(selected==8)repairedClientItems.insert(head.id);else repairedClientItems.erase(head.id);
    if(item==nativeClientItem.data()) {
        nativeClientData[0x55]=selected;const int px=x,py=y;
        std::memcpy(nativeClientPath.data()+0x10,&px,4);std::memcpy(nativeClientPath.data()+0x14,&py,4);
    }
}
void ClientFixture(const Items::ItemInfo& item) {
    TownVendor::Head head{4,item.classId,item.runtimeId};nativeClientItem.fill(0);nativeClientData.fill(0);
    std::memcpy(nativeClientItem.data(),&head,sizeof(head));void* data=nativeClientData.data();std::memcpy(nativeClientItem.data()+0x10,&data,8);
    nativeClientPath.fill(0);void* path=nativeClientPath.data();std::memcpy(nativeClientItem.data()+0x38,&path,8);
    nativeClientData[0x55]=static_cast<unsigned char>(item.inventoryPage);
    std::memcpy(nativeClientPath.data()+0x10,&item.x,4);std::memcpy(nativeClientPath.data()+0x14,&item.y,4);
}

unsigned gameThreadLocalPlayerQueries{};
bool bindingMissing{},transferShown{},physicalControl{};
bool ControlHeld() noexcept {return physicalControl;}unsigned nativeWidgetMutations{};
unsigned foreignGridCalls{};
bool __fastcall ForeignCursor(void*,const R::Cell*) noexcept {++foreignGridCalls;return true;}
void __fastcall ForeignActivate(void*,R::Cell) noexcept {++foreignGridCalls;}
void* __fastcall ForeignCell(void*,const R::Cell*) noexcept {++foreignGridCalls;return &gheed;}
std::array<bool,256> sourceEnabled{},sourceVisible{};std::array<Widgets::Rect,256> sourceBoxes{};
bool onUi{},uiQueueFails{};
std::vector<std::pair<Threads::Callback,void*>> uiQueue;
std::array<unsigned char,0x700> boundGrid{},sideGrid{};
std::array<unsigned char,0x80> boundRoot{};
unsigned lastRecord{},lastFlags{};unsigned transactions{},moves{},inputQuantity{},destroyContents{},registrationStep{},registrationFail{};
unsigned resourceCount{},pageCount{},panelCount{},inputCount{},buttonCount{},nextId{1000};
unsigned widgetReleases{};
std::unordered_set<unsigned> refusedInputs;
InventoryService inv{};ItemService itemService{};PanelService panelService{};ResourceService resourceService{};
ItemInteractionService interactionService{};SharedEventService eventService{};WidgetService widgetService{};
ThreadService threadService{};InputService keyService{};unsigned childCount{},keyCount{},cursorMoves{};
bool Step(){return ++registrationStep!=registrationFail;}
std::uint32_t Code(const char* text){std::uint32_t result{};Check(TownVendor::PackItemCode(text,result),"test code is valid");return result;}
Items::ItemInfo Item(unsigned id,const char* code,Items::ItemContainer container=Items::ItemContainer::CustomPage,int page=8) {
    Items::ItemInfo result{};result.structSize=Items::ItemInfoSize;result.handle=id;result.code=Code(code);result.runtimeId=id;
    result.container=container;result.inventoryPage=page;result.quality=Items::Quality::Normal;result.quantity=1;
    result.itemSeed=id+31;result.generationSeed=id+19;result.x=static_cast<int>(id%10);result.y=static_cast<int>((id/10)%10);return result;
}
Inventory::Result __cdecl Local(const PluginContext*,PlayerHandle* selectedPlayer) noexcept {
    *selectedPlayer=0;
    if(onGame){++gameThreadLocalPlayerQueries;return Inventory::Result::Busy;}
    *selectedPlayer=55;return Inventory::Result::Success;
}
Inventory::Result __cdecl Enumerate(const PluginContext*,PlayerHandle,const Inventory::ItemFilter* filter,Inventory::ItemCallback callback,void* context) noexcept {
    for(auto item:world)if(filter->containerMask&Items::ContainerBit(item.container)) {
        if(!onGame){item.handle+=10000;item.itemSeed=0;item.generationSeed=0;
            if(aliasClientPages&&item.container==Items::ItemContainer::CustomPage&&item.inventoryPage==8&&!repairedClientItems.contains(item.runtimeId))item.inventoryPage=6;}
        if(callback(TownVendor::owner,&item,context)==Inventory::IterationAction::Stop)break;
    }
    return Inventory::Result::Success;
}
Items::Result __cdecl GetItem(const PluginContext*,ItemHandle handle,Items::ItemInfo* out) noexcept {
    const auto canonical=handle>=10000?handle-10000:handle;
    for(const auto& item:world)if(item.handle==canonical){*out=item;out->handle=handle;
        if(handle>=10000){out->itemSeed=0;out->generationSeed=0;
            if(aliasClientPages&&out->container==Items::ItemContainer::CustomPage&&out->inventoryPage==8&&!repairedClientItems.contains(out->runtimeId))out->inventoryPage=6;}
        return Items::Result::Success;}
    return Items::Result::StaleHandle;
}
Items::Result __cdecl MoveItems(const PluginContext*,const Items::ExistingItemTransaction* transaction,Items::ExistingItemTransactionResult* result) noexcept {
    Check(onGame&&transaction->player==55&&transaction->operationCount==1,"moves run only on the authoritative game callback");
    const auto& operation=transaction->operations[0];Check(operation.item<10000,"move re-resolves the canonical server handle");
    if(placementFails)return Items::Result::Conflict;
    for(auto& item:world)if(item.handle==operation.item) {
        if(operation.move.destination.container==Items::ItemContainer::CustomPage) {
            Check(operation.move.destination.customPageHandle==R::page,"move uses this plugin's own page handle");item.inventoryPage=8;
        } else item.inventoryPage=0;
        item.container=operation.move.destination.container;++moves;result->committedOperationCount=1;return Items::Result::Success;
    }
    return Items::Result::StaleHandle;
}
Items::Result __cdecl Exchange(const PluginContext*,const Items::Transaction* transaction,Items::TransactionResult* result) noexcept {
    Check(onGame&&transaction->player==55&&transaction->inputCount==1,"each scrap is a separate authoritative single-input exchange");
    Check(transaction->outputCount<=64&&transaction->inputs[0].item<10000,"outputs are bounded and use canonical server input handles");
    if(transaction->outputCount){lastRecord=transaction->outputs[0].qualityRecordId;lastFlags=transaction->outputs[0].flags;}
    const auto handle=transaction->inputs[0].item;
    auto found=std::find_if(world.begin(),world.end(),[&](const auto& value){return value.handle==handle;});
    if(found==world.end())return Items::Result::StaleHandle;
    if(placementFails||transaction->outputCount>rewardSlots||refusedInputs.contains(found->runtimeId))return Items::Result::Conflict;
    inputQuantity=transaction->inputs[0].quantity;
    if(transaction->inputs[0].socketedItemPolicy==Items::SocketedItemPolicy::DestroyContents)++destroyContents;
    Check(inputQuantity==static_cast<unsigned>(found->quantity),"scrap consumes the whole staged input, including a complete stack");
    world.erase(found);
    for(unsigned i=0;i<transaction->outputCount;++i) {
        const auto& spec=transaction->outputs[i];Check(spec.destination.container==Items::ItemContainer::CustomPage&&spec.destination.customPageHandle==R::page
            &&spec.destination.placement==Items::Placement::Automatic&&spec.stateFlags==Items::ItemStateIdentified,"scrap rewards use the explicit owned page and normal placement");
        auto output=Item(nextId++ ,"r01",Items::ItemContainer::CustomPage,misrouteRewards?6:8);output.code=spec.code;output.quality=spec.quality;output.qualityRecordId=static_cast<int>(spec.qualityRecordId);world.push_back(output);
        transaction->outputItems[i]=output.handle;
    }
    ++transactions;result->outputCount=transaction->outputCount;return Items::Result::Success;
}
Threads::Result __cdecl Game(const PluginContext*,Threads::Callback callback,void*) noexcept {
    if(queueFails)return Threads::Result::Unavailable;
    gameQueue.push_back(callback);return Threads::Result::Success;
}
Threads::Result __cdecl Ui(const PluginContext*,Threads::Callback callback,void* token) noexcept {
    if(uiQueueFails)return Threads::Result::Unavailable;
    if(callback==R::OpenQueued||callback==R::RefreshProjection)uiQueue.emplace_back(callback,token);
    return Threads::Result::Success;
}
void DrainUi() {
    auto work=std::move(uiQueue);uiQueue.clear();onUi=true;
    for(auto [callback,token]:work)callback(TownVendor::owner,token);
    onUi=false;
}
Panels::Result __cdecl PanelInfo(const PluginContext*,Panels::RegistrationHandle handle,Panels::PanelInfo* out) noexcept {
    (void)handle;out->presentationState=shown?Panels::PresentationState::Open:Panels::PresentationState::Closed;return Panels::Result::Success;
}
Panels::Result __cdecl Close(const PluginContext*,Panels::RegistrationHandle handle) noexcept {(void)handle;shown=false;return Panels::Result::Success;}
void __fastcall NativeBind(void* grid,void* selectedPlayer) noexcept {
    const auto& head=*static_cast<TownVendor::Head*>(selectedPlayer);
    std::memcpy(static_cast<unsigned char*>(grid)+0x5c4,&head.id,4);std::memcpy(static_cast<unsigned char*>(grid)+0x5c8,&head.type,4);
}
void GridFixture() {
    void* vtable=TownVendor::At<void*>(TownVendor::Native::GridVtableRva);void* parent=boundRoot.data();
    const char* name="madmike-town-vendor/Grid";const char* root="madmike-town-vendor/Scrap";const char* other="inventory";
    std::memcpy(boundGrid.data(),&vtable,8);std::memcpy(boundGrid.data()+8,&name,8);std::memcpy(boundGrid.data()+0x30,&parent,8);
    std::memcpy(boundRoot.data()+8,&root,8);std::memcpy(sideGrid.data(),&vtable,8);std::memcpy(sideGrid.data()+8,&other,8);std::memcpy(sideGrid.data()+0x30,&parent,8);
}
Panels::Result __cdecl Open(const PluginContext*,Panels::RegistrationHandle handle) noexcept {
    if(!onUi)return Panels::Result::Busy;
    (void)handle;
    shown=true;
    if(!bindingMissing) {
        R::BindPlayer(sideGrid.data(),&player);R::BindPlayer(boundGrid.data(),&player);
        // D2RCore writes these fields AFTER the native bind call returns.
        void* selectedPlayer=&player;const unsigned size=10;const unsigned char selectedPage=8;
        std::memcpy(boundGrid.data()+0x5d0,&selectedPlayer,8);std::memcpy(boundGrid.data()+0x628,&size,4);
        std::memcpy(boundGrid.data()+0x62c,&size,4);std::memcpy(boundGrid.data()+0x630,&selectedPage,1);
        R::BindPlayer(sideGrid.data(),&player);
    }
    return Panels::Result::Success;
}
Widgets::Result __cdecl FindPanel(const PluginContext*,const char* name,Widgets::WidgetHandle* out) noexcept {
    const std::string_view n=name;
    *out=n=="PlayerInventoryExpansionLayout"?10:n=="madmike-town-vendor/Scrap"?100:n=="madmike-town-vendor/ScrapTransfer"?200:0;
    return *out?Widgets::Result::Success:Widgets::Result::NotFound;
}
Widgets::Result __cdecl FindChild(const PluginContext*,Widgets::WidgetHandle parent,const char* name,Widgets::WidgetHandle* out) noexcept {
    const std::string_view n=name;*out=0;
    if(parent==10&&n=="grid")*out=11;
    if(parent==100) {
        if(n=="madmike-town-vendor/Grid")*out=101;else if(n=="scrap")*out=102;
        else if(n.starts_with("cell_")){unsigned i{};const auto tail=n.substr(5);auto p=std::from_chars(tail.data(),tail.data()+tail.size(),i);if(p.ec==std::errc{}&&i<100)*out=1000+i;}
    }
    if(parent==200&&n.starts_with("source_")){unsigned i{};const auto tail=n.substr(7);auto p=std::from_chars(tail.data(),tail.data()+tail.size(),i);if(p.ec==std::errc{}&&i<256)*out=2000+i;}
    return *out?Widgets::Result::Success:Widgets::Result::NotFound;
}
Widgets::Result __cdecl EnableWidget(const PluginContext*,Widgets::WidgetHandle handle,bool value) noexcept {
    if(handle==10||handle==11){++nativeWidgetMutations;return Widgets::Result::InvalidArgument;}
    if(handle>=2000&&handle<2256)sourceEnabled[handle-2000]=value;
    return Widgets::Result::Success;
}
Widgets::Result __cdecl ReleaseWidget(const PluginContext*,Widgets::WidgetHandle) noexcept {++widgetReleases;return Widgets::Result::Success;}
Resources::Result __cdecl RegisterResource(const PluginContext*,const Resources::ResourceRegistration* registration,Resources::RegistrationHandle* out) noexcept {
    Check(std::string_view(registration->path).find("madmike-town-vendor/")!=std::string_view::npos,"Scrap resources are private to this plugin");
    const std::string_view resourcePath(registration->path);
    Check(resourcePath.starts_with("data/global/ui/layouts/madmike-town-vendor/")||resourcePath.starts_with("data/global/ui/layouts/controller/madmike-town-vendor/")
        ||resourcePath.find("/d2rloader/madmike-town-vendor/")!=std::string_view::npos,"all registered resources satisfy the SDK owner-namespace contract");
    const std::string_view layout(static_cast<const char*>(registration->bytes),static_cast<std::size_t>(registration->byteCount));
    if(std::string_view(registration->path).ends_with("ScrapTransferhd.json")) {
        Check(layout.find("MadMikeTownVendorSourceCell255")!=std::string_view::npos,"Ctrl-left inventory routing owns a bounded independent panel");
    } else if(resourcePath.find("scrap_hit_cell")!=std::string_view::npos) {
        const auto size=resourcePath.ends_with(".lowend.sprite")?50u:99u;
        Check(layout.size()==40+size*size*4&&layout.starts_with("SpA1"),"click cells have a real HD/lowend native button image with valid bounds");
        Check(std::all_of(layout.begin()+40,layout.end(),[](char value){return value==0;}),"click-cell pixels are fully transparent and leave inventory art visible");
    } else if(resourcePath.find("scrap_cursor")!=std::string_view::npos) {
        const auto size=resourcePath.ends_with(".lowend.sprite")?64u:128u;
        Check(layout.size()==40+size*size*4&&layout.starts_with("SpA1"),"target cursor is a real one-frame private sprite with expected dimensions");
    } else if(std::string_view(registration->path).ends_with(".sprite")) {
        Check(layout.size()==40+1162*1507*4&&layout.starts_with("SpA1"),"Scrap registers its own compiled background sprite");
    } else {
        Check(layout.find("@d2r:MadMikeVendorScrap")!=std::string_view::npos&&layout.find("\"@MadMikeVendorScrap") == std::string_view::npos,"button tooltips use namespaced game localization");
        Check(layout.find("\"name\": \"title\"")==std::string_view::npos&&layout.find("MadMikeVendorScrapAll")!=std::string_view::npos&&layout.find("MadMikeTownVendorScrapOne")!=std::string_view::npos,"panel has no top title and has separate Scrap/Scrap All tooltip controls");
        Check(layout.find("PanelManager:ClosePanel:madmike-town-vendor/Scrap")!=std::string_view::npos&&layout.find("scrap_label")==std::string_view::npos,"Scrap has its own close route and no redundant lower label");
        Check(layout.find("madmike-town-vendor/Grid")!=std::string_view::npos&&layout.find("MadMikeTownVendorScrapCell")==std::string_view::npos
            &&layout.find("MadMikeTownVendorSourceCell")==std::string_view::npos&&layout.find("\"enabled\": false")==std::string_view::npos,"only a namespaced enabled native grid owns inventory input, with no cell overlays");
    }
    if(!Step())return Resources::Result::Conflict;
    *out=++resourceCount;return Resources::Result::Success;
}
Resources::Result __cdecl UnregisterResource(const PluginContext*,Resources::RegistrationHandle) noexcept {--resourceCount;return Resources::Result::Success;}
Inventory::Result __cdecl RegisterPage(const PluginContext*,const Inventory::PlayerPageRegistration* request,Inventory::PageRegistrationHandle* out) noexcept {
    Check(std::string_view(request->logicalId)=="scrap","Scrap requests an independent logical page");
    if(!Step())return Inventory::Result::Conflict;
    *out=42;++pageCount;return Inventory::Result::Success;
}
Inventory::Result __cdecl UnregisterPage(const PluginContext*,Inventory::PageRegistrationHandle) noexcept {--pageCount;return Inventory::Result::Success;}
Inventory::Result __cdecl ConfigurePage(const PluginContext*,Inventory::PageRegistrationHandle,const Inventory::PlayerPageConfiguration* config) noexcept {
    Check(config->width==10&&config->height==10,"Scrap configures only its own 10 by 10 grid");return Step()?Inventory::Result::Success:Inventory::Result::Unavailable;
}
Inventory::Result __cdecl PageInfo(const PluginContext*,Inventory::PageRegistrationHandle,Inventory::PlayerPageConfigurationInfo* out) noexcept {
    if(!Step())return Inventory::Result::Unavailable;
    out->flags=saveProtected?Inventory::PlayerPageConfigurationInfoFlagSaveLoadProtected:0;return Inventory::Result::Success;
}
Inventory::Result __cdecl PagePolicy(const PluginContext*,const Inventory::PlayerPageItemPolicy*) noexcept {return Step()?Inventory::Result::Success:Inventory::Result::Unavailable;}
Panels::Result __cdecl RegisterPanel(const PluginContext*,const Panels::PanelRegistration* request,Panels::RegistrationHandle* out) noexcept {
    const bool transfer=std::string_view(request->localId)=="ScrapTransfer";
    Check(transfer?request->flags==Panels::PanelFlags::None:std::string_view(request->localId)=="Scrap"&&Panels::HasFlag(request->flags,Panels::PanelFlags::CloseOnEscape)
        &&Panels::HasFlag(request->flags,Panels::PanelFlags::GameplayLeftSlot),"Scrap owns its left-slot panel and a separate unslotted Ctrl-only panel");
    if(!Step())return Panels::Result::Unavailable;
    *out=transfer?25:24;++panelCount;return Panels::Result::Success;
}
Panels::Result __cdecl UnregisterPanel(const PluginContext*,Panels::RegistrationHandle) noexcept {--panelCount;return Panels::Result::Success;}
Panels::Result __cdecl Bind(const PluginContext*,const Panels::PlayerPageGridBinding* request) noexcept {
    Check(request->page==42&&request->panel==24&&std::string_view(request->childName)=="madmike-town-vendor/Grid","only Scrap's direct grid binds to its owned page");return Step()?Panels::Result::Success:Panels::Result::Unavailable;
}
ItemInteractions::Result __cdecl Listen(const PluginContext*,const ItemInteractions::ItemInteractionListener*,ItemInteractions::ListenerHandle* out) noexcept {
    if(!Step())return ItemInteractions::Result::Unavailable;
    *out=66;++inputCount;return ItemInteractions::Result::Success;
}
ItemInteractions::Result __cdecl Unlisten(const PluginContext*,ItemInteractions::ListenerHandle) noexcept {--inputCount;return ItemInteractions::Result::Success;}
SharedEvents::Result __cdecl Button(const PluginContext*,const SharedEvents::UiMessageListener*,SharedEvents::ListenerHandle* out) noexcept {
    if(!Step())return SharedEvents::Result::Unavailable;
    *out=77;++buttonCount;return SharedEvents::Result::Success;
}
SharedEvents::Result __cdecl Unbutton(const PluginContext*,SharedEvents::ListenerHandle) noexcept {--buttonCount;return SharedEvents::Result::Success;}
Inventory::Result __cdecl Cursor(const PluginContext*,PlayerHandle,ItemHandle* out) noexcept {
    for(const auto& item:world)if(item.container==Items::ItemContainer::Cursor){*out=item.handle+(onGame?0:10000);return Inventory::Result::Success;}
    *out=0;return Inventory::Result::NotFound;
}
Inventory::Result __cdecl CursorMove(const PluginContext*,Inventory::PageRegistrationHandle handle,const Inventory::LocalPlayerPageMoveRequest* request) noexcept {
    Check(onGame&&handle==R::page&&request->x<10&&request->y<10,"cursor transfer uses the owned SDK page on the authoritative game queue");
    if(placementFails)return Inventory::Result::Conflict;
    for(auto& item:world)if((request->kind==Inventory::LocalPlayerPageMoveKind::CursorToPage&&item.container==Items::ItemContainer::Cursor)
        ||(request->kind==Inventory::LocalPlayerPageMoveKind::PageToCursor&&item.container==Items::ItemContainer::CustomPage&&item.inventoryPage==8
            &&static_cast<int>(request->x)>=item.x&&static_cast<int>(request->y)>=item.y
            &&static_cast<int>(request->x)<item.x+static_cast<int>(R::definitions.at(item.code).width)
            &&static_cast<int>(request->y)<item.y+static_cast<int>(R::definitions.at(item.code).height))) {
        item.container=request->kind==Inventory::LocalPlayerPageMoveKind::CursorToPage?Items::ItemContainer::CustomPage:Items::ItemContainer::Cursor;
        item.inventoryPage=item.container==Items::ItemContainer::CustomPage?(misrouteCursor?6:8):-1;item.x=static_cast<int>(request->x);item.y=static_cast<int>(request->y);++cursorMoves;return Inventory::Result::Success;
    }
    return Inventory::Result::NotFound;
}
Panels::Result __cdecl Child(const PluginContext*,const Panels::ChildLayoutRegistration* r,Panels::ChildLayoutHandle* out) noexcept {
    Check(std::string_view(r->localId)=="ScrapTransfer"&&r->stockPanel==Panels::StockPanel::PlayerInventory,"Scrap registers only its own inventory transfer child");
    if(!Step())return Panels::Result::Unavailable;*out=90;++childCount;return Panels::Result::Success;
}
Panels::Result __cdecl Unchild(const PluginContext*,Panels::ChildLayoutHandle) noexcept {--childCount;return Panels::Result::Success;}
Input::Result __cdecl Keys(const PluginContext*,const Input::KeyListenerRegistration*,Input::KeyListenerHandle* out) noexcept {if(!Step())return Input::Result::Unavailable;*out=91;++keyCount;return Input::Result::Success;}
Input::Result __cdecl Unkeys(const PluginContext*,Input::KeyListenerHandle) noexcept {--keyCount;return Input::Result::Success;}
Widgets::Result __cdecl Rect(const PluginContext*,Widgets::WidgetHandle handle,Widgets::Rect* out) noexcept {
    *out=handle==11?Widgets::Rect{91,877,990,792}:handle==101?Widgets::Rect{91,233,990,990}:Widgets::Rect{0,0,1162,1507};return Widgets::Result::Success;
}
Widgets::Result __cdecl Screen(const PluginContext*,Widgets::WidgetHandle handle,Widgets::ScreenRect* out) noexcept {
    *out=handle==11?Widgets::ScreenRect{1760.06f,578.82f,653.4f,522.72f}:Widgets::ScreenRect{1700,0,766.92f,994.62f};return Widgets::Result::Success;
}
Widgets::Result __cdecl SetRect(const PluginContext*,Widgets::WidgetHandle handle,const Widgets::Rect* rect) noexcept {
    if(handle<1000){++nativeWidgetMutations;return Widgets::Result::InvalidArgument;}
    if(handle>=2000&&handle<2256)sourceBoxes[handle-2000]=*rect;
    return Widgets::Result::Success;
}
Widgets::Result __cdecl Visible(const PluginContext*,Widgets::WidgetHandle handle,bool value) noexcept {
    if(handle==10||handle==11){++nativeWidgetMutations;return Widgets::Result::InvalidArgument;}
    if(handle>=2000&&handle<2256)sourceVisible[handle-2000]=value;
    return Widgets::Result::Success;
}
bool InventoryOverlayIntercepts() {return transferShown&&std::any_of(sourceEnabled.begin(),sourceEnabled.end(),[](bool value){return value;});}
ServiceQueryResult __cdecl Query(const PluginContext*,ServiceId id,unsigned,const void** out) noexcept {
    *out=id==ServiceId::Inventory?static_cast<void*>(&inv):id==ServiceId::Item?static_cast<void*>(&itemService):id==ServiceId::Panel?static_cast<void*>(&panelService):
        id==ServiceId::Input?static_cast<void*>(&keyService):id==ServiceId::Resource?static_cast<void*>(&resourceService):id==ServiceId::ItemInteraction?static_cast<void*>(&interactionService):id==ServiceId::SharedEvent?static_cast<void*>(&eventService):nullptr;
    return *out?ServiceQueryResult::Success:ServiceQueryResult::Unavailable;
}
void Drain(){auto callbacks=gameQueue;gameQueue.clear();onGame=true;for(const auto callback:callbacks)callback(TownVendor::owner,nullptr);onGame=false;}
void State() {
    R::Reset();R::ready.store(true);R::open.store(true);R::currentTown.store(1);R::openedTown.store(1);R::observedPage.store(8);
    TownVendor::installed.store(true);TownVendor::gameActive.store(true);world.clear();gameQueue.clear();transactions=moves=destroyContents=0;
    TownVendor::bankReady[2].store(true);TownVendor::configured.store(true);
    Points(103,100);physicalControl=false;cursorMoves=0;shown=true;transferShown=false;onGame=false;queueFails=false;placementFails=false;bindingMissing=false;refusedInputs.clear();
    onUi=false;uiQueueFails=false;misrouteCursor=false;misrouteRewards=false;rewardSlots=~0u;aliasClientPages=false;repairedClientItems.clear();clientGridPages.clear();clientPlacements=0;
    for(auto [callback,token]:uiQueue)if(callback==R::RefreshProjection)delete static_cast<R::ProjectionRefresh*>(token);uiQueue.clear();
}
void ParseCases(const std::filesystem::path& package,std::string& defaults) {
    const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    std::ifstream input(source/"config/scrap-rules-example.toml",std::ios::binary);defaults.assign(std::istreambuf_iterator<char>(input),{});
    S::Settings settings;S::Definitions definitions;std::string error;
    Check(S::Parse(defaults,settings,error)&&settings.enabled&&settings.rules.size()==3,"embedded Scrap examples are valid, ordered and enabled");
    Check(S::ReadDefinitions(package,definitions,error)&&definitions.size()>700,"read the actual mod item/type catalog with exact headers");
    Check(definitions.at(Code("rt1")).quest&&!definitions.at(Code("cap")).quest,"actual quest reset tokens are protected independently of rule matching");
    Check(S::Match(settings,definitions,Code("cap"),2)->id=="equipment"&&S::Match(settings,definitions,Code("ssd"),7)->id=="equipment","equipment rules match type ancestry and quality variants");
    Check(S::Match(settings,definitions,Code("r01"),2)->id=="starter-runes"&&S::Match(settings,definitions,Code("gcv"),2)->id=="gems","code and parent-type rules select different rewards");
    Check(!S::Match(settings,definitions,Code("rt1"),2)&&!S::Match(settings,definitions,Code("d01"),2),"quest and unmatched inputs never select a destructive recipe");
    const std::string base="[scrap]\nenabled=true\n[[scrap.rules]]\nid='x'\n";
    const std::string output="\n[[scrap.rules.outputs]]\ncode='r01'\n";
    for(const auto* fields:{"failure_chance_percent=-1","failure_chance_percent=100.01","failure_chance_percent=nan","failure_chance_percent='20'",
        "output_mode=2","output_mode='typo'","rolls=17","rolls=1.5","codes=['abcde']","types=[1]","qualities=[0]","qualities=[9]","qualitiy=2"})
        Check(!S::Parse(base+fields+output,settings,error),"invalid Scrap matches/chances are refused before changing settings");
    for(const auto* fields:{"quality=9","quality=true","quantity_min=0","quantity_min=2\nquantity_max=1","quantity_max=65","chance_percent=inf","weight=0","item_level=100","chance=12"})
        Check(!S::Parse(base+output+fields+"\n",settings,error),"invalid Scrap output values fail closed");
    Check(!S::Parse("[scrap]\nenabled=true\nunknown=1",settings,error),"unknown Scrap top-level fields are refused");
    Check(!S::Parse(base+"output_mode='weighted'\nrolls=16"+output+"quantity_max=5\n",settings,error),"per-input worst-case rewards cannot exceed the SDK transaction limit");
    Check(!S::Parse(base+output+"\n[[scrap.rules]]\nid='x'"+output,settings,error),"Scrap rule IDs are unique");
    Check(S::Parse(base+"failure_chance_percent=12.34"+output,settings,error)&&settings.rules[0].failure==1234,"percentage precision uses hundredths of one percent");
    auto rule=settings.rules[0];rule.failure=10000;
    Check(S::Roll(rule,[](unsigned n){return n-1;}).failed,"100 percent failure always destroys with no reward");
    rule.failure=0;rule.outputs[0].chance=0;
    Check(S::Roll(rule,[](unsigned){return 0u;}).rewards.empty(),"zero percent independent output never succeeds");
    rule.outputs[0].chance=10000;rule.outputs[0].minimum=2;rule.outputs[0].maximum=4;
    Check(S::Roll(rule,[](unsigned n){return n-1;}).rewards.size()==4,"100 percent output and inclusive quantity maximum are honored");
    rule.weighted=true;rule.rolls=1;rule.outputs[0].weight=3;rule.outputs[0].minimum=rule.outputs[0].maximum=1;
    auto rare=rule.outputs[0];rare.code=Code("r02");rare.weight=1;rule.outputs.push_back(rare);
    Check(S::Roll(rule,[](unsigned){return 0u;}).rewards[0].code==Code("r01"),"weighted first interval chooses the common reward");
    Check(S::Roll(rule,[](unsigned n){return n-1;}).rewards[0].code==Code("r02"),"weighted upper boundary chooses the rare reward");
    S::Rule exact=rule;exact.id="first";exact.codes={Code("cap")};exact.qualities={7};
    S::Rule fallback=rule;fallback.id="fallback";fallback.types={"armo"};
    settings.rules={exact,fallback};
    Check(S::Match(settings,definitions,Code("cap"),7)->id=="first"&&S::Match(settings,definitions,Code("cap"),2)->id=="fallback","the first matching rule wins after input quality filtering");
    R::definitions=std::move(definitions);
}
#include "scrap_action_cases.h"
void Run(const std::filesystem::path& package) {
    std::string defaults;ParseCases(package,defaults);
    R::controlHeld=ControlHeld;R::nativeLayoutReady.store(true);R::originalBindPlayer.store(NativeBind);GridFixture();
    inv.serviceSize=InventoryServiceSize;inv.serviceVersion=InventoryService::AbiVersion;inv.registerPlayerPage=RegisterPage;inv.unregisterPlayerPage=UnregisterPage;
    inv.configurePlayerPage=ConfigurePage;inv.getPlayerPageConfigurationInfo=PageInfo;inv.configurePlayerPageItemPolicy=PagePolicy;inv.getLocalPlayer=Local;inv.forEachInventoryItem=Enumerate;inv.getCursorItem=Cursor;inv.executeLocalPlayerMove=CursorMove;
    itemService.serviceSize=ItemServiceSize;itemService.serviceVersion=ItemService::AbiVersion;itemService.getItemInfo=GetItem;itemService.executeTransaction=Exchange;itemService.executeExistingItemTransaction=MoveItems;
    panelService.serviceSize=PanelServiceSize;panelService.serviceVersion=PanelService::AbiVersion;panelService.registerPanel=RegisterPanel;panelService.unregisterPanel=UnregisterPanel;
    panelService.registerChildLayout=Child;panelService.unregisterChildLayout=Unchild;panelService.bindPlayerPageGrid=Bind;panelService.openPanel=Open;panelService.closePanel=Close;panelService.getPanelInfo=PanelInfo;
    resourceService.serviceSize=ResourceServiceSize;resourceService.serviceVersion=ResourceService::AbiVersion;resourceService.registerResource=RegisterResource;resourceService.unregisterResource=UnregisterResource;
    interactionService.serviceSize=ItemInteractionServiceSize;interactionService.serviceVersion=ItemInteractionService::AbiVersion;interactionService.registerListener=Listen;interactionService.unregisterListener=Unlisten;
    eventService.serviceSize=SharedEventServiceSize;eventService.serviceVersion=SharedEventService::AbiVersion;eventService.registerUiMessageListener=Button;eventService.unregisterUiMessageListener=Unbutton;
    threadService={ThreadServiceSize,ThreadService::AbiVersion,Ui,Game};widgetService.serviceSize=WidgetServiceSize;widgetService.serviceVersion=WidgetService::AbiVersion;
    widgetService.findPanel=FindPanel;widgetService.findWidget=FindChild;widgetService.setWidgetEnabled=EnableWidget;widgetService.releaseHandle=ReleaseWidget;widgetService.getWidgetRect=Rect;widgetService.getWidgetScreenRect=Screen;widgetService.setWidgetRect=SetRect;widgetService.setWidgetVisible=Visible;
    keyService.serviceSize=InputServiceSize;keyService.serviceVersion=InputService::AbiVersion;keyService.registerKeyListener=Keys;keyService.unregisterKeyListener=Unkeys;
    TownVendor::threads=&threadService;TownVendor::widgets=&widgetService;
    const auto* previousOwner=TownVendor::owner;
    PluginApi api=*TownVendor::owner->GetApi();api.queryService=Query;PluginContext context=*TownVendor::owner;context.api=&api;TownVendor::owner=&context;
    std::string error;
    for(unsigned failure=1;failure<=13;++failure) {
        registrationStep=0;registrationFail=failure;R::ready.store(false);
        Check(!R::Initialize(&context,package,defaults,error)&&!R::ready.load(),"each registration failure leaves Scrap disabled");
        Check(!resourceCount&&!pageCount&&!panelCount&&!inputCount&&!buttonCount&&!childCount&&!keyCount,"partial Scrap initialization rolls back all previously owned registrations");
    }
    registrationFail=0;registrationStep=0;saveProtected=false;
    Check(!R::Initialize(&context,package,defaults,error)&&!resourceCount&&!pageCount,"unprotected save pages are refused without borrowing another page");
    saveProtected=true;registrationStep=0;inv.configurePlayerPage=nullptr;
    Check(!R::Initialize(&context,package,defaults,error)&&registrationStep==0,"missing required SDK fields fail before registration");inv.configurePlayerPage=ConfigurePage;
    R::nativeLayoutReady.store(false);registrationStep=0;
    Check(!R::Initialize(&context,package,defaults,error)&&registrationStep==0,"an unvalidated native grid contract leaves Trade independent and registers no Scrap state");R::nativeLayoutReady.store(true);
    registrationStep=0;Check(R::Initialize(&context,package,defaults,error)&&R::ready.load()&&resourceCount==5&&pageCount==1&&panelCount==1&&childCount==0,"independent Scrap services, resources and grid register successfully");
    // Controlled rules make the safety/transaction tests independent of chance.
    S::Rule rule;rule.id="gear";rule.types={"armo","weap"};rule.outputs={{Code("r01"),2,1,1,10000,1,1}};
    R::settings.rules={rule};
    State();*TownVendor::At<unsigned*>(0x2a48760)=1;*TownVendor::At<unsigned*>(0x2a4875c)=merchant.id;*TownVendor::At<void**>(0x2a487b0)=nullptr;
    labels.clear();actions.clear();TownVendor::BuildMenu(2);TownVendor::BuildQueued(&context,nullptr);
    Check(labels==std::vector<std::string>{"Test Merchant","trade","Salvage","cancel"}&&actions[2]==R::Open,"the independent NPC menu adds Salvage beside its existing native Trade action");
    R::observedPage.store(-1);R::Open();
    Check(!R::open.load()&&R::observedPage.load()==-1&&uiQueue.size()==1,"native menu action defers panel work until an SDK UI callback");
    *TownVendor::At<unsigned*>(0x2a48760)=0;DrainUi();
    Check(R::open.load()&&R::observedPage.load()==8&&!R::bindingCapture,"opening Scrap learns its actual bound page before any item interaction without retaining a widget pointer");
    const auto beforeRelease=widgetReleases;R::Monitor(&context,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));
    Check(widgetReleases>=beforeRelease+2,"each recurring UI check releases its panel/button handles immediately");
    *TownVendor::At<unsigned*>(0x2a48760)=1;
    bindingMissing=true;R::Open();DrainUi();Check(!R::open.load()&&!shown,"an unverified grid binding closes Scrap without consuming any items");
    State();shown=false;R::Open();R::Reset();DrainUi();Check(!shown&&!R::open.load(),"leaving the game cancels a queued Scrap opening");
    State();shown=false;uiQueueFails=true;R::Open();Check(!shown&&!R::open.load()&&uiQueue.empty(),"an unavailable UI queue opens no panel and changes no items");
    State();
    {R::CaptureScope capture;R::BindPlayer(sideGrid.data(),&player);Check(capture.Page()==-1,"another grid's bind cannot identify or authorize the Scrap page");}
    State();world={Item(1,"cap",Items::ItemContainer::Inventory,0),Item(99,"tsc",Items::ItemContainer::CustomPage,6)};
    ItemInteractions::ItemInteractionEvent activate{};activate.structSize=ItemInteractions::ItemInteractionEventSize;activate.player=55;activate.item=10001;
    activate.container=Items::ItemContainer::Inventory;activate.inventoryPage=0;activate.modifiers=ItemInteractions::ModifierBit(ItemInteractions::Modifier::Control);
    Check(R::Interaction(&context,&activate,nullptr)==ItemInteractions::Decision::Consume&&moves==0&&gameQueue.size()==1,"Ctrl inventory input queues one explicit owned-page move before the ambiguous legacy route");
    Drain();Check(moves==1&&world[0].inventoryPage==8&&world[1].inventoryPage==6&&R::observedPage.load()==8,"Ctrl moves to Scrap while an occupied legacy page remains independent");
    activate.container=Items::ItemContainer::CustomPage;activate.inventoryPage=8;
    Check(R::Interaction(&context,&activate,nullptr)==ItemInteractions::Decision::Consume,"Ctrl-click out of Scrap selects the explicit inventory destination");
    Drain();Check(world[0].container==Items::ItemContainer::Inventory&&world[1].inventoryPage==6,"Ctrl return preserves the other page");
    activate.container=Items::ItemContainer::Inventory;activate.inventoryPage=0;activate.modifiers=0;physicalControl=true;
    Check(R::Interaction(&context,&activate,nullptr)==ItemInteractions::Decision::Consume,"physical Ctrl queues an owned transfer when event modifiers omit it");Drain();physicalControl=false;
    activate.container=Items::ItemContainer::CustomPage;activate.inventoryPage=8;
    Check(R::Interaction(&context,&activate,nullptr)==ItemInteractions::Decision::Consume,"ordinary use of staged items is blocked");
    activate.inventoryPage=6;activate.modifiers=ItemInteractions::ModifierBit(ItemInteractions::Modifier::Control);
    Check(R::Interaction(&context,&activate,nullptr)==ItemInteractions::Decision::Continue&&gameQueue.empty(),"another plugin page's Ctrl input is never claimed");
    activate.modifiers=0;Check(R::Interaction(&context,&activate,nullptr)==ItemInteractions::Decision::Continue,"another plugin page's ordinary input stays untouched");
    State();GridFixture();
    R::nextPut=ForeignCursor;R::nextTake=ForeignCursor;foreignGridCalls=0;
    R::Cell foreignCell{1,1};
    Check(R::Put(sideGrid.data(),&foreignCell)&&R::Take(sideGrid.data(),&foreignCell)&&foreignGridCalls==2&&gameQueue.empty(),"both native cursor methods delegate every other inventory grid unchanged");
    const unsigned size=10;const unsigned char ownPage=8;
    std::memcpy(boundGrid.data()+0x628,&size,4);std::memcpy(boundGrid.data()+0x62c,&size,4);std::memcpy(boundGrid.data()+0x630,&ownPage,1);
    R::Cell cell{0,0};world={Item(200,"tsc",Items::ItemContainer::Cursor,-1),Item(201,"isc",Items::ItemContainer::CustomPage,6)};
    world[1].x=0;world[1].y=0;
    Check(R::Put(boundGrid.data(),&cell)&&cursorMoves==0&&gameQueue.size()==1,"native grid drop queues the explicit page-handle cursor API without overlays");
    Drain();Check(cursorMoves==1&&world[0].inventoryPage==8&&world[1].inventoryPage==6&&!R::routingFault.load(),"cursor drop is visible on the bound page while the same cell in another page remains unchanged");
    Check(R::Take(boundGrid.data(),&cell),"native pickup queues only the item on the bound page");Drain();
    Check(world[0].container==Items::ItemContainer::Cursor&&world[1].inventoryPage==6,"cursor pickup cannot take the other plugin's same-cell item");
    placementFails=true;Check(R::Put(boundGrid.data(),&cell),"a placement can be requested while the cursor is occupied");Drain();
    Check(world[0].container==Items::ItemContainer::Cursor&&!R::busy.load(),"refused cursor drop keeps the existing cursor item");placementFails=false;
    cell={9,9};Check(R::Put(boundGrid.data(),&cell),"bottom-right native grid cell routes independently of pixel geometry");world[0].runtimeId++;Drain();
    Check(cursorMoves==2&&world[0].container==Items::ItemContainer::Cursor,"changed cursor identity cancels before mutation");
    R::open.store(false);Check(!R::Put(boundGrid.data(),&cell)&&gameQueue.empty(),"a closed owned grid never falls through to legacy page six");
    State();world={Item(205,"cap"),Item(206,"isc",Items::ItemContainer::CustomPage,6)};world[0].x=2;world[0].y=2;cell={3,3};
    Check(R::Take(boundGrid.data(),&cell),"a multi-cell item can be picked up from an occupied cell away from its origin");Drain();
    Check(world[0].container==Items::ItemContainer::Cursor&&world[1].inventoryPage==6,"multi-cell pickup preserves the foreign page");
    State();world={Item(207,"tsc",Items::ItemContainer::Cursor,-1),Item(208,"isc",Items::ItemContainer::CustomPage,6)};cell={0,0};misrouteCursor=true;
    Check(R::Put(boundGrid.data(),&cell),"mismatched placement can be reported by the backend fixture");Drain();
    Check(R::routingFault.load()&&R::observedPage.load()==8,"a reported move onto another page never changes Scrap's bound page");
    R::Projection rejectedProjection;Check(!R::GetProjection(207,rejectedProjection),"a failed routing postcondition removes its prepared client placement token");
    R::merchantId.store(merchant.id);R::Monitor(&context,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));
    Check(!shown&&gameQueue.empty()&&moves==0&&world.size()==2,"routing failure closes Scrap without scanning or returning another plugin's page");
    State();
    auto canonical=Item(300,"tsc");auto unseeded=canonical;unseeded.itemSeed=0;unseeded.generationSeed=0;
    Check(!R::SameItem(unseeded,canonical),"the prior same-side seed comparison reproduces rejection of the observed client/server seed pair");
    Check(R::MatchesClientSnapshot(unseeded,canonical),"an unreplicated zero client seed does not reject the canonical game-side item");
    auto cursorClient=unseeded,cursorServer=canonical;cursorClient.container=cursorServer.container=Items::ItemContainer::Cursor;
    cursorClient.inventoryPage=-1;cursorServer.inventoryPage=0;cursorClient.x=0;cursorClient.y=0;cursorServer.x=5;cursorServer.y=3;
    Check(R::MatchesClientSnapshot(cursorClient,cursorServer),"the same actual cursor item can retain different previous storage cells on the client and server");
    cursorClient.runtimeId++;Check(!R::MatchesClientSnapshot(cursorClient,cursorServer),"ignoring a cursor item's obsolete cell never ignores its runtime identity");
    unseeded.itemSeed=canonical.itemSeed+1;Check(!R::MatchesClientSnapshot(unseeded,canonical),"a known nonzero seed mismatch still rejects the transfer");
    unseeded=canonical;unseeded.itemSeed=0;unseeded.quantity++;Check(!R::MatchesClientSnapshot(unseeded,canonical),"unknown client seed cannot hide a changed quantity or source snapshot");
    State();world={Item(301,"tsc"),Item(302,"isc",Items::ItemContainer::CustomPage,6)};world[0].x=0;world[0].y=0;world[1].x=0;world[1].y=0;
    canonical=world[0];ClientFixture(canonical);R::nextClientPlace.store(NativeClientPlace);
    previousClientLookup=TownVendor::clientUnit;TownVendor::clientUnit=NativeClientLookup;
    R::TrackProjection(canonical,0,0,true);
    R::ClientPlace(0,0,6,&player,nativeClientItem.data());
    Check(lastClientPage==8&&clientGridPages[301]==8,"the legacy page-six packet is corrected before native record lookup and grid attachment for this owned item");
    R::ClientPlace(0,0,0,&player,nativeClientItem.data());Check(lastClientPage==0,"ordinary inventory updates are delegated unchanged");
    R::ClientPlace(0,0,6,&gheed,nativeClientItem.data());Check(lastClientPage==6,"another player's client update is never redirected");
    R::TrackProjection(canonical,0,0,true);const unsigned wrongSeed=999;std::memcpy(nativeClientData.data()+0x10,&wrongSeed,4);
    R::ClientPlace(0,0,6,&player,nativeClientItem.data());Check(lastClientPage==6,"a known mismatched client seed cannot borrow the Scrap projection");
    nativeClientData.fill(0);R::TrackProjection(canonical,0,0,true);R::ClientPlace(1,0,6,&player,nativeClientItem.data());Check(lastClientPage==6,"an unexpected update position cannot reuse a confirmed projection");
    R::UntrackProjection(301);R::ClientPlace(0,0,6,&player,nativeClientItem.data());Check(lastClientPage==6,"an untracked Grail or other custom-page item stays on its own page");
    R::TrackProjection(canonical,0,0,true);R::ClientPlace(0,0,6,&player,nativeClientItem.data());
    world[0].inventoryPage=6;R::ClientPlace(0,0,6,&player,nativeClientItem.data());Drain();DrainUi();
    R::Projection transferred;
    Check(lastClientPage==6&&!R::GetProjection(301,transferred)&&world[0].inventoryPage==6,"a later transfer to a foreign page cannot inherit or replay the previous Scrap destination");
    State();R::observedPage.store(6);world={Item(305,"tsc",Items::ItemContainer::CustomPage,6)};world[0].x=0;world[0].y=0;ClientFixture(world[0]);
    R::TrackProjection(world[0],0,0,true);R::ClientPlace(0,0,6,&player,nativeClientItem.data());
    Check(lastClientPage==6&&gameQueue.empty(),"when Scrap itself owns the legacy slot, the normal client page is retained without resyncing");
    State();world={Item(303,"tsc"),Item(304,"isc",Items::ItemContainer::CustomPage,6)};world[0].x=0;world[0].y=0;world[1].x=0;world[1].y=0;
    ClientFixture(world[0]);aliasClientPages=true;
    Check(R::Queue({R::Kind::Synchronize,TownVendor::generation.load(),R::epoch.load(),55,{}}),"opening can queue a game-side inventory resynchronization");Drain();
    Check(!repairedClientItems.contains(303)&&world[0].inventoryPage==8,"game synchronization learns only authoritative ownership before the UI repair");
    DrainUi();Check(repairedClientItems.contains(303)&&clientGridPages[303]==8&&!repairedClientItems.contains(304)&&world[1].inventoryPage==6,"saved Scrap items receive a complete native client placement while an occupied foreign page remains untouched");
    R::Projection projection;Check(R::GetProjection(303,projection)&&projection.item.itemSeed==world[0].itemSeed,"client repair keeps the authoritative saved seed and page ownership");
    R::nextCellItem.store(ForeignCell);R::nextActivate=ForeignActivate;foreignGridCalls=0;
    Check(R::CellItem(sideGrid.data(),&cell)==&gheed,"other native grids keep their original cell lookup");
    R::Activate(sideGrid.data(),cell);
    Check(foreignGridCalls==2,"other native activation paths delegate unchanged");
    State();world={Item(310,"cap",Items::ItemContainer::Cursor,-1),Item(311,"isc",Items::ItemContainer::CustomPage,6)};
    world[1].x=4;world[1].y=5;ClientFixture(world[0]);aliasClientPages=true;cell={4,5};
    // Slot32 runs before the loader can consume ordinary activation or run its legacy cursor route.
    R::Activate(boundGrid.data(),cell);
    Check(gameQueue.size()==1&&cursorMoves==0,"by-value activation cell reaches the explicit Scrap cursor route before loader fallback");
    Drain();DrainUi();
    Check(world[0].inventoryPage==8&&nativeClientData[0x55]==8&&world[1].inventoryPage==6,"direct drop commits the owned page and completes its native client placement");
    cell={5,6};
    Check(R::CellItem(boundGrid.data(),&cell)==nativeClientItem.data(),"native selection finds a projected multi-cell item by its occupied cell");
    const unsigned char foreignPage=6;std::memcpy(nativeClientData.data()+0x55,&foreignPage,1);
    Check(R::CellItem(boundGrid.data(),&cell)==nullptr,"selection never returns an item whose client copy belongs to a different page");
    const unsigned char actualPage=8;std::memcpy(nativeClientData.data()+0x55,&actualPage,1);
    auto overlap=world[0];overlap.runtimeId=312;R::TrackProjection(overlap,4,5);
    Check(R::CellItem(boundGrid.data(),&cell)==nullptr,"ambiguous native cell occupancy fails closed");R::UntrackProjection(312);
    Check(R::CellItem(boundGrid.data(),&cell)!=nullptr,"visible item has native selection before activation");
    R::Activate(boundGrid.data(),cell);Check(gameQueue.size()==1,"ordinary activation queues pickup despite the item-use listener consuming non-Ctrl use");
    Drain();Check(world[0].container==Items::ItemContainer::Cursor&&world[1].inventoryPage==6,"mouse pickup retrieves the canonical item and leaves an occupied foreign page untouched");
    Check(R::CellItem(boundGrid.data(),&cell)==nullptr,"a removed projection cannot remain selectable after pickup");
    R::Activate(boundGrid.data(),cell);Drain();DrainUi();
    Check(world[0].container==Items::ItemContainer::CustomPage&&world[0].x==5&&world[0].y==6,"normal activation can drop the picked item back with distinct x/y coordinates");
    physicalControl=true;R::Activate(boundGrid.data(),cell);Drain();physicalControl=false;
    Check(world[0].container==Items::ItemContainer::Inventory&&world[1].inventoryPage==6,"Ctrl activation returns a staged item by owned existing-item move without legacy fallback");
    cell={-1,0};R::Activate(boundGrid.data(),cell);Check(gameQueue.empty(),"out-of-grid activation cannot transfer an item");

    R::open.store(false);R::Activate(boundGrid.data(),cell);
    Check(R::CellItem(boundGrid.data(),&cell)==nullptr&&gameQueue.empty(),"closed Scrap neither selects nor sends a mouse drop to the legacy path");
    TownVendor::clientUnit=previousClientLookup;
    State();Inventory::ItemTypeFourCC ordinary=Inventory::MakeItemTypeFourCC("armo");
    const Inventory::ItemPolicyRequest restore{.structSize=Inventory::ItemPolicyRequestSize,.matchingItemTypeCount=1,.matchingItemTypes=&ordinary};
    R::open.store(false);R::busy.store(true);
    Check(R::Policy(&context,&restore,nullptr)==Inventory::ItemPolicyDecision::Allow,"a closed or busy panel cannot reject SDK rollback or saved-page recovery placement");
    State();world={Item(2,"cap"),Item(3,"ssd"),Item(4,"rt1"),Item(5,"cap",Items::ItemContainer::CustomPage,9),Item(119,"d01")};
    const SharedEvents::UiMessageEvent message{.structSize=SharedEvents::UiMessageEventSize,.target="PanelManager",.command="OpenPanel",.text="MadMikeTownVendorScrapBatch"};
    Check(R::Message(&context,&message,nullptr)==SharedEvents::UiMessageAction::Consume&&R::busy.load()&&transactions==0,"Scrap button queues one batch on the game thread");
    R::Message(&context,&message,nullptr);Check(gameQueue.size()==1,"double-click cannot queue a second destructive batch");
    Drain();Check(transactions==2&&!R::busy.load()&&world.size()==5,"one click processes each matching input independently");
    Check(std::any_of(world.begin(),world.end(),[](const auto& i){return i.runtimeId==4;})&&std::any_of(world.begin(),world.end(),[](const auto& i){return i.runtimeId==5;}),"quest inputs and another plugin's custom page stay untouched");
    Check(std::any_of(world.begin(),world.end(),[](const auto& i){return i.runtimeId==119&&i.container==Items::ItemContainer::CustomPage&&i.inventoryPage==8;}),"a mixed batch processes matching items while retaining unmatched items in Scrap");
    State();R::settings.rules[0].failure=10000;world={Item(6,"cap")};world[0].quantity=42;world[0].socketedItemCount=2;
    R::Message(&context,&message,nullptr);Drain();Check(transactions==1&&world.empty()&&inputQuantity==42&&destroyContents==1,"failed roll always destroys the entire input and socket contents with zero rewards");
    R::settings.rules[0].failure=0;
    State();world={Item(7,"cap"),Item(8,"ssd")};refusedInputs.insert(7);
    R::Message(&context,&message,nullptr);Drain();Check(transactions==1&&std::any_of(world.begin(),world.end(),[](const auto& i){return i.runtimeId==7;}),"one placement failure retains that item and does not prevent other inputs from processing");
    State();for(unsigned i=20;i<90;++i)world.push_back(Item(i,"cap"));
    R::Message(&context,&message,nullptr);Drain();Check(transactions==70,"a batch larger than 64 inputs uses independent bounded SDK transactions");
    State();world={Item(90,"cap")};R::Message(&context,&message,nullptr);world[0].quantity++;
    Drain();Check(transactions==0&&world.size()==1&&!R::busy.load(),"an item changed after the click is retained without consuming it");
    State();world={Item(91,"cap")};R::Message(&context,&message,nullptr);TownVendor::generation.fetch_add(1);
    Drain();Check(transactions==0&&world.size()==1,"a stale game-session batch never consumes an item");
    State();world={Item(92,"cap")};R::Message(&context,&message,nullptr);R::epoch.fetch_add(1);R::busy.store(true);
    Drain();Check(transactions==0&&R::busy.load(),"a stale panel request cannot clear a newer panel's busy state");
    State();world={Item(93,"cap")};queueFails=true;
    R::Message(&context,&message,nullptr);Check(transactions==0&&world.size()==1&&!R::busy.load()&&R::requests.empty(),"unavailable authoritative queue leaves all items untouched and releases the button");
    State();world={Item(94,"cap")};R::observedPage.store(-1);
    R::Message(&context,&message,nullptr);Check(gameQueue.empty()&&!R::busy.load(),"unknown native page numbers never authorize consuming other pages");
    State();world={Item(95,"cap")};R::LevelChanged(2);Drain();
    Check(!shown&&!R::open.load()&&moves==1&&world[0].container==Items::ItemContainer::Inventory,"leaving town closes Scrap and queues recovery rather than scrapping");
    State();world={Item(96,"cap")};shown=false;placementFails=true;
    R::merchantId.store(merchant.id);R::Monitor(&context,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));Drain();
    Check(world.size()==1&&world[0].container==Items::ItemContainer::CustomPage&&!R::open.load(),"full-inventory recovery leaves items on the protected saved page");
    State();Inventory::ItemTypeFourCC quest=Inventory::MakeItemTypeFourCC("ques");
    const Inventory::ItemPolicyRequest policy{.structSize=Inventory::ItemPolicyRequestSize,.matchingItemTypeCount=1,.matchingItemTypes=&quest};
    Check(R::Policy(&context,&policy,nullptr)==Inventory::ItemPolicyDecision::Allow,"page policy permits quest-item staging while recipe matching still protects it from processing");
    std::ifstream act1(std::filesystem::path(__FILE__).parent_path()/"fixtures/salvage-transactions.toml",std::ios::binary);
    const std::string example(std::istreambuf_iterator<char>(act1),{});std::string templateError;
    Check(S::Parse(example,R::settings,templateError)&&R::settings.rules.size()==4,"the transaction regression fixture parses as four ordered rules");
    State();world={Item(100,"tsc"),Item(101,"isc"),Item(102,"vps"),Item(103,"yps")};
    R::Message(&context,&message,nullptr);Drain();
    Check(transactions==4&&world.size()==6,"one mixed batch independently processes both scrolls, failed stamina and a multi-reward antidote");
    Check(std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("r01");})==3
        &&std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("gcv");})==2
        &&std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("gcg");})==1,"the four recipes produce the exact combined quantities and kinds");
    State();world={Item(104,"yps")};R::Message(&context,&message,nullptr);Drain();
    Check(transactions==1&&world.size()==4&&std::all_of(world.begin(),world.end(),[](const auto& i){return i.inventoryPage==8&&R::IsReward(i);}),"one antidote atomically produces four protected rewards on Scrap");
    Check(std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("r01");})==2
        &&std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("gcv");})==1
        &&std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("gcg");})==1,"multi-output example gives two El runes, one chipped amethyst and one chipped emerald");
    R::Message(&context,&message,nullptr);Drain();Check(transactions==1&&world.size()==4,"another batch does not scrap the four generated rewards");
    State();world={Item(105,"yps")};rewardSlots=3;R::Message(&context,&message,nullptr);Drain();
    Check(transactions==0&&world.size()==1&&world[0].code==Code("yps"),"insufficient room for the four rewards keeps the antidote intact");
    const auto previousSettings=R::settings;
    {const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    const auto lotteryText=TownVendor::RecipeFile::Read(source/"presets/mod.curator");
    Check(S::Parse(lotteryText,R::settings,templateError),"runtime loads mod lottery preset");
    Check(S::ValidateLottery(package/"lottery-mod",R::settings.lottery,R::definitions,templateError),"runtime resolves exact reward records before the exchange");
    auto& lottery=R::settings.lottery;auto prize=lottery.modes[1].pools[5].groups[0].prizes[0];
    lottery.failure=0;lottery.modes.resize(1);auto& mode=lottery.modes[0];mode.counts={1};mode.pools.resize(1);mode.pools[0].groups.resize(1);mode.pools[0].groups[0].prizes={prize};
    State();world={Item(10001,"cap")};world[0].handle=2001;world[0].quality=Items::Quality::Unique;
    placementFails=true;onGame=true;bool failed=false;const auto input=world[0];
    Check(!R::ProcessItem(55,input,failed)&&R::pendingRolls.size()==1,"technical placement failure retains input and caches rolled batch");
    const auto pending=R::pendingRolls[0].roll.rewards;
    Check(!R::ProcessItem(55,input,failed)&&R::pendingRolls.size()==1&&R::pendingRolls[0].roll.rewards[0].record==pending[0].record,"retry reuses pending reward instead of rerolling");
    placementFails=false;Check(R::ProcessItem(55,input,failed)&&R::pendingRolls.empty()&&world.size()==1,"successful retry commits once and clears pending roll");
    Check(lastRecord==prize.nativeRecord&&lastFlags==Items::ItemCreateFlagBit(Items::ItemCreateFlag::AllowDuplicateUnique),"native creation requests compiled exact unique and permits repeated lottery wins");
    Check(!R::ProcessItem(55,world[0],failed),"lottery-created output cannot be immediately scrapped again");
    onGame=false;R::settings=previousSettings;}
    ActionCases(&context,message);
    Check(nativeWidgetMutations==0,"no Scrap path changes native inventory geometry, visibility or enabled state");
    Check(gameThreadLocalPlayerQueries==0,"cursor transfers, Ctrl moves, batch processing and close recovery use the captured UI player handle without calling the UI-only lookup on the game thread");
    R::ready.store(false);R::Reset();TownVendor::owner=previousOwner;
}
}
