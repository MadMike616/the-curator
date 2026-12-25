#include <D2RLPlugin/api.h>
#include "catalog.h"
#include "native_profile.h"
#include "stock_config.h"
#include "scrap_rules.h"
#include <windows.h>
#include "recipe_file.h"
#include "mod_paths.h"
#include "setup.h"
#include <atomic>
#include <cstdio>
#include <string_view>
#include <mutex>

namespace TownVendor {
using ServiceFn=const ServiceRecord*(__fastcall*)(unsigned char,int) noexcept;
using BuildFn=void(__fastcall*)(unsigned char) noexcept;
using FillFn=void(__fastcall*)(void*,void*,void*) noexcept;
using GenerateFn=void*(__fastcall*)(void*,std::uint32_t,void*,int,int,int,int) noexcept;
using ClientUnitFn=void*(__fastcall*)(unsigned,unsigned) noexcept;
using BankFn=unsigned char(__fastcall*)(void*) noexcept;
using RecordFn=void*(__fastcall*)(void*,void*,int*) noexcept;
using ActionFn=bool(__fastcall*)() noexcept;
using PositionFn=void(__fastcall*)(int*) noexcept;
using CreateMenuFn=void*(__fastcall*)(int,int,ActionFn,ActionFn,int,int) noexcept;
using AddEntryFn=void*(__fastcall*)(void*,const char*,int,int,ActionFn,int) noexcept;
using DescriptorFn=void(__fastcall*)(unsigned char,void*) noexcept;
using StorePageFn=unsigned char(__fastcall*)(void*) noexcept;
using ClassFn=int(__fastcall*)(void*,const char*,unsigned) noexcept;
using FreeGridFn=int(__fastcall*)(void*,void*,int,int*,int*,unsigned char) noexcept;
using SessionFn=void(__fastcall*)(void*,void*,void*,unsigned char) noexcept;
using ClearStockFn=void(__fastcall*)(void*,void*,void*) noexcept;
using SendShopFn=void(__fastcall*)(unsigned char,unsigned,unsigned) noexcept;
using PermanentFn=bool(__fastcall*)(unsigned char,unsigned char,int,void*) noexcept;
using NpcThinkFn=void(__fastcall*)(void*,void*,void*) noexcept;
using InteractCountFn=std::uintptr_t(__fastcall*)(void*,int) noexcept;
using IdleFn=void(__fastcall*)(void*,void*,int) noexcept;
using WalkFn=int(__fastcall*)(void*,void*,int,int) noexcept;
using WalkSetupFn=void(__fastcall*)(void*,int,int,unsigned char) noexcept;
using AiEventFn=void(__fastcall*)(void*,void*,int,unsigned,int,int,int) noexcept;
using DeleteAiEventFn=void(__fastcall*)(void*,void*,int,int) noexcept;
using LocalSlotFn=unsigned(__fastcall*)() noexcept;
using LocalUnitFn=void*(__fastcall*)(unsigned) noexcept;

const D2RL::PluginContext* owner{};
const D2RL::DataTableService* dataTables{};
const D2RL::ThreadService* threads{};
const D2RL::WidgetService* widgets{};
std::uintptr_t imageBase{};
Catalog catalog;
std::array<ServiceRecord,5> traders{},inactives{};
ServiceRecord& trader=traders[0];ServiceRecord& inactive=inactives[0];
std::atomic<ServiceFn> originalService{};
std::atomic<BuildFn> originalBuild{};
std::atomic<DescriptorFn> originalDescriptors{};
FillFn originalFill{};
GenerateFn generateItem{};
ClientUnitFn clientUnit{};
BankFn unitBank{};
RecordFn npcRecord{};
ActionFn tradeAction{},cancelAction{},offline{};
PositionFn menuPosition{};
CreateMenuFn createMenu{};
AddEntryFn addEntry{};
StorePageFn originalStorePage{};
ClassFn originalClass{};
FreeGridFn originalFreeGrid{};
StockSettings stockSettings;
std::atomic_uint activeProfile{};
std::array<std::atomic_uint,5> generatedProfile;
std::atomic<SessionFn> originalSession{};
ClearStockFn clearStock{};SendShopFn sendShopCommand{};
namespace StockSwitch {void Update(bool) noexcept;void Reset() noexcept;}
std::atomic_bool gameActive{};
namespace ShopSales {bool Shortcut(void*,int,int) noexcept;bool Drop(void*) noexcept;}
std::atomic<NpcThinkFn> originalNpcThink{};
InteractCountFn interactionCount{};
IdleFn idleNpc{};
WalkFn walkNpc{};
WalkSetupFn setupWalk{};
AiEventFn scheduleAi{};DeleteAiEventFn deleteAi{};
LocalSlotFn localSlot{};
LocalUnitFn localUnit{};
std::atomic_uint scrapInteractionNpc{};
std::atomic_uint marketInteractionNpc{};
D2RL::Reimplementations::GetNamespacedStringIdOrDefaultFn stringId{};
D2RL::Reimplementations::GetNamespacedStringByIdFn stringText{};
std::array<std::atomic_bool,4> bankReady{};
std::array<std::array<std::atomic_uint,MaxStockEntries>,4> stockClasses{},alternateStockClasses{};
unsigned StockClass(unsigned bank,unsigned i) noexcept {return activeProfile.load()?alternateStockClasses[bank][i].load():stockClasses[bank][i].load();}
struct StockPlacement {unsigned itemClass{};unsigned char page{0xff};};
thread_local StockPlacement stockPlacement;
struct StockPageScope {
    StockPlacement previous;
    StockPageScope(unsigned itemClass,unsigned char page) noexcept :previous(stockPlacement) {stockPlacement={itemClass,page};}
    ~StockPageScope() {stockPlacement=previous;}
};
std::atomic_bool installed{},configured{true},menuPending{};
std::atomic_uint pendingNpc{};
std::atomic_uint64_t generation{1},pendingGeneration{};
std::atomic<void*> authoritativeGame{};std::atomic_uint64_t authoritativeGeneration{};
std::atomic_bool captionsPending{};
std::atomic_bool captionsApplied{};

template<class T> T At(std::uintptr_t rva) noexcept {return reinterpret_cast<T>(imageBase+rva);}
template<class T> bool Read(const void* pointer,std::size_t offset,T& value) noexcept {
    if(!pointer)return false;
    SIZE_T size{};
    return ReadProcessMemory(GetCurrentProcess(),static_cast<const unsigned char*>(pointer)+offset,&value,sizeof(value),&size)
        &&size==sizeof(value);
}
struct Head {unsigned type{},classId{},id{};};
unsigned MerchantTown(unsigned classId) noexcept {
    for(unsigned i=0;i<catalog.npcClasses.size();++i)if(classId==static_cast<unsigned>(catalog.npcClasses[i]))return i;
    return static_cast<unsigned>(catalog.npcClasses.size());
}
bool IsMerchant(void* unit) noexcept {
    Head head;
    return Read(unit,0,head)&&head.type==1&&MerchantTown(head.classId)<catalog.npcClasses.size();
}
bool Ready(unsigned bank) noexcept {
    return SupportedBank(bank)&&bankReady[bank].load(std::memory_order_acquire);
}
bool Enabled(unsigned bank) noexcept {
    return installed.load(std::memory_order_acquire)&&configured.load()&&Ready(bank)&&offline&&offline();
}
#include "native_purchase.h"
std::atomic<PermanentFn> originalPermanent{};
bool __fastcall PermanentStock(unsigned char bank,unsigned char difficulty,int vendor,void* item) noexcept {
    Head head{};
    if(difficulty<=2&&vendor>=0&&MerchantTown(static_cast<unsigned>(vendor))<catalog.npcClasses.size()
        &&Enabled(bank)&&Read(item,0,head)&&head.type==4) {
        const auto& entries=stockSettings.Stock(activeProfile.load());
        for(unsigned i=0;i<entries.size();++i)
            if(StockClass(bank,i)==head.classId)return true;
    }
    if(const auto next=originalPermanent.load(std::memory_order_acquire))return next(bank,difficulty,vendor,item);
    return false;
}
struct WorldPoint {int x{},y{};};
bool UnitPoint(void* unit,WorldPoint& point) noexcept {
    Head head{};void* path{};unsigned short x{},y{};
    if(!Read(unit,0,head)||head.type>1||!Read(unit,0x38,path)||!Read(path,2,x)||!Read(path,6,y)||!x||!y)return false;
    point={x,y};return true;
}
void* LocalUnit() noexcept {
    if(!localSlot||!localUnit)return nullptr;
    const auto slot=localSlot();return slot<8?localUnit(slot):nullptr;
}
struct WanderState {unsigned id{};std::uint64_t game{};WorldPoint anchor{};unsigned step{},pause{};WorldPoint target{},previous{};unsigned stalled{};bool walking{};};
bool ScheduleWalkThink(void* game,void* unit) noexcept {
    unsigned frame{};if(!scheduleAi||!deleteAi||!Read(game,0x170,frame))return false;
    deleteAi(game,unit,2,0);scheduleAi(game,unit,2,frame+12,0,0,0);return true;
}
std::array<WanderState,5> wanderStates;
void __fastcall ThinkNpc(void* game,void* unit,void* tick) noexcept {
    if(IsMerchant(unit)&&Enabled(unitBank(unit))) {
        if(game&&gameActive.load()){authoritativeGame.store(game);authoritativeGeneration.store(generation.load());}
        Head head{};unsigned interacting{},id{},shopMode{};void* menu{};
        // Nearby AI interaction records do not mean the player opened a conversation.
        // These globals are validated by the native menu/action witnesses.
        if(!Read(unit,0,head)||!Read(At<void*>(0x2a48760),0,interacting)
            ||!Read(At<void*>(0x2a4875c),0,id)||!Read(At<void*>(0x2a487b0),0,menu)
            ||!Read(At<void*>(0x2a486a4),0,shopMode)||!interacting||id!=head.id||(!menu&&shopMode!=2)) {
            if(Read(unit,0,head)&&(scrapInteractionNpc.load()==head.id||marketInteractionNpc.load()==head.id)){idleNpc(game,unit,12);return;}
            WorldPoint position{};
            if(!walkNpc||!setupWalk||!UnitPoint(unit,position)){idleNpc(game,unit,12);return;}
            auto& state=wanderStates[MerchantTown(head.classId)];
            if(state.id!=head.id||state.game!=generation.load())state={head.id,generation.load(),position,0,0};
            unsigned mode{};
            if(Read(unit,0xc,mode)&&mode==2) {
                // A walking animation mode can outlive an exhausted path. Keep
                // AI ticks scheduled and use position/progress, not mode alone.
                if(state.previous.x==position.x&&state.previous.y==position.y)++state.stalled;else state.stalled=0;
                state.previous=position;
                const bool arrived=std::max(std::abs(position.x-state.target.x),std::abs(position.y-state.target.y))<=1;
                if(state.walking&&!arrived&&state.stalled<8&&ScheduleWalkThink(game,unit))return;
                state.walking=false;state.pause=0;idleNpc(game,unit,12);return;
            }
            state.walking=false;
            if(state.pause++<4){idleNpc(game,unit,12);return;}
            state.pause=0;
            constexpr std::array<WorldPoint,4> offsets{{{-5,0},{0,5},{5,0},{0,-5}}};
            for(unsigned attempt=0;attempt<offsets.size();++attempt) {
                const auto offset=offsets[state.step++%offsets.size()];
                // Native town NPCs set path/velocity parameters before walking.
                // Destinations beyond the native close-enough radius produce a
                // visible walk instead of a turn toward a nearby coordinate.
                setupWalk(unit,7,-20,0);
                const WorldPoint target{state.anchor.x+offset.x,state.anchor.y+offset.y};
                if(walkNpc(game,unit,target.x,target.y)) {
                    state.walking=true;state.target=target;state.previous=position;state.stalled=0;
                    if(!ScheduleWalkThink(game,unit)){state.walking=false;idleNpc(game,unit,12);}
                    return;
                }
            }
            idleNpc(game,unit,12);return;
        }
    }
    if(const auto next=originalNpcThink.load(std::memory_order_acquire))next(game,unit,tick);
}
const char* Text(std::string_view key) noexcept;
struct WidgetScope {
    std::array<D2RL::Widgets::WidgetHandle,16> handles{};unsigned count{};
    void Keep(D2RL::Widgets::WidgetHandle handle) noexcept {if(handle&&count<handles.size())handles[count++]=handle;}
    ~WidgetScope() {
        if(!D2RL::HasWidgetServiceField(widgets,D2RL::WidgetServiceReleaseHandleFieldEnd)||!widgets->releaseHandle)return;
        while(count)widgets->releaseHandle(owner,handles[--count]);
    }
};

void __cdecl ApplyCaptions(const D2RL::PluginContext*,void*) noexcept {
    captionsPending.store(false);
    if(!installed.load()||!widgets)return;
    void* npc=*At<unsigned*>(0x2a48760)?clientUnit(*At<unsigned*>(0x2a4875c),1):nullptr;
    const bool own=gameActive.load()&&IsMerchant(npc)&&Enabled(unitBank(npc))&&*At<unsigned*>(0x2a486a4)==2;
    // Rejected transactions briefly leave normal shop mode before restoring
    // it without another configuration callback. Keep one game-scoped retry
    // alive across that transition and across delayed panel construction.
    if(gameActive.load()&&!captionsPending.exchange(true)
        &&threads->runOnUiThread(owner,ApplyCaptions,nullptr)!=D2RL::Threads::Result::Success)captionsPending.store(false);
    // The VendorPanel is shared with every native merchant. Only set our own
    // captions while our NPC is active; native configuration owns other shops.
    StockSwitch::Update(own);
    if(!own){captionsApplied=false;return;}
    D2RL::Widgets::WidgetHandle panel{},tabs{};WidgetScope handles;
    if(widgets->findPanel(owner,"VendorPanelLayout",&panel)!=D2RL::Widgets::Result::Success)return;
    handles.Keep(panel);
    if(widgets->findWidget(owner,panel,"tabs",&tabs)!=D2RL::Widgets::Result::Success)return;
    handles.Keep(tabs);
    std::array<D2RL::Widgets::WidgetHandle,4> labels{};
    for(unsigned i=0;i<labels.size();++i) {
        char name[16]{};std::snprintf(name,sizeof(name),"Text%u",i);
        if(widgets->findWidget(owner,tabs,name,&labels[i])!=D2RL::Widgets::Result::Success) {
            owner->LogWarn("Town Vendor: native shop tab label was not found; custom captions were not applied.");return;
        }
        handles.Keep(labels[i]);
    }
    std::array<std::string,4> captions{};
    for(unsigned i=0;i<stockSettings.categories.size();++i)
        captions[CategoryPage(i,static_cast<unsigned>(stockSettings.categories.size()))]=stockSettings.categories[i];
    for(unsigned i=0;i<labels.size();++i)widgets->setText(owner,labels[i],captions[i].c_str());
    captionsApplied=own;
}

int __fastcall PanelNpcClass(void* unit,const char* file,unsigned line) noexcept {
    const int actual=originalClass(unit,file,line);
    const bool own=installed.load()&&IsMerchant(unit)&&Ready(unitBank(unit));
    if(!captionsPending.exchange(true)) {
        if(threads->runOnUiThread(owner,ApplyCaptions,nullptr)!=D2RL::Threads::Result::Success)captionsPending.store(false);
    }
    // These two CALLs belong only to VendorPanel configuration. Gheed's normal
    // shop mode avoids the native switch's unknown-NPC assertion. Unit identity,
    // title, interaction, prices and authoritative stock retain the new class.
    return own?147:actual;
}

void __fastcall PrepareDescriptors(unsigned char bank,void* room) noexcept {
    if(const auto next=originalDescriptors.load(std::memory_order_acquire))next(bank,room);
    if(!installed.load(std::memory_order_acquire)||!Ready(bank))return;
    void* level{};unsigned levelId{};void* preset{};void* map{};void* node{};
    if(!Read(room,0x90,level)||!Read(level,0x1f8,levelId)
        ||!Read(room,0x40,preset)||!Read(preset,8,map)||!Read(map,0x58,node))return;
    const auto town=TownIndex(levelId);
    if(town==TownLevels.size())return;
    // Materialization publishes to the preset map. The native distributor
    // (0x3DE420) moves these nodes to room+0x98 only after this hook returns.
    for(unsigned count=0;node&&count<2048;++count) {
        unsigned type{},classId{};void* next{};
        if(!Read(node,0x20,type)||!Read(node,4,classId)||!Read(node,0x10,next))return;
        if(type==1&&classId==static_cast<unsigned>(catalog.markerClasses[town])) {
            const auto replacement=static_cast<unsigned>(catalog.npcClasses[town]);
            std::memcpy(static_cast<unsigned char*>(node)+4,&replacement,sizeof(replacement));
        }
        node=next;
    }
}

const ServiceRecord* __fastcall ResolveService(unsigned char bank,int npcClass) noexcept {
    const auto town=MerchantTown(static_cast<unsigned>(npcClass));
    if(town<traders.size())return Enabled(bank)?&traders[town]:&inactives[town];
    const auto next=originalService.load(std::memory_order_acquire);
    return next?next(bank,npcClass):nullptr;
}

const char* Text(std::string_view key) noexcept {
    const D2RL::Reimplementations::StringView view{key.data(),key.size()};
    const auto id=stringId(&view,0xffff);
    return id==0xffff?nullptr:stringText(id);
}

}
#include "scrap_runtime.h"
#include "shop_sales.h"
#include "market_runtime.h"
#include "transmog_menu.h"
#include "stock_switch.h"
namespace TownVendor {

void __cdecl BuildQueued(const D2RL::PluginContext*,void*) noexcept {
    if(!menuPending.exchange(false))return;
    if(pendingGeneration.load()!=generation.load()||!installed.load())return;
    const auto activeId=*At<unsigned*>(0x2a4875c);
    if(!*At<unsigned*>(0x2a48760)||activeId!=pendingNpc.load())return;
    void* npc=clientUnit(activeId,1);
    if(!IsMerchant(npc))return;
    const auto bank=unitBank(npc);
    const char* name=Text(NpcNameKey);
    const char* trade=Text("NPCMenuTrade");
    const char* cancel=Text("lowercasecancel");
    if(!name||!trade||!cancel) {
        owner->LogError("Town Vendor: missing localized menu strings; the menu was not opened.");
        return;
    }
    // This callback runs only through the SDK UI queue. Native callbacks close and clean up this native menu.
    if(*At<void**>(0x2a487b0))return;
    int position[2]{};
    menuPosition(position);
    void* menu=createMenu(position[0],position[1],cancelAction,cancelAction,0,1);
    if(!menu)return;
    *At<void**>(0x2a487b0)=menu;
    addEntry(menu,name,4,1,nullptr,0);
    if(Enabled(bank)) {
        if(stockSettings.hasShop)addEntry(menu,trade,0,1,tradeAction,1);
        if(ScrapRuntime::ready.load())if(const auto* scrap=Text("MadMikeVendorScrap"))addEntry(menu,scrap,0,1,ScrapRuntime::Open,1);
    }
    if(Enabled(bank)&&MarketRuntime::ready.load())if(const auto* market=Text("MadMikeMarket"))addEntry(menu,market,0,1,MarketRuntime::Open,1);
    TransmogMenu::Add(menu,bank,activeId);
    addEntry(menu,cancel,0,1,cancelAction,1);
    *At<unsigned*>(0x2a486a4)=1;
}

void __fastcall BuildMenu(unsigned char bank) noexcept {
    void* npc=nullptr;
    if(installed.load()&&*At<unsigned*>(0x2a48760))npc=clientUnit(*At<unsigned*>(0x2a4875c),1);
    if(!IsMerchant(npc)) {
        if(const auto next=originalBuild.load())next(bank);
        return;
    }
    StockSwitch::pending=false; // Reopening a conversation permits retry after a refused request.
    if(menuPending.exchange(true))return;
    pendingNpc.store(*At<unsigned*>(0x2a4875c));
    pendingGeneration.store(generation.load());
    if(threads->runOnUiThread(owner,BuildQueued,nullptr)!=D2RL::Threads::Result::Success) {
        menuPending.store(false);
        owner->LogError("Town Vendor: could not queue its NPC menu on the UI thread.");
    }
}

unsigned char __fastcall StorePage(void* item) noexcept {
    const auto page=originalStorePage(item);
    Head head;
    // This CALL is inside native store generation. The override exists only
    // during this merchant's individual token creation, on the same thread.
    if(stockPlacement.page!=0xff&&Read(item,0,head)
        &&head.type==4&&head.classId==stockPlacement.itemClass)return stockPlacement.page;
    return page;
}

int __fastcall OverflowGrid(void* inventory,void* item,int grid,int* x,int* y,unsigned char page) noexcept {
    Head head;
    if(stockPlacement.page!=0xff&&Read(item,0,head)&&head.type==4&&head.classId==stockPlacement.itemClass)return 0;
    return originalFreeGrid(inventory,item,grid,x,y,page);
}

void __fastcall FillStock(void* game,void* player,void* npc) noexcept {
    if(!IsMerchant(npc)) {originalFill(game,player,npc);return;}
    Head playerHead;
    unsigned char bank{};
    if(!Read(player,0,playerHead)||playerHead.type!=0||!Read(game,0x106,bank)||!Enabled(bank))return;
    int index{};
    void* record=npcRecord(game,npc,&index);
    std::uint16_t recordClass{};Head npcHead{};
    if(!Read(npc,0,npcHead)||!Read(record,0,recordClass)||recordClass!=npcHead.classId)return;
    // Only this merchant's native record is touched; stock is created in its own inventory.
    const auto ticks=GetTickCount64();
    std::memcpy(static_cast<unsigned char*>(record)+0x38,&ticks,sizeof(ticks));
    unsigned created=0;
    unsigned requested=0;
    const auto& entries=stockSettings.Stock(activeProfile.load());
    GeneratedStock stock;stock.game=game;stock.npc=npc;stock.npcId=npcHead.id;stock.bank=bank;
    stock.generation=generation.load();
    for(unsigned i=0;i<entries.size();++i) {
        const auto& entry=entries[i];
        const StockPageScope placement(StockClass(bank,i),static_cast<unsigned char>(CategoryPage(entry.category,static_cast<unsigned>(stockSettings.categories.size()))));
        // The native permanent-stock caller supplies these same arguments.
        // Low player/item levels keep the existing token code unchanged in every difficulty.
        for(unsigned n=0;n<entry.quantity;++n) {++requested;
            if(auto* unit=generateItem(npc,entry.code,game,0,entry.quality,1,1)) {
                ++created;Head head{};
                if(Read(unit,0,head)&&head.type==4&&head.classId==stockPlacement.itemClass&&stock.count<stock.items.size())
                    stock.items[stock.count++]={unit,head,entry.code};
            }
        }
    }
    {std::lock_guard lock(generatedStockMutex);generatedStock[MerchantTown(npcHead.classId)]=stock;}
    generatedProfile[MerchantTown(npcHead.classId)]=activeProfile.load();
    if(created!=requested)owner->LogWarn("Town Vendor: configured stock did not all fit in its categories or could not be generated; check item codes and quantities.");

}

void __cdecl TablesLoaded(const D2RL::PluginContext* context,const D2RL::Lifecycle::DataTablesLoadedEvent* event,void*) noexcept {
    for(auto& ready:bankReady)ready.store(false,std::memory_order_release);
    if(!D2RL::Lifecycle::HasDataTablesLoadedEventField(event,D2RL::Lifecycle::DataTablesLoadedEventRequiredSize))return;
    const D2RL::Reimplementations::StringView view{NpcNameKey,sizeof(NpcNameKey)-1};
    const auto name=stringId(&view,0xffff);
    unsigned count=0;
    for(unsigned bank=2;bank<=3;++bank) {
        D2RL::DataTables::TableView monsters{};
        monsters.structSize=D2RL::DataTables::TableViewSize;
        const auto selected=static_cast<D2RL::DataTables::Bank>(bank);
        if(dataTables->getTable(context,selected,D2RL::DataTables::TableId::MonStats,&monsters)!=D2RL::DataTables::Result::Success
            ||!monsters.rows||monsters.rowSize!=0x1fc||monsters.rowCount!=catalog.monsterRows||monsters.revision!=event->revision)continue;
        bool identities=name!=0xffff;
        for(const auto npcClass:catalog.npcClasses) {
            const auto* row=static_cast<const unsigned char*>(monsters.rows)+monsters.rowSize*static_cast<unsigned>(npcClass);
            std::uint16_t actualName{};std::memcpy(&actualName,row+0x36,sizeof(actualName));
            if(actualName!=name||(row[0x3d]&2)==0)identities=false;
        }
        if(!identities)continue;
        bool items=true;
        std::array<std::array<unsigned,MaxStockEntries>,2> classes{};
        for(unsigned profile=0;profile<2;++profile){
         const auto& entries=stockSettings.Stock(profile);
         for(unsigned i=0;i<entries.size();++i) {
            D2RL::DataTables::RowView item{};
            item.structSize=D2RL::DataTables::RowViewSize;
            if(dataTables->findRowByCode(context,selected,D2RL::DataTables::TableId::Items,entries[i].code,&item)!=D2RL::DataTables::Result::Success
                ||!item.row||item.rowSize!=0x1c0||item.revision!=event->revision)items=false;
            else classes[profile][i]=item.rowIndex;
         }
        }
        if(items) {
            for(unsigned profile=0;profile<2;++profile){
                const auto& entries=stockSettings.Stock(profile);auto& destination=profile?alternateStockClasses:stockClasses;
                for(unsigned i=0;i<entries.size();++i)destination[bank][i].store(classes[profile][i]);
            }
            bankReady[bank].store(true,std::memory_order_release);++count;
        }
    }
    if(count)context->LogInfo("Town Vendor: NPC and every configured stock item validated in the loaded tables.");
    else context->LogError("Town Vendor: NPC or a configured stock item is missing or invalid; Trade stays unavailable.");
}

void __cdecl Gameplay(const D2RL::PluginContext*,const D2RL::Lifecycle::GameplayEvent* event,void*) noexcept {
    if(!D2RL::Lifecycle::HasGameplayEventField(event,D2RL::Lifecycle::GameplayEventRequiredSize))return;
    if(event->kind==D2RL::Lifecycle::GameplayEventKind::LevelChanged)ScrapRuntime::LevelChanged(static_cast<unsigned>(event->currentValue));
    if(event->kind==D2RL::Lifecycle::GameplayEventKind::GameJoined||event->kind==D2RL::Lifecycle::GameplayEventKind::GameLeft) {
        authoritativeGeneration.store(0);authoritativeGame.store(nullptr);
        generation.fetch_add(1);
        ResetGeneratedStock();StockSwitch::Reset();
        menuPending.store(false);
        gameActive.store(event->kind==D2RL::Lifecycle::GameplayEventKind::GameJoined);
        ScrapRuntime::Reset();
        MarketRuntime::Reset();
        if(gameActive.load())MarketRuntime::StartSales();
        if((gameActive.load()||captionsApplied)&&!captionsPending.exchange(true)
            &&threads->runOnUiThread(owner,ApplyCaptions,nullptr)!=D2RL::Threads::Result::Success)captionsPending.store(false);
    }
}

std::span<const unsigned char> DefaultRecipeBytes() noexcept {
    HMODULE module{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&DefaultRecipeBytes),&module))return {};
    const auto resource=FindResourceW(module,MAKEINTRESOURCEW(1103),MAKEINTRESOURCEW(10));if(!resource)return {};
    const auto count=SizeofResource(module,resource);const auto* bytes=static_cast<const unsigned char*>(LockResource(LoadResource(module,resource)));
    if(!bytes||!count)return {};return {bytes,count};
}
bool ReadSettings(const D2RL::PluginContext* context,StockSettings& value,std::string& error,std::string* resolved=nullptr,std::vector<unsigned char>* market=nullptr) {
    std::vector<char> text(16*1024*1024);
    if(!context->ReadConfig(text.data(),static_cast<unsigned>(text.size()))) {error="Could not read the merchant configuration (maximum 16 MiB).";return false;}
    std::string effective=text.data();
    const auto support=SupportDirectory(context);
    if(!support.empty()&&!RecipeFile::Resolve(support.parent_path(),effective,error,DefaultRecipeBytes(),market))return false;
    if(!ParseStockSettings(effective,value,error))return false;
    if(resolved)*resolved=std::move(effective);
    return true;
}


