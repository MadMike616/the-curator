#pragma once
#include "market_tooltip_fixtures.h"
namespace MarketTests {
namespace M=TownVendor::Market;namespace R=TownVendor::MarketRuntime;using namespace D2RL;
#include "market_search_cases.h"
std::vector<Items::ItemInfo> world;bool failMoves{},failExchange{},faultExchangeAfterCommit{};unsigned commits{},exchanges{},nextId{5000};
bool returnedSaleInput{};
void __fastcall IgnoreMarketPlacement(unsigned short,unsigned short,unsigned char,void*,void*) noexcept {}
Items::ItemInfo Item(unsigned id,const char* code,Items::ItemContainer container,int page=0,unsigned quantity=1) {
    Items::ItemInfo item{};item.structSize=Items::ItemInfoSize;item.handle=item.runtimeId=id;TownVendor::PackItemCode(code,item.code);item.container=container;item.inventoryPage=page;
    item.quality=Items::Quality::Normal;item.quantity=static_cast<int>(quantity);item.generationSeed=id+5;item.itemSeed=id+10;item.qualityRecordId=-1;return item;
}
Items::Result __cdecl Get(const PluginContext*,ItemHandle id,Items::ItemInfo* out) noexcept {
    for(const auto& item:world)if(item.handle==id){*out=item;return Items::Result::Success;}return Items::Result::StaleHandle;
}
GameRules::Result __cdecl Maximum(const PluginContext*,ItemHandle,unsigned* out) noexcept {*out=6;return GameRules::Result::Success;}
Items::Result __cdecl Destroy(const PluginContext*,PlayerHandle,ItemHandle id,Items::SocketedItemPolicy) noexcept {
    const auto size=world.size();std::erase_if(world,[&](const auto& item){return item.handle==id;});return size!=world.size()?Items::Result::Success:Items::Result::StaleHandle;
}
Items::Result __cdecl Details(const PluginContext*,ItemHandle,Items::ItemDetails* out,Items::ItemStatValue* values,unsigned capacity) noexcept {
    out->flags=0;out->statCount=2;if(capacity>=2){values[0]={17,0,15,0};values[1]={21,0,20,0};}return Items::Result::Success;
}
Inventory::Result __cdecl Enumerate(const PluginContext*,PlayerHandle,const Inventory::ItemFilter* filter,Inventory::ItemCallback fn,void* token) noexcept {
    for(const auto& item:world)if(filter->containerMask&Items::ContainerBit(item.container))if(fn(TownVendor::owner,&item,token)==Inventory::IterationAction::Stop)break;return Inventory::Result::Success;
}
Items::Result __cdecl Move(const PluginContext*,const Items::ExistingItemTransaction* transaction,Items::ExistingItemTransactionResult* result) noexcept {
    if(failMoves)return Items::Result::Conflict;auto stagedWorld=world;std::set<ItemHandle> seen;
    for(unsigned i=0;i<transaction->operationCount;++i) {
        const auto& op=transaction->operations[i];if(!seen.insert(op.item).second)return Items::Result::InvalidArgument;
        auto item=std::find_if(stagedWorld.begin(),stagedWorld.end(),[&](const auto& v){return v.handle==op.item;});if(item==stagedWorld.end())return Items::Result::StaleHandle;
        if(op.kind==Items::ExistingItemOperationKind::Debit) {if(op.debit.quantity>=static_cast<unsigned>(item->quantity))return Items::Result::InvalidArgument;item->quantity-=static_cast<int>(op.debit.quantity);}
        else if(op.kind==Items::ExistingItemOperationKind::Move){item->container=op.move.destination.container;item->inventoryPage=item->container==Items::ItemContainer::CustomPage?(op.move.destination.customPageHandle==R::stockPage?11:12):0;}
        else return Items::Result::Unsupported;
    }
    world=std::move(stagedWorld);++commits;result->committedOperationCount=transaction->operationCount;return Items::Result::Success;
}
Items::Result __cdecl Exchange(const PluginContext*,const Items::Transaction* tx,Items::TransactionResult* result) noexcept {
    if(failExchange)return Items::Result::Conflict;
    const auto original=std::find_if(world.begin(),world.end(),[&](const auto& item){return item.handle==tx->inputs[0].item;});if(original==world.end())return Items::Result::StaleHandle;
    Check(tx->inputCount==1&&tx->outputCount<=60&&(original->inventoryPage==12||(returnedSaleInput&&original->container==Items::ItemContainer::Inventory)),"sale payment consumes only this character's exact original item");world.erase(original);
    for(unsigned i=0;i<tx->outputCount;++i){const auto& spec=tx->outputs[i];auto item=Item(nextId++,"r01",Items::ItemContainer::Inventory);item.code=spec.code;item.generationSeed=spec.generationSeed;item.itemSeed=spec.itemSeed;
        world.push_back(item);tx->outputItems[i]=item.handle;}
    ++exchanges;result->outputCount=tx->outputCount;return faultExchangeAfterCommit?Items::Result::CallbackFault:Items::Result::Success;
}
std::uint16_t __fastcall UiStringId(const D2RL::Reimplementations::StringView* text,std::uint16_t) noexcept {const auto key=std::string_view(text->data,text->size);return key=="MadMikeMarketSaleNotification"?2:key=="MadMikeMarketWatchNotification"?3:key=="MadMikeMarketMissingPayment"?4:key=="MadMikeMarketDurability"?5:key=="ItemStats1h"?6:key=="ItemStats1d"?7:key=="ItemStats1i"?8:key=="ItemStats1l"?9:1;}
const char* __fastcall UiStringText(std::uint16_t id) noexcept {return id==2?"[Market] Sold: {item}. Collect payment in My Listings.":id==3?"[Market] {item}: {count} new matching offers.":id==4?"Missing from your main inventory: {items}.":id==5?"Durability: {current} of {maximum}":id==6?"Defense: %d":id==7?"Durability: %i of %i":id==8?"Quantity: %d of %d":id==9?"One-Hand Damage: %d to %d":"Market";}
using WR=Widgets::Result;
#include "market_traits_cases.h"
WR __cdecl UiPanel(const PluginContext*,const char*,Widgets::WidgetHandle* out) noexcept {*out=1;return WR::Success;}
std::map<Widgets::WidgetHandle,std::string> inputText;
std::map<std::string,Widgets::WidgetHandle> nameHandles;
std::map<Widgets::WidgetHandle,bool> visibleFlags;
unsigned focusedField{};
unsigned dropdownIndex{};
WR __cdecl UiDropdown(const PluginContext*,Widgets::WidgetHandle,unsigned* out) noexcept {*out=dropdownIndex;return WR::Success;}
WR __cdecl UiFind(const PluginContext*,Widgets::WidgetHandle,const char* name,Widgets::WidgetHandle* out) noexcept {
    if(std::string_view(name).starts_with("name")||std::string_view(name).starts_with("edge")||std::string_view(name).starts_with("row")){const auto [at,inserted]=nameHandles.emplace(name,static_cast<Widgets::WidgetHandle>(100+nameHandles.size()));(void)inserted;*out=at->second;}
    else *out=std::string_view(name)=="selection"?90:std::string_view(name)=="ask"?3:std::string_view(name)=="payment"?4:std::string_view(name)=="search"?5:2;return WR::Success;
}
WR __cdecl UiFlag(const PluginContext*,Widgets::WidgetHandle,bool) noexcept {return WR::Success;}
WR __cdecl UiVisible(const PluginContext*,Widgets::WidgetHandle h,bool value) noexcept {visibleFlags[h]=value;return WR::Success;}
WR __cdecl UiText(const PluginContext*,Widgets::WidgetHandle h,const char* value) noexcept {inputText[h]=value;return WR::Success;}
WR __cdecl UiClear(const PluginContext*,Widgets::WidgetHandle h) noexcept {inputText[h].clear();return WR::Success;}
WR __cdecl UiState(const PluginContext*,Widgets::WidgetHandle h,Widgets::State* state) noexcept {state->visible=state->enabled=true;state->focused=h==(focusedField==1?5u:focusedField==2?3u:0u);return WR::Success;}
std::string inputRead="Cap";
WR __cdecl UiInput(const PluginContext*,Widgets::WidgetHandle,char* out,unsigned capacity,unsigned*) noexcept {if(capacity<=inputRead.size())return WR::BufferTooSmall;std::memcpy(out,inputRead.c_str(),inputRead.size()+1);return WR::Success;}
unsigned focusCalls{};
WR __cdecl UiFocus(const PluginContext*,Widgets::WidgetHandle) noexcept {++focusCalls;return WR::Success;}
WR __cdecl UiRelease(const PluginContext*,Widgets::WidgetHandle) noexcept {return WR::Success;}
WR __cdecl UiImage(const PluginContext*,Widgets::WidgetHandle,const char*,const Widgets::Rect*) noexcept {return WR::Success;}
Panels::Result __cdecl UiInfo(const PluginContext*,Panels::RegistrationHandle,Panels::PanelInfo* out) noexcept {out->presentationState=Panels::PresentationState::Open;return Panels::Result::Success;}
Inventory::Result cursorResult=Inventory::Result::NotFound;ItemHandle cursorItem{};
Inventory::Result __cdecl LocalPlayer(const PluginContext*,PlayerHandle* out) noexcept {*out=55;return Inventory::Result::Success;}
Inventory::Result __cdecl Cursor(const PluginContext*,PlayerHandle,ItemHandle* out) noexcept {*out=cursorItem;return cursorResult;}
Threads::Callback gameCallback{},uiCallback{};void* gameToken{},*uiToken{};
Threads::Result __cdecl ScheduleGame(const PluginContext*,Threads::Callback callback,void* token) noexcept {gameCallback=callback;gameToken=token;return Threads::Result::Success;}
Threads::Result __cdecl ScheduleUi(const PluginContext*,Threads::Callback callback,void* token) noexcept {uiCallback=callback;uiToken=token;return Threads::Result::Success;}
#include "market_input_cases.h"
std::uint32_t unsupportedCode{};
unsigned creationFault{};
Items::Result __cdecl CreateItem(const PluginContext*,PlayerHandle,const Items::ItemCreateSpec* spec,ItemHandle* out) noexcept {
    std::uint32_t key{};TownVendor::PackItemCode("key",key);
    if(spec->code==unsupportedCode)return Items::Result::Unsupported;
    if(spec->code!=key&&spec->quantity!=Items::DefaultValue)return Items::Result::Unsupported;
    if(spec->seedMode==Items::SeedMode::Random&&(spec->generationSeed||spec->itemSeed))return Items::Result::InvalidArgument;
    auto item=Item(nextId++,"key",Items::ItemContainer::CustomPage,spec->destination.customPageHandle==100?11:12);
    item.code=spec->code;item.quality=spec->quality;item.qualityRecordId=static_cast<int>(spec->qualityRecordId);item.socketCount=spec->socketCount;item.stateFlags=spec->stateFlags;item.itemLevel=spec->itemLevel;
    if(spec->seedMode==Items::SeedMode::Deterministic){item.generationSeed=spec->generationSeed;item.itemSeed=spec->itemSeed;}
    std::copy(std::begin(spec->prefixIds),std::end(spec->prefixIds),item.prefixIds);std::copy(std::begin(spec->suffixIds),std::end(spec->suffixIds),item.suffixIds);
    if(creationFault==1)item.socketCount=6;if(creationFault==2)item.itemLevel=1;if(creationFault==3)item.stateFlags^=Items::ItemStateEthereal;
    world.push_back(item);*out=item.handle;return Items::Result::Success;
}
unsigned previewCalls{},liveTooltipCalls{};
#include "market_damage_cases.h"
#include "market_layered_cases.h"
#include "market_eligibility_cases.h"
#include "market_generation_cases.h"
#include "market_bundle_cases.h"
#include "market_bundle_render_cases.h"
#include "market_notifications_cases.h"
#include "market_recovery_cases.h"
#include "market_projection_cases.h"
#include "market_community_cases.h"
#include "market_history_cases.h"
#include "market_settlement_cases.h"
#include "market_hover_cases.h"
#include "market_stock_cases.h"
#include "market_compaction_cases.h"
#include "market_comparison_cases.h"
bool heldRanges{};bool HoldRanges() noexcept {return heldRanges;}
std::vector<unsigned> previewFlags;
Items::Result __cdecl Tooltip(const PluginContext*,ItemHandle,char*,unsigned,unsigned*) noexcept {++liveTooltipCalls;return Items::Result::StaleHandle;}
Items::Result __cdecl Preview(const PluginContext*,const Items::ItemPreviewSpec* spec,char* out,unsigned size,unsigned*) noexcept {
    Check(spec->statCount==2&&spec->stats&&spec->stats[0].value==15&&spec->stats[1].value==20,"hover preview uses captured native modifier totals rather than example rolls");
    previewFlags.push_back(spec->flags);if(size<5)return Items::Result::BufferTooSmall;std::memcpy(out,"Item",5);++previewCalls;return Items::Result::Success;
}
Items::Result __cdecl SplashPreview(const PluginContext*,const Items::ItemPreviewSpec* spec,char* out,unsigned size,unsigned*) noexcept {
    Check(spec->flags==0&&spec->statCount==1,"custom splash range endpoints use value previews with exact stat overrides");
    const auto text=TownVendor::MarketDisplay::Tag('3')+std::to_string(spec->stats[0].value)+"% melee splash damage";
    if(size<=text.size())return Items::Result::BufferTooSmall;std::memcpy(out,text.c_str(),text.size()+1);return Items::Result::Success;
}
#include "market_snapshot_cases.h"
inline void QueueRegression(const std::filesystem::path& directory,const std::vector<unsigned char>& member) {
    using namespace TownVendor;
    const auto oldThreads=threads;const auto oldWidgets=widgets;const auto oldPanels=R::panels;const auto oldItems=R::items;const auto oldInventory=R::inventory;
    const auto oldStringId=stringId;const auto oldStringText=stringText;const auto oldCatalog=catalog;const auto oldLocal=localUnit;const auto oldSlot=localSlot;const auto oldUnit=clientUnit;const auto oldOffline=offline;
    const bool wasGame=gameActive.load(),wasInstalled=installed.load();const auto oldTown=ScrapRuntime::currentTown.load();
    const auto oldPlacement=ScrapRuntime::nextClientPlace.load();ScrapRuntime::nextClientPlace=IgnoreMarketPlacement;
    ThreadService ts{};ts.runOnGameThread=ScheduleGame;ts.runOnUiThread=ScheduleUi;threads=&ts;
    WidgetService ws{};ws.findPanel=UiPanel;ws.findWidget=UiFind;ws.setText=UiText;ws.setWidgetVisible=UiFlag;ws.setWidgetEnabled=UiFlag;ws.setTooltipText=UiText;ws.setInputText=UiText;ws.clearInputText=UiClear;ws.getInputText=UiInput;ws.focusWidget=UiFocus;ws.releaseHandle=UiRelease;ws.setImageSprite=UiImage;ws.getWidgetState=UiState;ws.getDropdownSelection=UiDropdown;widgets=&ws;
    PanelService ps{};ps.getPanelInfo=UiInfo;R::panels=&ps;
    InventoryService is{};is.getLocalPlayer=LocalPlayer;is.getCursorItem=Cursor;is.forEachInventoryItem=Enumerate;R::inventory=&is;
    ItemService its{};its.createItem=CreateItem;its.getItemInfo=Get;its.destroyItem=Destroy;its.getItemDetails=Details;its.getItemTooltip=Tooltip;its.getItemPreviewTooltip=Preview;its.executeExistingItemTransaction=Move;R::items=&its;
    stringId=UiStringId;stringText=UiStringText;localUnit=Local;localSlot=Slot;clientUnit=Unit;offline=Offline;catalog.npcClasses[0]=merchant.classId;Points(101,100);
    gameActive=true;installed=true;ScrapRuntime::currentTown=1;R::town=1;R::npcId=merchant.id;R::opened=true;R::ready=true;R::busy=false;R::scheduled=false;
    R::catalog={};R::pendingCatalog=member;R::modDirectory=directory;R::dataDirectory=directory;R::settings.listings=8;R::settings.minimumLife=600;R::settings.maximumLife=1200;R::pageGame=~generation.load();R::stockPage=100;R::escrowPage=101;R::character="QueueTester";R::hardcore=false;R::mode=R::Mode::Buy;R::pageNumber=R::qualityFilter=0;R::search.clear();R::hasSelection=false;world.clear();
    cursorResult=Inventory::Result::NotFound;cursorItem=0;gameCallback=nullptr;uiCallback=nullptr;
    Check(R::Queue()&&gameCallback==R::Work,"SDK NotFound for the empty cursor schedules the first Market game callback");
    gameCallback(owner,gameToken);gameCallback=nullptr;
    Check(!R::busy&&R::view.status=="Ready"&&R::view.rows.size()==8,"first scheduled callback loads the catalog and publishes real offers instead of staying Loading");
    Check(R::pendingCatalog.empty()&&std::all_of(R::view.rows.begin(),R::view.rows.end(),[](const auto& row){return row.item.handle&&row.action&&!row.price.empty();}),"each initial offer has its own native item and exact displayed payment");
    Check(world.empty(),"browsing leaves no generated offer items in the player's inventory or saved custom pages");
    Check(uiCallback==R::Render&&std::filesystem::exists(R::StatePath(false)),"offers are persisted and refresh is scheduled on the UI thread");uiCallback(owner,uiToken);uiCallback=nullptr;
    const auto nativeIdAfterFirst=nextId,previewsAfterFirst=previewCalls;
    for(unsigned poll=0;poll<6;++poll){Check(R::Queue({}, {},true),"unchanged background Market poll schedules normally");gameCallback(owner,gameToken);gameCallback=nullptr;Check(world.empty(),"background snapshots leave no generated gameplay items");uiCallback(owner,uiToken);uiCallback=nullptr;}
    Check(nextId==nativeIdAfterFirst&&previewCalls==previewsAfterFirst,"unchanged background polls create neither gameplay items nor temporary native tooltip items");
    const auto superiorCount=static_cast<unsigned>(std::count_if(R::view.rows.begin(),R::view.rows.end(),[](const auto& row){return row.item.quality==Items::Quality::Superior;}));
    Check(previewCalls==8+superiorCount,"all stock receives a native preview and Superior items also resolve their exact modifier body");
    {const auto originalRanges=R::rangeHeld;R::rangeHeld=HoldRanges;R::nextPoll=GetTickCount64()+5000;previewFlags.clear();heldRanges=true;
    R::Monitor(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));
    Check(previewFlags.size()==8-superiorCount&&std::all_of(previewFlags.begin(),previewFlags.end(),[](auto flags){return flags==Items::ItemPreviewShowStatRanges;}),"Ctrl uses native ranges for ordinary items and the exact cached Superior variant without a game poll");
    previewFlags.clear();heldRanges=false;R::Monitor(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));
    Check(previewFlags.empty(),"releasing Ctrl reuses already formatted immutable value tooltips without making new native display items");
    Check(!gameCallback&&world.empty(),"range toggling creates no gameplay stock or inventory transaction");R::rangeHeld=originalRanges;}
    Check(liveTooltipCalls==0,"Buy never resolves a destroyed stock handle against a live client item");
    {SharedEvents::UiMessageEvent changed{};changed.structSize=SharedEvents::UiMessageEventSize;changed.target="MadMikeCuratorMarket";changed.command="Quality";changed.text=nullptr;
    dropdownIndex=8;R::hasSelection=true;R::pageNumber=3;
    Check(R::Message(owner,&changed,nullptr)==SharedEvents::UiMessageAction::Consume&&R::qualityFilter==8&&R::pageNumber==0&&!R::hasSelection,"native dropdown's binary event selects Crafted directly and resets page/selection");
    dropdownIndex=999;R::Message(owner,&changed,nullptr);Check(R::qualityFilter==8,"invalid dropdown indexes leave the active filter unchanged");
    R::qualityFilter=0;gameCallback=nullptr;{std::lock_guard lock(R::workMutex);R::jobs.clear();R::scheduled=false;}R::busy=false;}
    const auto first=R::view.rows.front();const auto stored=M::Load(R::StatePath(false),R::catalog);
    const auto* entry=M::FindEntry(R::catalog,stored.listings.front().entry);const auto recreated=R::Spec(*entry,stored.listings.front());
    Check(recreated.seedMode==Items::SeedMode::Deterministic&&recreated.generationSeed==first.item.generationSeed&&recreated.itemSeed==first.item.itemSeed&&recreated.quantity==Items::DefaultValue,"repeat offers use the actual saved native seed pair and leave non-stack quantities at their default");
    R::selected=first;R::hasSelection=true;
    Check(R::Queue("buy"),"an explicit purchase is queued separately from browsing");gameCallback(owner,gameToken);gameCallback=nullptr;
    Check(R::view.status=="Failed"&&world.empty()&&R::view.rows.size()==8,"an unpaid purchase retains visible rows, no delivery and no temporary stock, including the exception path");
    unsigned billId=200000;
    for(const auto& bill:stored.listings.front().payment){auto item=Item(billId++,"key",Items::ItemContainer::Inventory,0,bill.quantity);item.code=bill.code;world.push_back(item);}
    Check(R::Queue("buy"),"the reviewed purchase can be retried with its exact payment");gameCallback(owner,gameToken);gameCallback=nullptr;
    const auto expectedUnits=M::Parts(stored.listings.front());
    Check(R::view.status=="Purchased"&&world.size()==expectedUnits.size()&&std::all_of(world.begin(),world.end(),[&](const auto& unit){return unit.container==Items::ItemContainer::Inventory&&std::find(expectedUnits.begin(),expectedUnits.end(),R::Fingerprint(unit))!=expectedUnits.end();}),"only a paid transaction delivers every exact offer unit; all other generated previews are destroyed");
    world.clear(); // Start an independent Sell inventory fixture after verifying delivery.
    std::uint32_t tomeCode{},keyCode{};PackItemCode("tbk",tomeCode);PackItemCode("key",keyCode);
    R::displayItems[tomeCode]={"tbk","Tome of Town Portal","ITEMS/misc/book/town_portal_book"};R::displayItems[keyCode]={"key","Key","ITEMS/misc/key/skeleton_key"};R::definitions[tomeCode]={};R::definitions[keyCode]={};
    world.push_back(Item(100000,"tbk",Items::ItemContainer::Inventory));world.push_back(Item(100001,"key",Items::ItemContainer::Inventory));R::mode=R::Mode::Sell;
    auto hidden=Item(100002,"amu",Items::ItemContainer::Inventory);hidden.quality=Items::Quality::Magic;world.push_back(hidden);
    for(const auto& extra:std::array{Item(100003,"d01",Items::ItemContainer::Inventory),Item(100004,"ear",Items::ItemContainer::Inventory),Item(100005,"mvw",Items::ItemContainer::Inventory)})world.push_back(extra);
    Check(R::Queue(),"Sell requests the authoritative inventory");gameCallback(owner,gameToken);gameCallback=nullptr;
    Check(R::view.rows.size()==2&&R::view.rows[0].name=="Tome of Town Portal"&&R::view.rows[1].name=="Key"&&!R::view.rows[0].icon.empty()&&!R::view.rows[1].icon.empty(),"items absent from the pricing catalog still display their localized names and artwork in Sell");
    {R::selected=R::view.rows.front();R::hasSelection=true;const auto before=M::Serialize(M::Load(R::StatePath(false),R::catalog));
    SharedEvents::UiMessageEvent submit{};submit.structSize=SharedEvents::UiMessageEventSize;submit.target="PanelManager";submit.command="OpenPanel";submit.text="MadMikeCuratorMarket/Action";
    inputRead="";R::Message(owner,&submit,nullptr);Check(!gameCallback&&R::hasSelection&&R::view.rows.size()==2,"an empty asking price keeps the Sell list and selection without queueing a failed action");
    inputRead="61 Ist";R::Message(owner,&submit,nullptr);Check(!gameCallback&&M::Serialize(M::Load(R::StatePath(false),R::catalog))==before,"an invalid asking price cannot create a listing or mutate escrow");inputRead="Cap";}
    {const auto before=M::Serialize(M::Load(R::StatePath(false),R::catalog));R::selected={};R::selected.item=hidden;
    Check(R::Queue("list","2 El"),"a stale Sell selection can reach the game-thread validation");gameCallback(owner,gameToken);gameCallback=nullptr;
    Check(R::view.status=="Failed"&&M::Serialize(M::Load(R::StatePath(false),R::catalog))==before&&std::any_of(world.begin(),world.end(),[&](const auto& item){return item.handle==hidden.handle&&item.container==Items::ItemContainer::Inventory;}),"stale unidentified listing is refused before a journal or inventory mutation");}
    R::selected=R::view.rows.front();Check(R::selected.price.empty()&&R::Queue("list","2 El"),"unpriced vendor goods have no suggested rune value but can be listed with a player's own asking price");gameCallback(owner,gameToken);gameCallback=nullptr;
    R::mode=R::Mode::Own;Check(R::Queue(),"My Listings reads the saved escrow");gameCallback(owner,gameToken);gameCallback=nullptr;
    Check(R::view.rows.size()==1&&R::view.rows[0].name=="Tome of Town Portal"&&!R::view.rows[0].icon.empty(),"an unpriced listing retains its base-item icon independently of the valuation catalog");
    {const auto saved=M::Load(R::StatePath(false),R::catalog);const auto listing=std::find_if(saved.listings.begin(),saved.listings.end(),[](const auto& l){return l.player;});Check(listing!=saved.listings.end()&&listing->fair==0&&listing->saleAt==0,"a vendor tome cannot get a simulated rune buyer through the old fallback price");}
    R::mode=R::Mode::Buy;
    cursorResult=Inventory::Result::Success;cursorItem=99;
    Check(!R::Queue()&&!gameCallback&&!R::busy&&R::view.status=="Cursor","a held cursor item prevents trading and displays an actionable state");
    cursorResult=Inventory::Result::Unavailable;cursorItem=0;
    Check(!R::Queue()&&!gameCallback&&!R::busy&&R::view.status=="Failed","unexpected cursor failures display failure rather than endless Loading");
    cursorResult=Inventory::Result::NotFound;Check(R::Queue(),"polling recovers once the cursor is empty");gameCallback(owner,gameToken);gameCallback=nullptr;
    SharedEvents::UiMessageEvent event{};event.structSize=SharedEvents::UiMessageEventSize;event.target="PanelManager";event.command="OpenPanel";event.text="MadMikeCuratorMarket/Row/0";
    Check(R::Message(owner,&event,nullptr)==SharedEvents::UiMessageAction::Consume&&R::hasSelection,"registered native PanelManager routing selects an actual displayed offer");
    event.text="OtherPlugin/Panel";Check(R::Message(owner,&event,nullptr)==SharedEvents::UiMessageAction::Continue,"foreign PanelManager commands pass through untouched");
    event.text="MadMikeCuratorMarket/FocusSearch";const auto beforeFocus=focusCalls;
    Check(R::Message(owner,&event,nullptr)==SharedEvents::UiMessageAction::Consume&&uiCallback==R::FocusQueued,"clicking the full search field queues native focus after mouse dispatch");uiCallback(owner,uiToken);uiCallback=nullptr;
    Check(focusCalls==beforeFocus+1,"the native input receives the deferred keyboard focus");
    InputCases();
    {const auto unsupportedId=R::view.rows.front().id;unsupportedCode=R::view.rows.front().item.code;
    const auto realBefore=world;Check(R::Queue(),"unsupported-template replacement uses a read-only browse job");gameCallback(owner,gameToken);gameCallback=nullptr;unsupportedCode=0;
    Check(R::view.status=="Ready"&&R::view.rows.size()==8&&std::all_of(R::view.rows.begin(),R::view.rows.end(),[&](const auto& row){return row.id!=unsupportedId&&row.action&&!row.price.empty();}),"SDK-rejected generated stock is replaced before publication, without Unavailable rows");
    Check(world.size()==realBefore.size()&&std::equal(world.begin(),world.end(),realBefore.begin(),[](const auto& a,const auto& b){return R::Fingerprint(a)==R::Fingerprint(b);}),"replacement removes every temporary preview and preserves paid inventory and player escrow");}
    event.text="MadMikeCuratorMarket/Sell";inputText[3]="old Buy payment";R::Message(owner,&event,nullptr);
    Check(inputText[3].empty()&&inputText[4].empty()&&!R::hasSelection,"Buy to Sell synchronously clears the old payment before the game callback");
    inputText[3]="typed Sell draft";R::PriceFields();Check(inputText[3]=="typed Sell draft","UI polling preserves the player's editable asking draft");
    event.text="MadMikeCuratorMarket/Own";R::Message(owner,&event,nullptr);
    Check(inputText[3].empty()&&inputText[4].empty(),"Sell to My Listings clears the draft and read-only payment");
    event.text="MadMikeCuratorMarket/Buy";R::Message(owner,&event,nullptr);
    if(gameCallback){gameCallback(owner,gameToken);gameCallback=nullptr;}
    event.target="MadMikeCuratorMarket";event.command="Search";event.text=nullptr;R::pageNumber=3;
    Check(R::Message(owner,&event,nullptr)==SharedEvents::UiMessageAction::Consume&&R::search=="Cap"&&R::pageNumber==0&&gameCallback==R::Work,"native input-change events without text payload read the actual textbox and queue a fresh first-page search");
    R::Message(owner,&event,nullptr);Check(R::refreshPending,"typing during an active search retains a refresh request");gameCallback(owner,gameToken);gameCallback=nullptr;
    R::Monitor(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));
    Check(gameCallback==R::Work&&!R::refreshPending,"the next UI tick schedules the latest typed search without waiting for the polling timer");gameCallback(owner,gameToken);gameCallback=nullptr;
    R::Reset();R::ready=false;R::catalog={};R::displayItems.clear();R::definitions.clear();R::pendingCatalog.clear();R::settings={};R::dataDirectory.clear();R::modDirectory.clear();R::npcId=R::town=0;R::view={};world.clear();gameCallback=uiCallback=nullptr;
    ScrapRuntime::nextClientPlace=oldPlacement;threads=oldThreads;widgets=oldWidgets;R::panels=oldPanels;R::items=oldItems;R::inventory=oldInventory;stringId=oldStringId;stringText=oldStringText;catalog=oldCatalog;localUnit=oldLocal;localSlot=oldSlot;clientUnit=oldUnit;offline=oldOffline;gameActive=wasGame;installed=wasInstalled;ScrapRuntime::currentTown=oldTown;merchant.path=player.path=nullptr;
}
inline void Run(const std::filesystem::path& package) {
    const auto oldGenerationRules=std::move(R::generationRules);const auto* oldItemRules=R::itemRules;GameRuleService generationService{};generationService.getMaxSockets=Maximum;R::itemRules=&generationService;
    const auto oldPolicy=std::move(R::eligibility);TownVendor::Scrap::Definitions policyItems;std::string policyError;
    Check(TownVendor::Scrap::ReadDefinitions(package,policyItems,policyError),"Market eligibility loads the same active item ancestry as inventory filtering");R::eligibility=TownVendor::MarketEligibility::Read(package,policyItems);
    R::generationRules=TownVendor::MarketGeneration::Read(package,policyItems);
    GenerationCases(package);
    std::vector<unsigned char> member;const auto ordinary=TownVendor::RecipeFile::Read(package/"full.curator",&member);
    Check(!member.empty()&&ordinary.find("suffix_count")==std::string::npos,"startup extracts ordinary settings without inflating the Market catalog member");
    auto displays=TownVendor::MarketDisplay::Read(package);std::uint32_t tome{},key{};TownVendor::PackItemCode("tbk",tome);TownVendor::PackItemCode("key",key);
    SearchCases(package,displays);
    TraitCases(package);
    DamageCases();
    Check(TownVendor::MarketDisplay::NameColor(TownVendor::MarketDisplay::Tag('8')+"Tir Rune"+TownVendor::MarketDisplay::Tag('0'))=='8',"rune name color follows visible orange text rather than a trailing white reset");
    Check(TownVendor::MarketDisplay::NameColor(TownVendor::MarketDisplay::Tag('0')+"  "+TownVendor::MarketDisplay::Tag('4')+"Stealth"+TownVendor::MarketDisplay::Tag('0')+" (99)")=='4',"runeword name color is preserved across leading whitespace and trailing level/reset colors");

    Check(displays.contains(tome)&&displays.at(tome).icon=="ITEMS/misc/book/town_portal_book"&&displays.contains(key)&&!displays.at(key).icon.empty(),"unpriced tomes and keys have current-mod name keys and HD item artwork");
    Check(TownVendor::MarketDisplay::Plain("\xc3\xbf" "c0Tome")=="Tome","plain widget text removes legacy color escapes");
    Check(TownVendor::MarketDisplay::Plain(TownVendor::MarketDisplay::Tooltip("Modifier\nDefense\nItem name\n"))=="Item name\nDefense\nModifier","native bottom-up tooltip snapshots are displayed with the item name at the top");
    {const auto text=TownVendor::MarketDisplay::Tooltip("\xc3\xbf" "c3Modifier B\nModifier A\n\xc3\xbf" "c0Defense\n\xc3\xbf" "c4Base\nName (99)");
    Check(TownVendor::MarketDisplay::NameColor(text)=='4'&&TownVendor::MarketDisplay::Name(text)=="Name","the name inherits its native gold color before bottom-up lines are reversed");
    Check(text.find("\xee\x81\xbe" "3Modifier A")!=std::string::npos,"each modifier retains its original inherited color after reversal");}
    {using namespace TownVendor::MarketDisplay;
    const std::array<const char*,8> names{"Superior Suwayyah","Holy Fury","Star Dust","Imperial Plate","Wolfhowl","Steelrend","Autumn's Avatar","Neonate's Sallet"};
    const std::array<char,8> colors{'5','2','4','2','4','4','4','4'};
    for(unsigned i=0;i<8;++i){const auto text=TownVendor::MarketDisplay::Tooltip(NativeMarketTooltips[i]);
        Check(Name(text)==names[i]&&NameColor(text)==colors[i],"captured native item names retain their actual gray/set/unique color without visible markers");
        Check(text.find("\xc3\xbf")==std::string::npos&&Plain(text).find("\xee\x81\xbe")==std::string::npos,"native snapshots use only modern style markers and clean plain names");}
    const auto wolf=TownVendor::MarketDisplay::Tooltip(NativeMarketTooltips[4]);Check(wolf.find(Tag('3')+"+2 to Warcries")!=std::string::npos,"real Wolfhowl untagged modifiers inherit blue before reversal");
    Check(TownVendor::MarketDisplay::Tooltip(NativeMarketTooltips[2]).find(Tag('U')+"(182-184)")!=std::string::npos,"extended native range styles survive formatting");}
    auto catalog=M::ParseCatalog(TownVendor::RecipeFile::Inflate(member));
    EligibilityCases(package,catalog);
    BundleCases(package,catalog);
    Check(catalog.entries.size()==10739&&catalog.currencies.size()==43,"Market includes the compiled researched catalog and 43 payment currencies");
    {const auto* snow=M::FindEntry(catalog,"runeword:Runeword239");
    Check(snow&&!snow->automaticQuote&&M::Price(*snow,.5)>3&&M::SuggestedPrice(*snow,.5)==0,"Snowdrop keeps its research band but its explicit no-auto-quote flag prevents the misleading four-Ist suggestion");}
    {using namespace TownVendor::MarketDisplay;std::uint32_t jewel{},colossal{},diamond{},crafting{};TownVendor::PackItemCode("jew",jewel);TownVendor::PackItemCode("cjw",colossal);TownVendor::PackItemCode("gpw",diamond);TownVendor::PackItemCode("je1",crafting);
    std::set<std::string> variants;for(unsigned i=0;i<6;++i)variants.insert(Icon("ITEMS/misc/gem/perfect_diamond",jewel,i));
    Check(variants.size()==6&&!variants.contains("ITEMS/misc/gem/perfect_diamond"),"jewels select all six numbered native jewel sub-sprites instead of the unnumbered diamond");
    Check(Icon("ITEMS/misc/gem/perfect_diamond",colossal,5)==Icon("ITEMS/misc/gem/perfect_diamond",jewel,5),"Colossal Jewels use the same native inventory-index variant family");
    Check(Icon("ITEMS/misc/gem/perfect_diamond",diamond,9)=="ITEMS/misc/gem/perfect_diamond"&&Icon("ITEMS/misc/gem/crafting_jewel",crafting,9)=="ITEMS/misc/gem/crafting_jewel","real diamonds and dedicated crafting-jewel art remain unchanged");
    const auto bounds=ReadSuperiorRanges(package);const auto damage=std::find_if(bounds.begin(),bounds.end(),[](const auto& range){return range.property=="dmg%";});
    Check(damage!=bounds.end()&&damage->low==5&&damage->high==15&&damage->stats.size()==2,"Superior damage bounds come from the current mod and retain both native damage stats");
    const auto named=Tag('5')+"Superior Great Axe (99)\n"+Tag('0')+"Two-Hand Damage: "+Tag('3')+"9 to 32\n"+Tag('3')+"+2 to Attack Rating\nSocketed (5)";
    const auto exact=Tag('0')+"Great Axe (99)\n"+Tag('0')+"Two-Hand Damage: 9 to 32\n"+Tag('3')+"+9% Enhanced Damage\nSocketed (5)";
    const auto value=SuperiorValues(named,exact),low=Tag('3')+"+5% Enhanced Damage",high=Tag('3')+"+15% Enhanced Damage";
    const auto ranged=SuperiorSpan(value,low,high);
    Check(Plain(value).find("+9% Enhanced Damage")!=std::string::npos&&Plain(value).find("Attack Rating")==std::string::npos,"exact Superior modifiers replace the SDK example variant instead of inventing Attack Rating");
    Check(ranged.find(Tag('U')+"(5-15)"+Tag('3')+"% Enhanced Damage")!=std::string::npos&&Plain(ranged).find("Two-Hand Damage: 9 to 32")!=std::string::npos&&Name(ranged)=="Superior Great Axe","Ctrl replaces only the actual modifier's roll and retains name and physical values");
    Check(SuperiorSpan(Tag('3')+"+2 to Attack Rating",Tag('3')+"+1 to Attack Rating",Tag('3')+"+3 to Attack Rating").find("(1-3)")!=std::string::npos,"Superior Attack Rating variants retain their own one-to-three bounds");}
    {using namespace TownVendor::MarketDisplay;
    R::splashRanges=ReadSplashRanges(package);
    const auto definitions=ReadDisplayTable(package/"data/global/excel/uniqueitems.txt");unsigned nativeRecord=0;bool found=false;
    for(const auto& row:definitions){if(row.at("index")=="Expansion")continue;if(row.at("index")=="Bane Ash"){found=true;break;}++nativeRecord;}
    Check(found&&R::splashRanges.valid&&R::splashRanges.stat==398,"custom splash stat resolves from current-mod definitions");
    R::Row row;row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.quality=Items::Quality::Unique;row.preview.qualityRecordId=nativeRecord;row.preview.runewordRecordId=UINT32_MAX;row.previewStats={{R::splashRanges.stat,0,9}};
    const auto bounds=R::splashRanges.Bounds(row.preview);Check(bounds.present&&bounds.low==5&&bounds.high==10,"Bane Ash uses its own five-to-ten splash range");
    const auto previous=R::items;ItemService service{};service.getItemPreviewTooltip=SplashPreview;R::items=&service;
    const auto ranged=Tag('3')+"5% melee splash damage\n"+Tag('3')+"+(10-20)% Faster Cast Rate";
    const auto corrected=R::SplashTooltip(row,ranged,0);Check(corrected.find(Tag('U')+"(5-10)")!=std::string::npos&&corrected.find("+(10-20)% Faster Cast Rate")!=std::string::npos,"Ctrl repairs the splash minimum into a range while retaining other native ranges");
    Check(R::SplashTooltip(row,ranged,0)==corrected,"unchanged splash previews reuse their cached localized correction");
    row.previewStats[0].value=15;Check(R::SplashTooltip(row,ranged,0)==ranged,"unknown combined splash values do not receive invented bounds");
    R::items=previous;R::splashRanges={};}
    M::Settings settings;settings.listings=8;settings.refresh=30;settings.minimumLife=60;settings.maximumLife=120;
    M::State state;state.seed=1234;M::Advance(state,catalog,settings,100000);Check(state.listings.size()==8,"initial market has the configured limited stock");
    const auto initial=state.listings;auto saved=M::Serialize(state);auto restored=M::ParseState(saved,catalog);M::Advance(restored,catalog,settings,100001);
    Check(restored.listings.size()==8&&restored.listings[0].id==initial[0].id&&restored.listings[0].seed==initial[0].seed&&restored.listings[0].generation==initial[0].generation,"reopen/restart preserves listings and exact native seeds");
    M::Advance(restored,catalog,settings,99000);Check(restored.lastTime==100001&&restored.listings[0].id==initial[0].id,"backwards system clock cannot reset listings");
    M::Advance(restored,catalog,settings,100030);Check(restored.listings[0].id==initial[0].id,"cadence tick does not replace unexpired stock");
    M::Advance(restored,catalog,settings,100121);Check(restored.listings.size()==8&&restored.listings.front().id>initial.back().id,"elapsed real time replaces expired stock without session reseeding");
    const auto payment=M::ParsePayment(catalog,"2 Ist + 3 Mal");Check(payment.size()==2&&M::PaymentText(catalog,payment).find("Ist")!=std::string::npos,"exact mixed payments parse and display");
    for(const auto* bad:{"0 Ist","61 Ist","2 imaginary","-1 Ist","30 Ist + 31 Mal",""}) {bool refused=false;try{M::ParsePayment(catalog,bad);}catch(...){refused=true;}Check(refused,"invalid/oversized payments fail before inventory changes");}
    std::mt19937_64 random(42);std::set<std::uint32_t> currencies;
    for(unsigned i=0;i<300;++i){auto p=M::MakePayment(catalog,.01+(i%50)*.5,random);unsigned count=0;for(auto v:p){count+=v.quantity;currencies.insert(v.code);}Check(count>=1&&count<=60&&p.size()<=3,"random exact payment respects atomic item limits");}
    {unsigned compact=0,bulky=0;std::mt19937_64 sampled(234567);
    for(unsigned i=0;i<1000;++i){const auto price=M::MakePayment(catalog,.5,sampled);unsigned count=0;for(auto p:price)count+=p.quantity;
        if(count<=8)++compact;if(count>12)++bulky;}
    Check(compact>850&&bulky>0&&bulky<150,"compact asking prices dominate while occasional bulk rune requests remain possible");}
    {auto enabled=catalog;for(auto& e:enabled.entries)if(e.kind=="runeword")e.offerable=e.name=="Stealth";
    M::State filled;filled.seed=999;M::Advance(filled,enabled,settings,100000);
    Check(std::any_of(filled.listings.begin(),filled.listings.end(),[&](const auto& l){return M::FindEntry(enabled,l.entry)->name=="Stealth";}),"a fresh Market guarantees an affordable native Stealth candidate when its recipe is eligible");
    filled.offerPolicy=5;const auto roundtrip=M::ParseState(M::Serialize(filled),enabled);Check(roundtrip.offerPolicy==5,"offer-policy migration persists without changing ledger version or player records");}
    Check(currencies.size()>10,"compact and occasional bulk asks retain a varied set of currency denominations");
    bool refused=false;try{M::MakePayment(catalog,1e15,random);}catch(...){refused=true;}Check(refused,"unrepresentable high-value offers are never reduced to one cheap rune");
    M::Listing sale;sale.player=true;sale.id=999;sale.entry=catalog.entries.front().id;sale.fair=100;sale.payment=M::ParsePayment(catalog,"1 El");
    M::ScheduleSale(sale,catalog,settings,100000,random);Check(sale.status=="active"&&sale.expires==100000+settings.saleLife,"sale listings persist with their own lifetime");
    {auto excluded=sale;excluded.entry="runeword:Runeword239";M::ScheduleSale(excluded,catalog,settings,100000,random);Check(excluded.saleAt==0,"an excluded research estimate cannot attract simulated buyers even with a legacy positive fair value");
    excluded.saleAt=100001;M::State legacy;legacy.nextRefresh=100100;legacy.listings={excluded};M::Advance(legacy,catalog,settings,100002);Check(legacy.listings[0].status=="active"&&legacy.listings[0].saleAt==0,"already scheduled sales from excluded estimates are stopped without deleting escrow or completing a payout");}
    sale.saleAt=100010;M::State sold; sold.seed=5;sold.nextId=1000;sold.nextRefresh=100100;sold.listings={sale};M::Advance(sold,catalog,settings,100011);Check(sold.listings[0].status=="sold","simulated buyers complete elapsed sales without a new-game reset");
    sale.saleAt=0;sale.expires=100020;sold.listings={sale};M::Advance(sold,catalog,settings,100021);Check(sold.listings[0].status=="expired","unsold escrow items remain available for return");
    {auto junk=sale;junk.entry.clear();junk.fair=.02;M::ScheduleSale(junk,catalog,settings,100000,random);Check(junk.saleAt==0,"an unpriced item never receives a simulated buyer, even with a legacy positive fallback value");
    junk.saleAt=100001;sold.listings={junk};M::Advance(sold,catalog,settings,100002);Check(sold.listings[0].status=="active"&&sold.listings[0].saleAt==0,"old pending sales of unpriced items cannot complete after the correction");
    auto overpriced=sale;overpriced.fair=.001;overpriced.payment=M::ParsePayment(catalog,"60 Ist");M::ScheduleSale(overpriced,catalog,settings,100000,random);Check(overpriced.saleAt==0,"asking more than three times the modeled value has no jackpot sale chance");}
    const auto directory=package/"market-fixtures";std::filesystem::create_directories(directory);const auto path=directory/"softcore.market";
    {const auto saveRoot=directory/("known-save-root-"+std::to_string(GetCurrentProcessId()));const auto file=saveRoot/"mods/Example/Tester.d2s";std::filesystem::create_directories(file.parent_path());
    std::array<unsigned char,0x18b> header{};const unsigned magic=0xaa55aa55u,version=105;std::memcpy(header.data(),&magic,4);std::memcpy(header.data()+4,&version,4);std::memcpy(header.data()+0x12b,"Tester",7);header[0x14]=4;
    {std::ofstream f(file,std::ios::binary);f.write(reinterpret_cast<const char*>(header.data()),header.size());}bool hc=false;
    Check(R::SavedMode(saveRoot,"Example/","Example","Tester.d2s","Tester",hc)&&hc,"declared savepath below mods verifies the exact character's Hardcore flag");
    Check(!R::SavedMode(saveRoot,"Example/","Example","Tester.d2s","Other",hc),"a different character's header cannot select the Market mode");
    header[0x14]=0;std::filesystem::create_directories(saveRoot/"Example");{std::ofstream f(saveRoot/"Example/Tester.d2s",std::ios::binary);f.write(reinterpret_cast<const char*>(header.data()),header.size());}
    Check(!R::SavedMode(saveRoot,"Example/","Example","Tester.d2s","Tester",hc),"conflicting exact mod-save locations fail closed instead of mixing Softcore and Hardcore");}
    for(unsigned version:{96u,99u,105u,0x44520005u,0x44520006u})for(bool hard:{false,true}) {
        std::array<unsigned char,0x18b> header{};const unsigned magic=0xaa55aa55u;std::memcpy(header.data(),&magic,4);std::memcpy(header.data()+4,&version,4);
        const bool modern=version>=104;const auto nameOffset=modern?0x12b:version>=98?0x10b:0x14;const auto flagOffset=modern?0x14:0x24;
        std::memcpy(header.data()+nameOffset,"Tester",7);header[flagOffset]=hard?4:0;bool actual=!hard;
        Check(R::HeaderMode(header,"Tester",actual)&&actual==hard,"version-aware legacy, modern and D2RLoader extended headers select the exact character mode");
        Check(!R::HeaderMode(header,"Other",actual)&&!R::HeaderMode(std::span(header).first(16),"Tester",actual),"wrong names and truncated save headers cannot authorize a market");
    }
    M::Save(path,state);auto reread=M::Load(path,catalog);Check(M::Serialize(reread)==M::Serialize(state),"checksummed binary market state roundtrips exactly");
    auto corrupt=TownVendor::RecipeFile::Bytes(path,4*1024*1024);corrupt.back()^=1;{std::ofstream f(directory/"damaged.market",std::ios::binary);f.write(reinterpret_cast<const char*>(corrupt.data()),static_cast<std::streamsize>(corrupt.size()));}
    refused=false;try{M::Load(directory/"damaged.market",catalog);}catch(...){refused=true;}Check(refused,"corrupt Market state is retained and fails closed instead of resetting stock");
    {const auto previousStringId=TownVendor::stringId;const auto previousStringText=TownVendor::stringText;TownVendor::stringId=UiStringId;TownVendor::stringText=UiStringText;const auto previousWidgets=TownVendor::widgets;const auto previousPanels=R::panels;WidgetService ui{};ui.findPanel=UiPanel;ui.findWidget=UiFind;ui.setWidgetVisible=UiFlag;ui.setWidgetEnabled=UiFlag;ui.setText=UiText;ui.setInputText=UiText;ui.setTooltipText=UiText;ui.releaseHandle=UiRelease;ui.setImageSprite=UiImage;TownVendor::widgets=&ui;
    PanelService ps{};ps.getPanelInfo=UiInfo;R::panels=&ps;R::ready.store(true);R::opened.store(true);R::mode=R::Mode::Buy;R::view={};R::view.game=TownVendor::generation.load();R::view.session=R::epoch.load();R::view.rows.push_back({.id=123,.name="Displayed offer",.price="1 Ist",.action=true});
    SharedEvents::UiMessageEvent event{};event.structSize=SharedEvents::UiMessageEventSize;event.target="PanelManager";event.command="OpenPanel";event.text="MadMikeCuratorMarket/Row/0";
    Check(R::Message(TownVendor::owner,&event,nullptr)==SharedEvents::UiMessageAction::Consume&&R::hasSelection&&R::selected.id==123,"native Target:Command:Text row clicks select the displayed listing");
    R::ready.store(false);R::opened.store(false);R::hasSelection=false;R::panels=previousPanels;TownVendor::widgets=previousWidgets;TownVendor::stringId=previousStringId;TownVendor::stringText=previousStringText;}
    const auto priorItems=R::items;const auto priorInventory=R::inventory;const auto priorCatalog=R::catalog;
    ItemService service{};service.getItemInfo=Get;service.getItemDetails=Details;service.destroyItem=Destroy;service.executeExistingItemTransaction=Move;service.executeTransaction=Exchange;R::items=&service;
    InventoryService inventory{};inventory.forEachInventoryItem=Enumerate;R::inventory=&inventory;R::catalog=catalog;R::stockPage=100;R::escrowPage=101;R::stockIndex=11;R::escrowIndex=12;
    {const auto savedCatalog=R::catalog;M::Entry singleCondition;singleCondition.id="single";singleCondition.code=Item(1,"amu",Items::ItemContainer::Inventory).code;singleCondition.quality=4;singleCondition.prefixes={1000};singleCondition.bands={{.1,1,2}};
    auto combo=singleCondition;combo.id="combined";combo.suffixes={200};combo.criteria={{17,0,0,15},{21,0,10,20}};combo.bands={{.1,1,2},{1,10,20}};R::catalog.entries={singleCondition,combo};
    auto actual=Item(1,"amu",Items::ItemContainer::Inventory);actual.quality=Items::Quality::Magic;actual.stateFlags=Items::ItemStateIdentified;actual.prefixIds[0]=1000;actual.suffixIds[0]=200;
    Check(R::Match(actual)&&R::Match(actual)->id=="combined","pricing prefers the combined affix condition over an earlier single-affix subset");
    Check(R::RollFraction(combo,actual.handle)==1&&M::Price(combo,1)>10,"actual native stat values choose the appropriate high-roll price band");R::catalog=savedCatalog;}
    M::State trade;trade.seed=2;trade.nextId=2;trade.lastTime=100000;trade.nextRefresh=100600;
    auto stock=Item(1,"cap",Items::ItemContainer::CustomPage,11);auto ist=Item(2,"r24",Items::ItemContainer::Inventory,0,3);auto mal=Item(3,"r23",Items::ItemContainer::Inventory,0,1);auto foreign=Item(4,"r24",Items::ItemContainer::CustomPage,6,40);
    const auto& stockEntry=*std::find_if(catalog.entries.begin(),catalog.entries.end(),[](const auto& e){return e.offerable&&e.kind=="base"&&e.quality==2&&!e.ethereal&&!e.sockets;});stock.code=stockEntry.code;stock.itemLevel=stockEntry.level;stock.stateFlags=Items::ItemStateIdentified;
    M::Listing offer;offer.id=1;offer.entry=stockEntry.id;offer.item=R::Fingerprint(stock);offer.created=100000;offer.expires=101000;offer.payment=M::ParsePayment(catalog,"2 Ist + 1 Mal");trade.listings={offer};
    world={stock,ist,mal,foreign};commits=0;failMoves=true;refused=false;
    try{R::Buy(55,trade.listings[0],world,"Buyer",trade,directory/"trade.market");}catch(...){refused=true;}
    Check(refused&&world.size()==4&&world[1].quantity==3&&trade.listings[0].status=="available"&&commits==0,"failed atomic delivery retains payment, stock and listing");
    failMoves=false;R::Buy(55,trade.listings[0],world,"Buyer",trade,directory/"trade.market");
    Check(commits==1&&trade.listings[0].status=="purchased","one SDK transaction commits payment and delivery before marking the persistent listing sold");
    const auto delivered=std::find_if(world.begin(),world.end(),[](auto i){return i.handle==1;});const auto remaining=std::find_if(world.begin(),world.end(),[](auto i){return i.handle==2;});
    Check(delivered!=world.end()&&delivered->container==Items::ItemContainer::Inventory&&R::Fingerprint(*delivered)==offer.item,"buying moves the exact displayed native item, with unchanged seeds");
    Check(remaining!=world.end()&&remaining->quantity==1,"exact payment consumes only the requested part of a stack");
    Check(std::find_if(world.begin(),world.end(),[](auto i){return i.handle==4&&i.quantity==40;})!=world.end(),"a foreign custom page cannot pay for a Market purchase");
    refused=false;try{R::Buy(55,trade.listings[0],world,"Buyer",trade,directory/"trade.market");}catch(...){refused=true;}Check(refused&&commits==1,"purchased listing cannot be bought a second time");
    {auto pending=offer;pending.owner="Buyer";pending.status="reserved";M::State recovery;recovery.listings={pending};world={stock,ist,mal};const auto priorCommits=commits;
    R::Reconcile(55,recovery,world,"Buyer",directory/"recovery.market");
    Check(commits==priorCommits&&world.size()==3&&world[0].container==Items::ItemContainer::CustomPage&&recovery.listings[0].status=="available","reopening a reserved offer does not execute or deliver a purchase without a new click");}
    auto escrow=Item(10,"cap",Items::ItemContainer::CustomPage,12);M::Listing playerListing;playerListing.id=2;playerListing.entry=catalog.entries[0].id;playerListing.owner="Seller";playerListing.player=true;playerListing.status="sold";playerListing.item=R::Fingerprint(escrow);playerListing.created=100000;playerListing.expires=101000;playerListing.payment=M::ParsePayment(catalog,"2 Ist + 1 Mal");
    trade.nextId=3;trade.listings.push_back(playerListing);world={escrow};exchanges=0;failExchange=true;refused=false;
    try{R::Claim(55,trade.listings.back(),world,trade,directory/"claim.market");}catch(...){refused=true;}
    Check(refused&&world.size()==1&&exchanges==0&&trade.listings.back().status=="claiming","full-inventory payout failure retains the escrow item and pending claim");
    failExchange=false;R::Claim(55,trade.listings.back(),world,trade,directory/"claim.market");
    Check(exchanges==1&&world.size()==3&&trade.listings.back().status=="claimed","collecting atomically exchanges one sold escrow item for its exact three-part payment");
    refused=false;try{R::Claim(55,trade.listings.back(),world,trade,directory/"claim.market");}catch(...){refused=true;}Check(refused&&exchanges==1,"a completed sale cannot pay twice");
    {auto uncertain=playerListing;uncertain.id=5;uncertain.status="sold";trade.nextId=6;trade.listings.push_back(uncertain);world={escrow};faultExchangeAfterCommit=true;refused=false;
    try{R::Claim(55,trade.listings.back(),world,trade,directory/"uncertain.market");}catch(...){refused=true;}
    Check(refused&&trade.listings.back().status=="claiming"&&world.size()==3,"a post-commit callback fault retains its journal without generating a second payment");
    R::Reconcile(55,trade,world,"Seller",directory/"uncertain.market");Check(trade.listings.back().status=="claimed","recovery proves an already committed deterministic payout from its exact output identities");faultExchangeAfterCommit=false;}
    playerListing.id=6;playerListing.item=R::Fingerprint(escrow);playerListing.status="active";trade.nextId=7;trade.listings.push_back(playerListing);world={escrow};R::Claim(55,trade.listings.back(),world,trade,directory/"cancel.market");
    Check(world.size()==1&&world[0].container==Items::ItemContainer::Inventory&&trade.listings.back().status=="cancelled","cancel returns the original unsold item instead of recreating it");
    {auto old=playerListing;old.id=90;old.status="active";old.owner="Seller";auto returned=escrow;returned.container=Items::ItemContainer::Inventory;returned.inventoryPage=0;++returned.itemSeed;world={returned};M::State recovery;recovery.listings={old};const auto moved=commits;
    R::Reconcile(55,recovery,world,"Seller",directory/"old-return.market");
    Check(recovery.listings[0].status=="cancelled"&&recovery.listings[0].item==R::Fingerprint(returned)&&commits==moved&&world.size()==1,"a uniquely identified already-returned item retires a stale player listing without moving or generating anything");
    recovery.listings={old};auto duplicate=returned;++duplicate.itemSeed;duplicate.handle=999;world.push_back(duplicate);R::Reconcile(55,recovery,world,"Seller",directory/"ambiguous-return.market");
    Check(recovery.listings[0].status=="active","ambiguous initialization-seed matches retain the listing for recovery");
    world={returned};recovery.listings={old};recovery.listings[0].status="sold";R::Reconcile(55,recovery,world,"Seller",directory/"sold-return.market");
    Check(recovery.listings[0].status=="sold"&&recovery.listings[0].item==R::Fingerprint(returned),"a sold listing rebinds its exact strongly identified returned original for collection");
    recovery.nextId=100;recovery.listings[0].payment=M::ParsePayment(catalog,"1 El");const auto payments=exchanges;returnedSaleInput=true;R::Claim(55,recovery.listings[0],world,recovery,directory/"returned-collect.market");returnedSaleInput=false;
    Check(recovery.listings[0].status=="claimed"&&exchanges==payments+1&&world.size()==1&&world[0].code!=returned.code,"collecting a recovered sale consumes the real returned original and pays exactly once");}
    {auto old=playerListing;old.status="active";old.owner="Seller";auto retained=escrow;++retained.itemSeed;world={retained};M::State recovery;recovery.listings={old};
    R::Reconcile(55,recovery,world,"Seller",directory/"retained-escrow.market");
    Check(recovery.listings[0].status=="active"&&recovery.listings[0].item==R::Fingerprint(retained),"a unique retained item can rebind only inside the exact registered escrow page");
    retained.inventoryPage=6;world={retained};recovery.listings={old};R::Reconcile(55,recovery,world,"Seller",directory/"foreign-escrow.market");
    Check(recovery.listings[0].item==old.item&&recovery.listings[0].status=="active","another plugin's custom page cannot supply a stale escrow fingerprint");}
    R::modDirectory=directory;Check(R::StatePath(false)!=R::StatePath(true),"Softcore and Hardcore use separate persistent ledgers");
    R::items=priorItems;R::inventory=priorInventory;R::catalog=priorCatalog;R::pageGame=0;R::stockIndex=R::escrowIndex=-1;
    QueueRegression(directory/("queue-"+std::to_string(GetCurrentProcessId())),member);
    RecoveryCases(directory/("recovery-"+std::to_string(GetCurrentProcessId())),M::ParseCatalog(TownVendor::RecipeFile::Inflate(member)));
    NotificationCases(directory/("notices-"+std::to_string(GetCurrentProcessId())),M::ParseCatalog(TownVendor::RecipeFile::Inflate(member)));
    ProjectionCases();
    R::eligibility=std::move(oldPolicy);R::generationRules=std::move(oldGenerationRules);R::itemRules=oldItemRules;
}
}