bool Install(const D2RL::PluginContext* context,const D2RL::MutationService* service) noexcept {
    using namespace D2RL::Mutations;
    TransactionHandle transaction{};
    if(service->beginTransaction(context,&transaction)!=Result::Success)return false;
    auto fail=[&](){service->cancelTransaction(context,transaction);return false;};
    OperationHandle serviceHook{},menuHook{},descriptorHook{};
    const InlineHookRequest serviceRequest{.structSize=InlineHookRequestSize,.rva=Native::ServicesRva,
        .expected=Native::ServiceEntry.data(),.expectedSize=static_cast<unsigned>(Native::ServiceEntry.size()),.target=reinterpret_cast<void*>(ResolveService)};
    const InlineHookRequest menuRequest{.structSize=InlineHookRequestSize,.rva=Native::MenuRva,
        .expected=Native::MenuEntry.data(),.expectedSize=static_cast<unsigned>(Native::MenuEntry.size()),.target=reinterpret_cast<void*>(BuildMenu)};
    const InlineHookRequest descriptorRequest{.structSize=InlineHookRequestSize,.rva=0x3de0e0,
        .expected=Native::DescriptorEntry.data(),.expectedSize=static_cast<unsigned>(Native::DescriptorEntry.size()),.target=reinterpret_cast<void*>(PrepareDescriptors)};
    if(service->stageInlineHook(context,transaction,&serviceRequest,&serviceHook)!=Result::Success
        ||service->stageInlineHook(context,transaction,&menuRequest,&menuHook)!=Result::Success
        ||service->stageInlineHook(context,transaction,&descriptorRequest,&descriptorHook)!=Result::Success)return fail();
    OperationHandle sessionHook{};
    if(!stockSettings.alternateEntries.empty()){
        const InlineHookRequest request{.structSize=InlineHookRequestSize,.rva=0x502f60,.expected=Native::SessionEntry.data(),.expectedSize=static_cast<unsigned>(Native::SessionEntry.size()),.target=reinterpret_cast<void*>(StockSwitch::Session)};
        if(service->stageInlineHook(context,transaction,&request,&sessionHook)!=Result::Success)return fail();
    }
    OperationHandle priceHook{};
    if(!stockSettings.alternateEntries.empty()&&stockSettings.alternateGoldPrice>0){
        const InlineHookRequest request{.structSize=InlineHookRequestSize,.rva=0x36f0c0,.expected=Native::PriceEntry.data(),.expectedSize=static_cast<unsigned>(Native::PriceEntry.size()),.target=reinterpret_cast<void*>(StockSwitch::Price)};
        if(service->stageInlineHook(context,transaction,&request,&priceHook)!=Result::Success)return fail();
    }
    OperationHandle gridHook{},clientPlaceHook{},cellItemHook{},cursorHandHook{};
    if(ScrapRuntime::ready.load()||MarketRuntime::ready.load()) {
        const InlineHookRequest clientRequest{.structSize=InlineHookRequestSize,.rva=Native::ClientPlaceRva,
            .expected=Native::ClientPlaceEntry.data(),.expectedSize=static_cast<unsigned>(Native::ClientPlaceEntry.size()),
            .target=reinterpret_cast<void*>(ScrapRuntime::ClientPlace)};
        if(service->stageInlineHook(context,transaction,&clientRequest,&clientPlaceHook)!=Result::Success)return fail();
    }
    if(ScrapRuntime::ready.load()||ShopSales::ready.load()) {
        if(!service->stageBytePatch||!ScrapRuntime::nextPut||!ScrapRuntime::nextTake||!ScrapRuntime::nextActivate)return fail();
        const std::array<std::pair<std::uintptr_t,ScrapRuntime::CursorGridFn>,2> routes{{
            {Native::GridVtableRva+26*8,ScrapRuntime::Take},{Native::GridVtableRva+28*8,ScrapRuntime::Put}}};
        for(unsigned i=0;i<routes.size();++i) {
            if(i==0&&!ScrapRuntime::ready.load())continue;
            const auto before=i==0?ScrapRuntime::nextTake:ScrapRuntime::nextPut;const auto after=routes[i].second;
            const BytePatchRequest request{.structSize=BytePatchRequestSize,.rva=routes[i].first,
                .expected=&before,.expectedSize=sizeof(before),.bytes=&after,.size=sizeof(after)};
            OperationHandle operation{};if(service->stageBytePatch(context,transaction,&request,&operation)!=Result::Success)return fail();
        }
        const auto activateBefore=ScrapRuntime::nextActivate;const auto activateAfter=ScrapRuntime::Activate;
        const BytePatchRequest activateRequest{.structSize=BytePatchRequestSize,.rva=Native::GridVtableRva+32*8,
            .expected=&activateBefore,.expectedSize=sizeof(activateBefore),.bytes=&activateAfter,.size=sizeof(activateAfter)};
        OperationHandle activateOperation{};
        if(service->stageBytePatch(context,transaction,&activateRequest,&activateOperation)!=Result::Success)return fail();
    }
    if(ScrapRuntime::ready.load()) {
        const InlineHookRequest gridRequest{.structSize=InlineHookRequestSize,.rva=Native::GridBindRva,
            .expected=Native::GridBindEntry.data(),.expectedSize=static_cast<unsigned>(Native::GridBindEntry.size()),.target=reinterpret_cast<void*>(ScrapRuntime::BindPlayer)};
        if(service->stageInlineHook(context,transaction,&gridRequest,&gridHook)!=Result::Success)return fail();
        const InlineHookRequest cellRequest{.structSize=InlineHookRequestSize,.rva=Native::CellItemRva,
            .expected=Native::CellItemEntry.data(),.expectedSize=static_cast<unsigned>(Native::CellItemEntry.size()),
            .target=reinterpret_cast<void*>(ScrapRuntime::CellItem)};
        if(service->stageInlineHook(context,transaction,&cellRequest,&cellItemHook)!=Result::Success)return fail();
        if(ScrapRuntime::Cursor::available.load()) {
            const InlineHookRequest handRequest{.structSize=InlineHookRequestSize,.rva=0x14e990,
                .expected=Native::CursorHandEntry.data(),.expectedSize=static_cast<unsigned>(Native::CursorHandEntry.size()),
                .target=reinterpret_cast<void*>(ScrapRuntime::Cursor::Hand)};
            if(service->stageInlineHook(context,transaction,&handRequest,&cursorHandHook)!=Result::Success)return fail();
            const std::array<void*,2> cursorTargets{reinterpret_cast<void*>(ScrapRuntime::Cursor::Frames),reinterpret_cast<void*>(ScrapRuntime::Cursor::Draw)};
            for(unsigned i=0;i<cursorTargets.size();++i) {
                OperationHandle relayOperation{},callOperation{};std::uint64_t relayRva{};
                const RelayRequest relay{.structSize=RelayRequestSize,.target=cursorTargets[i]};
                if(service->stageRelay(context,transaction,&relay,&relayOperation,&relayRva)!=Result::Success)return fail();
                const auto bytes=i==0?std::span<const unsigned char>(Native::CursorFramesCall):std::span<const unsigned char>(Native::CursorDrawCall);
                const Rel32PatchRequest call{.structSize=Rel32PatchRequestSize,.rva=i==0?0x14ea80ull:0x14ec7aull,
                    .expected=bytes.data(),.expectedSize=5,.kind=D2RL::Rel32PatchKind::Call,.targetRva=relayRva,.size=5};
                if(service->stageRel32Patch(context,transaction,&call,&callOperation)!=Result::Success)return fail();
            }
        }
    }
    OperationHandle permanentHook{},thinkHook{};
    const InlineHookRequest permanentRequest{.structSize=InlineHookRequestSize,.rva=Native::PermanentRva,
        .expected=Native::PermanentEntry.data(),.expectedSize=static_cast<unsigned>(Native::PermanentEntry.size()),.target=reinterpret_cast<void*>(PermanentStock)};
    if(service->stageInlineHook(context,transaction,&permanentRequest,&permanentHook)!=Result::Success)return fail();
    const InlineHookRequest thinkRequest{.structSize=InlineHookRequestSize,.rva=Native::NpcThinkRva,
        .expected=Native::NpcThinkEntry.data(),.expectedSize=static_cast<unsigned>(Native::NpcThinkEntry.size()),.target=reinterpret_cast<void*>(ThinkNpc)};
    if(service->stageInlineHook(context,transaction,&thinkRequest,&thinkHook)!=Result::Success)return fail();
    const std::array<void*,5> targets{reinterpret_cast<void*>(FillStock),reinterpret_cast<void*>(StorePage),
        reinterpret_cast<void*>(PanelNpcClass),reinterpret_cast<void*>(OverflowGrid),reinterpret_cast<void*>(TownVendorPurchaseBridge)};
    std::array<std::uint64_t,5> relays{};
    for(unsigned i=0;i<targets.size();++i) {
        OperationHandle operation{};
        const RelayRequest relay{.structSize=RelayRequestSize,.target=targets[i]};
        if(service->stageRelay(context,transaction,&relay,&operation,&relays[i])!=Result::Success)return fail();
    }
    struct Redirect {std::uintptr_t rva;std::span<const unsigned char> bytes;unsigned relay;};
    const Redirect redirects[]{
        {Native::StockCallRva,Native::StockCall,0},{Native::PageCallRva,Native::PageCall,1},
        {0x241271,Native::ModeClassCall,2},{0x2414f2,Native::TabClassCall,2},{0x54128f,Native::OverflowCall,3},
        {0x53d976,Native::PurchaseAllowedCall,4}};
    for(const auto& redirect:redirects) {
        OperationHandle operation{};
        const Rel32PatchRequest call{.structSize=Rel32PatchRequestSize,.rva=redirect.rva,
            .expected=redirect.bytes.data(),.expectedSize=5,.kind=D2RL::Rel32PatchKind::Call,.targetRva=relays[redirect.relay],.size=5};
        if(service->stageRel32Patch(context,transaction,&call,&operation)!=Result::Success)return fail();
    }
    CommitResult result{};result.structSize=CommitResultSize;
    if(service->commit(context,transaction,&result)!=Result::Success||result.result!=Result::Success)return fail();
    void* a=nullptr;void* b=nullptr;void* c=nullptr;
    if(service->getInlineHookOriginal(context,transaction,serviceHook,&a)!=Result::Success
        ||service->getInlineHookOriginal(context,transaction,menuHook,&b)!=Result::Success
        ||service->getInlineHookOriginal(context,transaction,descriptorHook,&c)!=Result::Success||!a||!b||!c)return fail();
    originalService.store(reinterpret_cast<ServiceFn>(a));
    originalBuild.store(reinterpret_cast<BuildFn>(b));
    originalDescriptors.store(reinterpret_cast<DescriptorFn>(c));
    if(sessionHook){void* session{};if(service->getInlineHookOriginal(context,transaction,sessionHook,&session)!=Result::Success||!session)return fail();originalSession=reinterpret_cast<SessionFn>(session);}
    if(priceHook){void* price{};if(service->getInlineHookOriginal(context,transaction,priceHook,&price)!=Result::Success||!price)return fail();StockSwitch::originalPrice=reinterpret_cast<StockSwitch::PriceFn>(price);}
    if(clientPlaceHook){void* place{};if(service->getInlineHookOriginal(context,transaction,clientPlaceHook,&place)!=Result::Success||!place)return fail();ScrapRuntime::nextClientPlace.store(reinterpret_cast<ScrapRuntime::ClientPlaceFn>(place));}
    if(gridHook) {
        void* bind{};if(service->getInlineHookOriginal(context,transaction,gridHook,&bind)!=Result::Success||!bind)return fail();
        ScrapRuntime::originalBindPlayer.store(reinterpret_cast<ScrapRuntime::BindPlayerFn>(bind));
        void* cell{};
        if(service->getInlineHookOriginal(context,transaction,cellItemHook,&cell)!=Result::Success||!cell)return fail();
        ScrapRuntime::nextCellItem.store(reinterpret_cast<ScrapRuntime::CellItemFn>(cell));
        if(cursorHandHook) {
            void* hand{};if(service->getInlineHookOriginal(context,transaction,cursorHandHook,&hand)!=Result::Success||!hand)return fail();
            ScrapRuntime::Cursor::nextHand.store(reinterpret_cast<ScrapRuntime::Cursor::HandFn>(hand));
        }
    }
    void* think{};
    if(service->getInlineHookOriginal(context,transaction,thinkHook,&think)!=Result::Success||!think)return fail();
    originalNpcThink.store(reinterpret_cast<NpcThinkFn>(think));
    void* permanent{};
    if(service->getInlineHookOriginal(context,transaction,permanentHook,&permanent)!=Result::Success||!permanent)return fail();
    originalPermanent.store(reinterpret_cast<PermanentFn>(permanent));
    return true;
}

constexpr D2RL::PluginInfo Info{.infoSize=D2RL::PluginInfoSize,.abiVersion=D2RL_PLUGIN_ABI_VERSION,
    .id="madmike-town-vendor",.name="The Curator",.version=Version,.author="MadMike",
    .description="A configurable merchant beside each town stash, with Trade, independent Salvage and a persistent offline Market.",
    .flags=D2RL::PluginFlags::Shared|D2RL::PluginFlags::ModScopedOnly|D2RL::PluginFlags::NativeHooks};
}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept ->const D2RL::PluginInfo* {return &TownVendor::Info;}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept ->bool {
    using namespace TownVendor;
    try {
        if(!context||context->GetApi()==nullptr||context->loadScope!=D2RL::LoadScope::Mod||!context->exeBase||!context->modDirectory)return false;
        imageBase=context->exeBase;owner=context;
        std::string setupError;const auto setup=Setup::Ensure(context,setupError);
        if(setup==Setup::Result::Failed)return false;
        if(setup==Setup::Result::Installed){
            Setup::ShowInstalledNotice();
            return true; // Remain inactive until a complete restart loads the new data.
        }
        auto package=std::filesystem::path(context->modDirectory);
        if(!std::filesystem::is_regular_file(package/L"data/global/excel/monstats.txt")&&context->activeMod) {
            const auto mod=std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(context->activeMod)));
            if(mod.has_parent_path()||mod.is_absolute())return false;
            package/=mod.native()+std::wstring(L".mpq");
        }
        if(!ReadCatalog(package,catalog)) {context->LogError("Town Vendor: Curator NPC data is missing from the active mod.");return false;}
        if(!context->EnsureConfig())return false;
        std::string configError,effectiveConfig;std::vector<unsigned char> marketBytes;
        if(!ReadSettings(context,stockSettings,configError,&effectiveConfig,&marketBytes)){context->LogError(configError.c_str());return false;}
        configured.store(stockSettings.enabled);
        for(unsigned i=0;i<catalog.npcClasses.size();++i) {
            traders[i]=MakeService(catalog.npcClasses[i],true);inactives[i]=MakeService(catalog.npcClasses[i],false);
        }
        const D2RL::MutationService* mutations{};
        const D2RL::LifecycleService* lifecycle{};
        if(context->QueryService(&mutations)!=D2RL::ServiceQueryResult::Success
            ||!D2RL::HasMutationServiceField(mutations,D2RL::MutationServiceStageRelayFieldEnd)
            ||!mutations->beginTransaction||!mutations->stageInlineHook||!mutations->stageRelay||!mutations->stageRel32Patch
            ||!mutations->commit||!mutations->getInlineHookOriginal||!mutations->cancelTransaction
            ||context->QueryService(&dataTables)!=D2RL::ServiceQueryResult::Success
            ||!D2RL::HasDataTableServiceField(dataTables,D2RL::DataTableServiceRequiredSize)||!dataTables->getTable||!dataTables->findRowByCode
            ||context->QueryService(&lifecycle)!=D2RL::ServiceQueryResult::Success
            ||!D2RL::HasLifecycleServiceField(lifecycle,D2RL::LifecycleServiceRequiredSize)
            ||!lifecycle->registerDataTablesLoadedListener||!lifecycle->registerGameplayEventListener
            ||context->QueryService(&threads)!=D2RL::ServiceQueryResult::Success
            ||!D2RL::HasThreadServiceField(threads,D2RL::ThreadServiceRequiredSize)||!threads->runOnUiThread
            ||context->QueryService(&widgets)!=D2RL::ServiceQueryResult::Success
            ||!D2RL::HasWidgetServiceField(widgets,D2RL::WidgetServiceSetWidgetRectFieldEnd)
            ||!widgets->findPanel||!widgets->findWidget||!widgets->getText||!widgets->setText||!widgets->setWidgetVisible||!widgets->setWidgetEnabled
            ||!widgets->getWidgetState||!widgets->getWidgetRect||!widgets->setWidgetRect) {
            context->LogError("Town Vendor requires mutation relays, table lookup, lifecycle, UI-thread and widget-text services.");return false;
        }
        const auto core=GetModuleHandleW(L"D2RCore.dll");
        if(!core)return false;
        stringId=reinterpret_cast<decltype(stringId)>(GetProcAddress(core,"GetNamespacedStringIdOrDefault"));
        stringText=reinterpret_cast<decltype(stringText)>(GetProcAddress(core,"GetNamespacedStringById"));
        if(!stringId||!stringText){context->LogError("Town Vendor requires the public namespaced string helpers.");return false;}
        for(const auto& guard:Native::Guards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size()))) {
            char message[192]{};
            std::snprintf(message,sizeof(message),"Town Vendor refused an unvalidated native contract at RVA 0x%llX; no hooks were installed.",static_cast<unsigned long long>(guard.rva));
            context->LogError(message);return false;
        }
        if(!stockSettings.alternateEntries.empty()){
            for(const auto& guard:Native::StockSwitchGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size()))){context->LogError("Curator refused an unvalidated stock switch contract; no hooks installed.");return false;}
            clearStock=At<ClearStockFn>(0x502f00);sendShopCommand=At<SendShopFn>(0xec730);
            for(auto& profile:generatedProfile)profile=2;
        }
        if(!stockSettings.alternateEntries.empty()&&stockSettings.alternateGoldPrice>0)
            for(const auto& guard:Native::AlternatePriceGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size()))){context->LogError("Curator refused an unvalidated alternate-stock price contract; no hooks installed.");return false;}
        if(stockSettings.hasShop&&!StockSwitch::Initialize(context)){context->LogError("Curator stock-switch panel services are unavailable.");return false;}
        originalFill=At<FillFn>(0x53c9f0);generateItem=At<GenerateFn>(0x540ea0);originalStorePage=At<StorePageFn>(0x372c10);
        originalClass=At<ClassFn>(0x349860);originalFreeGrid=At<FreeGridFn>(0x3865b0);
        originalPurchaseAllowed=At<PurchaseAllowedFn>(0x374370);
        clientUnit=At<ClientUnitFn>(0x9a5d0);unitBank=At<BankFn>(0x34a0e0);npcRecord=At<RecordFn>(0x502b70);
        interactionCount=At<InteractCountFn>(0x5448b0);idleNpc=At<IdleFn>(0x4a6d10);
        walkNpc=At<WalkFn>(0x4a7240);setupWalk=At<WalkSetupFn>(0x4a7270);scheduleAi=At<AiEventFn>(0x48b720);deleteAi=At<DeleteAiEventFn>(0x48b890);localSlot=At<LocalSlotFn>(0x8b2d0);localUnit=At<LocalUnitFn>(0x9a480);
        offline=At<ActionFn>(0x8d4b0);
        tradeAction=At<ActionFn>(Native::TradeActionRva);cancelAction=At<ActionFn>(0x112c30);
        menuPosition=At<PositionFn>(0x114e20);createMenu=At<CreateMenuFn>(0x1e90e0);addEntry=At<AddEntryFn>(0x1e9030);
        bool scrapContract=true;
        for(const auto& guard:Native::ScrapGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size())))scrapContract=false;
        const bool inputRoutes=mutations->stageBytePatch&&ScrapRuntime::PrepareCursorRoutes(core);
        if(!inputRoutes)scrapContract=false;
        ScrapRuntime::nativeLayoutReady.store(scrapContract);
        if(stockSettings.hasShop)for(const auto& guard:Native::ShopGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size()))){context->LogError("Curator refused an unvalidated vendor grid binding; no hooks installed.");return false;}
        if(stockSettings.hasShop&&!ShopSales::Initialize(context,inputRoutes)){context->LogError("Curator Trade requires validated inventory input routes to prevent selling; no hooks installed.");return false;}
        bool cursorContract=true;
        for(const auto& guard:Native::CursorGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size())))cursorContract=false;
        ScrapRuntime::Cursor::available.store(cursorContract);
        if(cursorContract)ScrapRuntime::Cursor::Bind();
        else context->LogWarn("Town Vendor: single-item Scrap cursor is unavailable on this unvalidated cursor renderer; batch Scrap remains available.");
        std::string scrapError;
        if(stockSettings.hasSalvage&&!ScrapRuntime::Initialize(context,package,effectiveConfig,scrapError)) {
            if(!scrapError.empty())context->LogWarn(("Town Vendor: Scrap unavailable: "+scrapError).c_str());
        }
        std::string marketError;
        if(stockSettings.hasMarket&&!MarketRuntime::Initialize(context,package,effectiveConfig,std::move(marketBytes),marketError)&&!marketError.empty())context->LogWarn(("Town Vendor: Market unavailable: "+marketError).c_str());
        const D2RL::Lifecycle::DataTablesLoadedListener tableListener{.structSize=D2RL::Lifecycle::DataTablesLoadedListenerSize,.callback=TablesLoaded};
        const D2RL::Lifecycle::GameplayEventListener joinListener{.structSize=D2RL::Lifecycle::GameplayEventListenerSize,
            .kind=D2RL::Lifecycle::GameplayEventKind::GameJoined,.callback=Gameplay};
        const D2RL::Lifecycle::GameplayEventListener leaveListener{.structSize=D2RL::Lifecycle::GameplayEventListenerSize,
            .kind=D2RL::Lifecycle::GameplayEventKind::GameLeft,.callback=Gameplay};
        const D2RL::Lifecycle::GameplayEventListener levelListener{.structSize=D2RL::Lifecycle::GameplayEventListenerSize,
            .kind=D2RL::Lifecycle::GameplayEventKind::LevelChanged,.callback=Gameplay};
        D2RL::Lifecycle::ListenerHandle a{},b{},c{},d{};
        if(lifecycle->registerDataTablesLoadedListener(context,&tableListener,&a)!=D2RL::Lifecycle::Result::Success
            ||lifecycle->registerGameplayEventListener(context,&joinListener,&b)!=D2RL::Lifecycle::Result::Success
            ||lifecycle->registerGameplayEventListener(context,&leaveListener,&c)!=D2RL::Lifecycle::Result::Success
            ||lifecycle->registerGameplayEventListener(context,&levelListener,&d)!=D2RL::Lifecycle::Result::Success
            ||!Install(context,mutations)){context->LogError("Town Vendor could not commit its native hooks.");return false;}
        installed.store(true,std::memory_order_release);
        context->LogInfo("The Curator installed: separate merchant identities in five towns, native Trade, configurable stock and independent Scrap when available; offline play only.");
        return true;
    } catch(...) {
        if(context)context->LogError("Town Vendor could not initialize safely.");return false;
    }
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin(const D2RL::PluginContext*) noexcept {
    TownVendor::installed.store(false,std::memory_order_release);
    TownVendor::menuPending.store(false);
    TownVendor::ShopSales::ready.store(false);
    TownVendor::ScrapRuntime::ready.store(false);
    TownVendor::ScrapRuntime::nativeLayoutReady.store(false);
    TownVendor::ScrapRuntime::Reset();
    TownVendor::MarketRuntime::ready.store(false);
    TownVendor::MarketRuntime::Reset();
    for(auto& ready:TownVendor::bankReady)ready.store(false,std::memory_order_release);
    // The loader restores the owned hooks and cancels queued UI callbacks.
}
