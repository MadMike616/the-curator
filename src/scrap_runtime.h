#pragma once
#include "scrap_layouts.h"
#include <deque>
#include <mutex>
#include <random>
#include <memory>

namespace TownVendor::ScrapRuntime {
using namespace D2RL;
const InventoryService* inventory{};
const ItemService* items{};
const PanelService* panels{};
Panels::RegistrationHandle panel{};
Inventory::PageRegistrationHandle page{};
Scrap::Settings settings;
Scrap::Definitions definitions;
std::atomic_bool ready{},open{},busy{},scheduled{},monitoring{};
std::atomic_uint64_t epoch{1};
std::atomic_int observedPage{-1};
std::atomic_uint merchantId{};
std::atomic_uint currentTown{},openedTown{};
std::atomic_bool nativeLayoutReady{};
using BindPlayerFn=void(__fastcall*)(void*,void*) noexcept;
std::atomic<BindPlayerFn> originalBindPlayer{};
struct GridCapture {void* grid{};void* player{};bool conflicted{};};
thread_local GridCapture* bindingCapture{};

bool WidgetNamed(void* widget,std::string_view expected) noexcept {
    const char* text{};if(!Read(widget,8,text)||!text)return false;
    for(unsigned i=0;i<=expected.size();++i) {
        char actual{};if(!Read(text,i,actual)||actual!=(i<expected.size()?expected[i]:'\0'))return false;
    }
    return true;
}
void __fastcall BindPlayer(void* grid,void* selectedPlayer) noexcept {
    if(const auto next=originalBindPlayer.load(std::memory_order_acquire))next(grid,selectedPlayer);
    auto* capture=bindingCapture;if(!capture||!nativeLayoutReady.load())return;
    void* vtable{};void* parent{};Head selected{};
    if(!Read(grid,0,vtable)||vtable!=At<void*>(Native::GridVtableRva)||!Read(grid,0x30,parent)
        ||!WidgetNamed(grid,"madmike-town-vendor/Grid")||!WidgetNamed(parent,"madmike-town-vendor/Scrap")
        ||!Read(selectedPlayer,0,selected)||selected.type!=0)return;
    if(capture->grid&&capture->grid!=grid){capture->conflicted=true;return;}
    capture->grid=grid;capture->player=selectedPlayer;
}
struct CaptureScope {
    GridCapture capture;GridCapture* previous{bindingCapture};
    CaptureScope() noexcept {bindingCapture=&capture;}
    ~CaptureScope(){bindingCapture=previous;}
    int Page() const noexcept {
        // The SDK applies the page immediately after BindPlayer returns. Only
        // this synchronous Open scope retains the grid pointer; none survives it.
        void* actualPlayer{};unsigned width{},height{},type{},id{};unsigned char selected{};Head head{};
        if(!capture.grid||capture.conflicted||!Read(capture.grid,0x5d0,actualPlayer)||actualPlayer!=capture.player
            ||!Read(capture.player,0,head)||!Read(capture.grid,0x5c4,id)||id!=head.id
            ||!Read(capture.grid,0x5c8,type)||type!=0||!Read(capture.grid,0x628,width)||width!=10
            ||!Read(capture.grid,0x62c,height)||height!=10||!Read(capture.grid,0x630,selected)||selected<6||selected>252)return -1;
        return selected;
    }
};
std::mt19937_64 randomEngine;
enum class Kind {Process,Return,ToPage,FromPage,CursorPut,CursorTake,Synchronize,Single};
struct Request {Kind kind{};std::uint64_t game{},session{};PlayerHandle player{};std::vector<Items::ItemInfo> inputs;unsigned x{},y{};std::uint64_t targeting{};};
struct Cell {int x{},y{};};
using CursorGridFn=bool(__fastcall*)(void*,const Cell*) noexcept;
CursorGridFn nextPut{},nextTake{};
using ActivateFn=void(__fastcall*)(void*,Cell) noexcept;
using CellItemFn=void*(__fastcall*)(void*,const Cell*) noexcept;
ActivateFn nextActivate{};
std::atomic<CellItemFn> nextCellItem{};
std::atomic_bool routingFault{};
std::mutex queueMutex;
std::deque<Request> requests;
bool InRange() noexcept;
bool Queue(Request request);
#include "scrap_cursor.h"

bool SameItem(const Items::ItemInfo& a,const Items::ItemInfo& b) noexcept {
    return a.runtimeId==b.runtimeId&&a.itemSeed==b.itemSeed&&a.generationSeed==b.generationSeed
        &&a.code==b.code&&a.quality==b.quality&&a.quantity==b.quantity&&a.container==b.container
        &&a.inventoryPage==b.inventoryPage&&a.x==b.x&&a.y==b.y;
}
bool MatchesClientSnapshot(const Items::ItemInfo& client,const Items::ItemInfo& server) noexcept {
    // The native client does not receive the saved starting seed (it reports
    // zero). Resolve by session, player, runtime identity and unchanged source
    // properties; mutation always uses the freshly enumerated server handle.
    return client.runtimeId==server.runtimeId&&client.classId==server.classId&&client.code==server.code
        &&(!client.itemSeed||client.itemSeed==server.itemSeed)
        &&(!client.generationSeed||client.generationSeed==server.generationSeed)
        &&client.quality==server.quality&&client.quantity==server.quantity&&client.container==server.container
        // A held item has no meaningful storage cell. Each side can retain its
        // previous page/coordinates. Work additionally proves it is the actual
        // current server cursor item before moving it.
        &&(client.container==Items::ItemContainer::Cursor
            ||(client.inventoryPage==server.inventoryPage&&client.x==server.x&&client.y==server.y));
}
Inventory::IterationAction __cdecl Collect(const PluginContext*,const Items::ItemInfo* item,void* context) noexcept {
    auto& output=*static_cast<std::vector<Items::ItemInfo>*>(context);
    // ReadItems reserves this bound before entering the noexcept SDK callback.
    if(item&&output.size()<4096)output.push_back(*item);
    return output.size()<4096?Inventory::IterationAction::Continue:Inventory::IterationAction::Stop;
}
bool ReadItems(PlayerHandle player,unsigned mask,std::vector<Items::ItemInfo>& output) {
    output.clear();output.reserve(4096);const Inventory::ItemFilter filter{.structSize=Inventory::ItemFilterSize,.containerMask=mask};
    return inventory->forEachInventoryItem(owner,player,&filter,Collect,&output)==Inventory::Result::Success;
}
struct Projection {Items::ItemInfo item{};std::uint64_t game{};int physicalPage{-1};bool awaitingPlacement{};};
struct Reward {Items::ItemInfo item{};std::uint64_t game{};};
std::mutex rewardMutex;
std::array<Reward,256> rewards;
unsigned rewardCount{};
std::atomic_bool recoveredSavedPage{};
bool SameReward(const Items::ItemInfo& a,const Items::ItemInfo& b) noexcept {
    return a.runtimeId==b.runtimeId&&a.classId==b.classId&&a.code==b.code&&a.quality==b.quality
        &&a.itemSeed==b.itemSeed&&a.generationSeed==b.generationSeed;
}
void ReleaseReward(const Items::ItemInfo& item) noexcept {
    std::lock_guard lock(rewardMutex);
    for(unsigned i=0;i<rewardCount;++i)if(SameReward(rewards[i].item,item)) {
        rewards[i]=rewards[--rewardCount];return;
    }
}
bool ProtectReward(const Items::ItemInfo& item) noexcept {
    std::lock_guard lock(rewardMutex);
    for(unsigned i=0;i<rewardCount;++i)if(SameReward(rewards[i].item,item)){rewards[i]={item,generation.load()};return true;}
    if(rewardCount==rewards.size())return false;
    rewards[rewardCount++]={item,generation.load()};return true;
}
bool IsReward(const Items::ItemInfo& item) noexcept {
    if(item.container!=Items::ItemContainer::CustomPage||item.inventoryPage!=observedPage.load())return false;
    std::lock_guard lock(rewardMutex);
    for(unsigned i=0;i<rewardCount;++i)if(rewards[i].game==generation.load()&&SameReward(rewards[i].item,item))return true;
    return false;
}
std::mutex projectionMutex;
std::unordered_map<unsigned,Projection> projections;
using ClientPlaceFn=void(__fastcall*)(unsigned short,unsigned short,unsigned char,void*,void*) noexcept;
std::atomic<ClientPlaceFn> nextClientPlace{};
using MarketPlacementFn=bool(*)(unsigned short,unsigned short,unsigned char,void*,void*,unsigned char&) noexcept;
std::atomic<MarketPlacementFn> marketPlacement{};
bool TrackProjection(const Items::ItemInfo& item,int x=-1,int y=-1,bool prepare=false) {
    const auto selected=observedPage.load();if(selected<6||selected>252)return false;
    auto copy=item;copy.container=Items::ItemContainer::CustomPage;copy.inventoryPage=selected;copy.x=x;copy.y=y;
    std::lock_guard lock(projectionMutex);
    if(!projections.contains(item.runtimeId)&&projections.size()>=256)return false;
    const auto previous=projections.find(item.runtimeId);
    const bool awaiting=prepare||(previous!=projections.end()&&previous->second.awaitingPlacement);
    projections[item.runtimeId]={copy,generation.load(),selected,awaiting};return true;
}
void UntrackProjection(unsigned id) noexcept {std::lock_guard lock(projectionMutex);projections.erase(id);}
bool GetProjection(unsigned id,Projection& out) noexcept {
    std::lock_guard lock(projectionMutex);const auto found=projections.find(id);
    if(found==projections.end()||found->second.game!=generation.load()||found->second.physicalPage!=observedPage.load())return false;
    out=found->second;return true;
}
bool NativeProjectionMatches(void* item,const Projection& projection) noexcept {
    Head head{};void* data{};unsigned seed{};
    return Read(item,0,head)&&head.type==4&&head.id==projection.item.runtimeId
        &&head.classId==projection.item.classId&&Read(item,0x10,data)&&data&&Read(data,0x10,seed)
        &&(!seed||seed==projection.item.itemSeed);
}
bool ProjectionFits(const Projection& projection,unsigned x,unsigned y) noexcept {
    const auto definition=definitions.find(projection.item.code);
    return definition!=definitions.end()&&x<10&&y<10&&definition->second.width<=10-x&&definition->second.height<=10-y;
}
void __fastcall ClientPlace(unsigned short x,unsigned short y,unsigned char receivedPage,void* player,void* item) noexcept {
    auto selected=receivedPage;
    if(const auto market=marketPlacement.load();market&&market(x,y,receivedPage,player,item,selected)){
        if(const auto next=nextClientPlace.load())next(x,y,selected,player,item);return;
    }
    try {
        Head head{};Projection projection;
        if(installed.load()&&ready.load()&&!routingFault.load()&&gameActive.load()&&offline&&offline()
            &&player==LocalUnit()&&Read(item,0,head)&&GetProjection(head.id,projection)
            &&projection.physicalPage>6&&NativeProjectionMatches(item,projection)
            &&(receivedPage==6||receivedPage==projection.physicalPage)
            &&projection.awaitingPlacement&&ProjectionFits(projection,x,y)
            &&(projection.item.x<0||projection.item.x==x)&&(projection.item.y<0||projection.item.y==y)) {
            selected=static_cast<unsigned char>(projection.physicalPage);
            std::lock_guard lock(projectionMutex);const auto found=projections.find(head.id);
            if(found!=projections.end())found->second.awaitingPlacement=false;
        } else if(player==LocalUnit()&&Read(item,0,head)&&GetProjection(head.id,projection)&&projection.physicalPage>6) {
            // A later unrelated update must never inherit an old destination.
            // Relearn ownership on the game queue before any further UI repair.
            UntrackProjection(head.id);
            if(open.load()&&receivedPage==6) {
                PlayerHandle handle{};
                if(inventory->getLocalPlayer(owner,&handle)==Inventory::Result::Success)
                    Queue({Kind::Synchronize,generation.load(),epoch.load(),handle,{}});
            }
        }
    }catch(...) {} // Delegate the original update if ownership cannot be proved.
    if(const auto next=nextClientPlace.load())next(x,y,selected,player,item);
}
struct ProjectionRefresh {std::uint64_t game{};std::vector<Items::ItemInfo> items;};
void __cdecl RefreshProjection(const PluginContext*,void* token) noexcept {
    std::unique_ptr<ProjectionRefresh> refresh(static_cast<ProjectionRefresh*>(token));
    try {
        if(!refresh||refresh->game!=generation.load()||!installed.load()||!ready.load()||routingFault.load()||!gameActive.load()||!offline||!offline())return;
        PlayerHandle player{};if(inventory->getLocalPlayer(owner,&player)!=Inventory::Result::Success)return;
        std::vector<Items::ItemInfo> clientItems;
        if(!ReadItems(player,Items::ContainerBit(Items::ItemContainer::CustomPage),clientItems))return;
        for(const auto& server:refresh->items) {
            Projection projection;
            if(!GetProjection(server.runtimeId,projection)||!SameItem(server,projection.item)||projection.physicalPage<=6)continue;
            const auto found=std::find_if(clientItems.begin(),clientItems.end(),[&](const auto& client){
                auto normalized=client;normalized.inventoryPage=projection.physicalPage;
                return client.inventoryPage==6&&MatchesClientSnapshot(normalized,server);
            });
            if(found==clientItems.end()||server.x<0||server.y<0||!ProjectionFits(projection,static_cast<unsigned>(server.x),static_cast<unsigned>(server.y)))continue;
            void* native=clientUnit(server.runtimeId,4);
            if(!NativeProjectionMatches(native,projection))continue;
            // Reuse the complete native client update: detach, resolve the page
            // record, attach to the correct grid, and update page/coordinates.
            // Merely changing the item's page byte would leave hit-testing wrong.
            if(const auto next=nextClientPlace.load())next(static_cast<unsigned short>(server.x),static_cast<unsigned short>(server.y),
                static_cast<unsigned char>(projection.physicalPage),LocalUnit(),native);
        }
    }catch(...){owner->LogWarn("Town Vendor Scrap: client page refresh could not finish; the authoritative saved items were not changed.");}
}
void QueueProjectionRefresh(std::vector<Items::ItemInfo> values) {
    if(values.empty())return;
    auto job=std::make_unique<ProjectionRefresh>(ProjectionRefresh{generation.load(),std::move(values)});
    if(threads->runOnUiThread(owner,RefreshProjection,job.get())==Threads::Result::Success)job.release();
    else owner->LogWarn("Town Vendor Scrap: client page refresh could not be queued; reopen Scrap to retry.");
}
bool Move(PlayerHandle player,const Items::ItemInfo& item,Items::ItemContainer destination) noexcept {
    if(destination==Items::ItemContainer::CustomPage) {
        try {if(!TrackProjection(item,-1,-1,true))return false;}catch(...){return false;}
    }
    Items::ExistingItemOperation operation{};operation.structSize=Items::ExistingItemOperationSize;
    operation.kind=Items::ExistingItemOperationKind::Move;operation.item=item.handle;
    operation.move.destination={.structSize=Items::ItemDestinationSize,.container=destination,
        .placement=Items::Placement::Automatic,.customPageHandle=destination==Items::ItemContainer::CustomPage?page:0};
    const Items::ExistingItemTransaction transaction{.structSize=Items::ExistingItemTransactionSize,.player=player,.operationCount=1,.operations=&operation};
    Items::ExistingItemTransactionResult result{};result.structSize=Items::ExistingItemTransactionResultSize;
    const auto outcome=items->executeExistingItemTransaction(owner,&transaction,&result);
    if(outcome!=Items::Result::Success){if(destination==Items::ItemContainer::CustomPage)UntrackProjection(item.runtimeId);return false;}
    if(destination==Items::ItemContainer::CustomPage) {
        Items::ItemInfo after{};after.structSize=Items::ItemInfoSize;
        if(items->getItemInfo(owner,item.handle,&after)!=Items::Result::Success||after.container!=Items::ItemContainer::CustomPage
            ||after.inventoryPage!=observedPage.load()) {
            routingFault.store(true);
            UntrackProjection(item.runtimeId);
            owner->LogError("Town Vendor Scrap: the loader did not place the item on its bound page. Scrap is closing; another page will not be borrowed.");return false;
        }
        try {TrackProjection(after,after.x,after.y);QueueProjectionRefresh({after});}catch(...){owner->LogWarn("Town Vendor Scrap: the item was placed, but its client page refresh needs reopening Scrap.");}
    } else {UntrackProjection(item.runtimeId);ReleaseReward(item);}
    return true;
}
struct PendingRoll {PlayerHandle player{};Items::ItemInfo item{};std::uint64_t game{};Scrap::RollResult roll;};
std::mutex pendingMutex;
std::vector<PendingRoll> pendingRolls;
bool SamePending(const PendingRoll& value,PlayerHandle player,const Items::ItemInfo& item) noexcept {
    return value.player==player&&value.game==generation.load()&&value.item.runtimeId==item.runtimeId
        &&value.item.classId==item.classId&&value.item.code==item.code&&value.item.quality==item.quality
        &&value.item.quantity==item.quantity&&value.item.itemSeed==item.itemSeed&&value.item.generationSeed==item.generationSeed;
}
bool ProcessItem(PlayerHandle player,const Items::ItemInfo& item,bool& failed) {
    if(IsReward(item))return false;
    const auto* rule=Scrap::Match(settings,definitions,item.code,static_cast<unsigned>(item.quality),item.qualityRecordId);
    if(!rule)return false;
    Scrap::RollResult roll;
    {
        std::lock_guard lock(pendingMutex);
        auto existing=std::find_if(pendingRolls.begin(),pendingRolls.end(),[&](const auto& value){return SamePending(value,player,item);});
        if(existing!=pendingRolls.end())roll=existing->roll;
        else {
            if(pendingRolls.size()>=4096)return false;
            if(rule->lottery)roll=Scrap::RollLottery(settings.lottery,[](std::uint64_t upper){return std::uniform_int_distribution<std::uint64_t>(0,upper-1)(randomEngine);});
            else roll=Scrap::RollRecipe(*rule,[](std::uint64_t upper){return std::uniform_int_distribution<std::uint64_t>(0,upper-1)(randomEngine);});
            pendingRolls.push_back({player,item,generation.load(),roll});
        }
    }
    std::array<Items::ItemCreateSpec,Items::MaxTransactionOutputs> outputs{};
    std::array<ItemHandle,Items::MaxTransactionOutputs> handles{};
    if(roll.rewards.size()>outputs.size())return false;
    for(unsigned i=0;i<roll.rewards.size();++i) {
        auto& spec=outputs[i];const auto& reward=roll.rewards[i];
        spec.structSize=Items::ItemCreateSpecSize;spec.code=reward.code;spec.quality=static_cast<Items::Quality>(reward.quality);
        spec.qualityRecordId=reward.record;
        if(reward.record!=Scrap::RandomRecord&&reward.quality==7)spec.flags=Items::ItemCreateFlagBit(Items::ItemCreateFlag::AllowDuplicateUnique);
        spec.itemLevel=reward.level;spec.quantity=Items::DefaultValue;spec.durability=Items::DefaultValue;
        spec.stateFlags=Items::ItemStateIdentified;spec.destination={.structSize=Items::ItemDestinationSize,
            .container=Items::ItemContainer::CustomPage,.placement=Items::Placement::Automatic,.customPageHandle=page};
    }
    const Items::TransactionInput input{item.handle,static_cast<unsigned>(std::max(item.quantity,1)),Items::SocketedItemPolicy::DestroyContents};
    const Items::Transaction transaction{.structSize=Items::TransactionSize,.player=player,.inputCount=1,
        .outputCount=static_cast<unsigned>(roll.rewards.size()),.inputs=&input,.outputs=outputs.data(),
        .outputItems=handles.data(),.outputCapacity=static_cast<unsigned>(handles.size())};
    Items::TransactionResult result{};result.structSize=Items::TransactionResultSize;
    std::vector<Items::ItemInfo> created;created.reserve(roll.rewards.size());
    if(items->executeTransaction(owner,&transaction,&result)!=Items::Result::Success)return false;
    {std::lock_guard lock(pendingMutex);std::erase_if(pendingRolls,[&](const auto& value){return SamePending(value,player,item);});}
    UntrackProjection(item.runtimeId);
    // The exchange has committed: never reroll/recreate its rewards. Resolve
    // only returned handles and prove they belong to our actual saved page.
    bool verified=result.outputCount==roll.rewards.size();
    for(unsigned i=0;i<roll.rewards.size()&&verified;++i) {
        Items::ItemInfo output{};output.structSize=Items::ItemInfoSize;
        verified=handles[i]&&items->getItemInfo(owner,handles[i],&output)==Items::Result::Success
            &&output.container==Items::ItemContainer::CustomPage&&output.inventoryPage==observedPage.load()
            &&output.code==outputs[i].code&&output.quality==outputs[i].quality
            &&(outputs[i].qualityRecordId==Scrap::RandomRecord||static_cast<unsigned>(output.qualityRecordId)==outputs[i].qualityRecordId);
        if(verified)created.push_back(output);
    }
    if(!verified) {
        routingFault.store(true);
        owner->LogError("Town Vendor Scrap: the exchange committed but its reward page could not be verified. Further processing stopped; no reward will be recreated or moved from another page.");
    } else try {
        for(const auto& output:created)if(!ProtectReward(output)) {
            routingFault.store(true);
            owner->LogError("Town Vendor Scrap: reward tracking is full; further processing stopped to preserve outputs.");
        }
        for(const auto& output:created)if(!TrackProjection(output,output.x,output.y,true))
            owner->LogWarn("Town Vendor Scrap: a reward's client view needs reopening Scrap; its saved item is retained.");
        QueueProjectionRefresh(std::move(created));
    }catch(...){owner->LogWarn("Town Vendor Scrap: rewards were committed to its saved page, but the client refresh needs reopening Scrap.");}
    failed=roll.failed;return true;
}
void __cdecl Work(const PluginContext*,void*) noexcept {
    const auto workEpoch=epoch.load(),workGame=generation.load();
    try {std::deque<Request> work;
    {std::lock_guard lock(queueMutex);work.swap(requests);scheduled.store(false);}
    for(const auto& request:work) {
        struct ClearBusy {bool enabled;std::uint64_t game,session;
            ~ClearBusy(){if(enabled&&game==generation.load()&&session==epoch.load())busy.store(false);}
        } clear{request.kind!=Kind::Return&&request.kind!=Kind::Synchronize,request.game,request.session};
        if(!installed.load()||request.game!=generation.load()||request.session!=epoch.load()||!offline||!offline())continue;
        if(request.kind==Kind::Single&&request.targeting!=Cursor::ticket.load())continue;
        if(request.kind!=Kind::Return&&(!open.load()||routingFault.load()||!gameActive.load()||!currentTown.load()||currentTown.load()!=openedTown.load()||!InRange()))continue;
        // getLocalPlayer is UI-only. A UI-minted player handle is explicitly
        // valid in game callbacks, where the inventory/item services resolve it
        // to server units and reject a stale session or a different owner.
        const PlayerHandle authoritative=request.player;
        if(!authoritative)continue;
        if(request.kind==Kind::Synchronize) {
            std::vector<Items::ItemInfo> stored;
            if(!ReadItems(authoritative,Items::ContainerBit(Items::ItemContainer::CustomPage),stored))continue;
            stored.erase(std::remove_if(stored.begin(),stored.end(),[](const auto& item){return item.inventoryPage!=observedPage.load();}),stored.end());
            // After reload there is no reliable input/output provenance in a
            // saved page. Keep those existing items for collection/restaging.
            const bool recovered=!recoveredSavedPage.exchange(true);
            for(const auto& item:stored) {
                if(recovered&&!ProtectReward(item)){routingFault.store(true);break;}
                TrackProjection(item,item.x,item.y);
            }
            QueueProjectionRefresh(std::move(stored));continue;
        }
        if(request.kind==Kind::CursorPut||request.kind==Kind::CursorTake) {
            if(request.inputs.size()!=1)continue;
            const auto& snapshot=request.inputs.front();
            Items::ItemInfo actual{};actual.structSize=Items::ItemInfoSize;
            if(request.kind==Kind::CursorPut) {
                ItemHandle cursor{};
                if(inventory->getCursorItem(owner,authoritative,&cursor)!=Inventory::Result::Success
                    ||items->getItemInfo(owner,cursor,&actual)!=Items::Result::Success||!MatchesClientSnapshot(snapshot,actual))continue;
            } else {
                ItemHandle cursor{};
                const auto held=inventory->getCursorItem(owner,authoritative,&cursor);
                if(held!=Inventory::Result::NotFound&&(held!=Inventory::Result::Success||cursor))continue;
                std::vector<Items::ItemInfo> staged;
                if(!ReadItems(authoritative,Items::ContainerBit(Items::ItemContainer::CustomPage),staged))continue;
                const auto found=std::find_if(staged.begin(),staged.end(),[&](const auto& item){return MatchesClientSnapshot(snapshot,item);});
                if(found==staged.end()||found->inventoryPage!=observedPage.load())continue;
                actual=*found;
            }
            const Inventory::LocalPlayerPageMoveRequest move{.structSize=Inventory::LocalPlayerPageMoveRequestSize,
                .kind=request.kind==Kind::CursorPut?Inventory::LocalPlayerPageMoveKind::CursorToPage:Inventory::LocalPlayerPageMoveKind::PageToCursor,
                .x=request.x,.y=request.y};
            if(request.kind==Kind::CursorPut&&!TrackProjection(actual,static_cast<int>(request.x),static_cast<int>(request.y),true))continue;
            const auto result=inventory->executeLocalPlayerMove(owner,page,&move);
            if(result!=Inventory::Result::Success) {
                if(request.kind==Kind::CursorPut)UntrackProjection(actual.runtimeId);
                owner->LogWarn("Town Vendor Scrap: the owned-page cursor move was refused; the existing item was not scrapped.");continue;
            }
            Items::ItemInfo after{};after.structSize=Items::ItemInfoSize;
            if(items->getItemInfo(owner,actual.handle,&after)!=Items::Result::Success
                ||after.runtimeId!=actual.runtimeId||after.itemSeed!=actual.itemSeed||after.generationSeed!=actual.generationSeed
                ||(request.kind==Kind::CursorPut?(after.container!=Items::ItemContainer::CustomPage||after.inventoryPage!=observedPage.load()):after.container!=Items::ItemContainer::Cursor)) {
                routingFault.store(true);
                UntrackProjection(actual.runtimeId);
                owner->LogError("Town Vendor Scrap: the loader reported a cursor move without the expected item/page identity. Scrap is closing; no other page will be scanned or changed for recovery.");
            } else if(request.kind==Kind::CursorPut) {TrackProjection(after,after.x,after.y);QueueProjectionRefresh({after});}
            else {UntrackProjection(actual.runtimeId);ReleaseReward(actual);}
            continue;
        }
        std::vector<Items::ItemInfo> current;
        if(!ReadItems(authoritative,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage),current))continue;
        unsigned processed=0,failed=0,retained=0;
        for(const auto& snapshot:request.inputs) {
            if(request.game!=generation.load()||request.session!=epoch.load()
                ||(request.kind!=Kind::Return&&(!open.load()||routingFault.load()||currentTown.load()!=openedTown.load()))
                ||(request.kind==Kind::Single&&request.targeting!=Cursor::ticket.load()))break;
            auto found=std::find_if(current.begin(),current.end(),[&](const auto& item){return MatchesClientSnapshot(snapshot,item);});
            if(found==current.end()){++retained;continue;}
            if(request.kind==Kind::ToPage) {
                if(found->container==Items::ItemContainer::Inventory)Move(authoritative,*found,Items::ItemContainer::CustomPage);
                continue;
            }
            if(request.kind==Kind::Single) {
                if(found->container!=Items::ItemContainer::Inventory){++retained;continue;}
            } else if(observedPage.load()<0||found->container!=Items::ItemContainer::CustomPage||found->inventoryPage!=observedPage.load()){++retained;continue;}
            if(request.kind==Kind::FromPage){Move(authoritative,*found,Items::ItemContainer::Inventory);continue;}
            if(request.kind==Kind::Return) {if(Move(authoritative,*found,Items::ItemContainer::Inventory))++processed;else ++retained;}
            else {bool failure=false;if(ProcessItem(authoritative,*found,failure)){++processed;if(failure)++failed;}else ++retained;}
        }
        if(request.kind==Kind::Process||request.kind==Kind::Single) {
            char message[240]{};std::snprintf(message,sizeof(message),"Town Vendor Scrap: processed %u item(s) independently (%u failed and were destroyed); %u retained because unmatched, changed or unable to place rewards.",processed,failed,retained);
            owner->LogInfo(message);
        } else if(request.kind==Kind::Return&&retained)owner->LogWarn("Town Vendor Scrap: inventory is full; remaining items stay safely in the saved Scrap page. Reopen Scrap to recover them.");
    }} catch(...) {owner->LogError("Town Vendor Scrap: operation stopped; uncommitted inputs remain owned by the player.");
        if(workGame==generation.load()&&workEpoch==epoch.load())busy.store(false);
    }
}
bool Queue(Request request) {
    {std::lock_guard lock(queueMutex);if(requests.size()>=256)return false;requests.push_back(std::move(request));}
    if(!scheduled.exchange(true)&&threads->runOnGameThread(owner,Work,nullptr)!=Threads::Result::Success) {
        std::lock_guard lock(queueMutex);requests.clear();scheduled.store(false);busy.store(false);
        owner->LogWarn("Town Vendor Scrap: no authoritative game queue is available; no items were changed.");return false;
    }
    return true;
}
bool IsOpen() noexcept {
    if(!ready.load()||!gameActive.load()||!installed.load()||!currentTown.load()||currentTown.load()!=openedTown.load()||!offline||!offline())return false;
    Panels::PanelInfo info{};info.structSize=Panels::PanelInfoSize;
    return panels->getPanelInfo(owner,panel,&info)==Panels::Result::Success&&info.presentationState==Panels::PresentationState::Open;
}
bool InRange() noexcept {
    WorldPoint player{},npc{};
    return UnitPoint(LocalUnit(),player)&&UnitPoint(clientUnit(merchantId.load(),1),npc)
        &&std::abs(player.x-npc.x)<=12&&std::abs(player.y-npc.y)<=12;
}
void QueuePage(Kind kind) {
    PlayerHandle player{};if(inventory->getLocalPlayer(owner,&player)!=Inventory::Result::Success||!player){if(kind==Kind::Process)busy.store(false);return;}
    std::vector<Items::ItemInfo> values;
    if(!ReadItems(player,Items::ContainerBit(Items::ItemContainer::CustomPage),values)){if(kind==Kind::Process)busy.store(false);return;}
    const auto selected=observedPage.load();
    values.erase(std::remove_if(values.begin(),values.end(),[&](const auto& i){return selected<0||i.inventoryPage!=selected;}),values.end());
    if(values.empty()) {
        if(kind==Kind::Process) {busy.store(false);owner->LogInfo("Town Vendor Scrap: the page is empty or its ownership could not be verified; no items were changed.");}
        return;
    }
    if(!Queue({kind,generation.load(),epoch.load(),player,std::move(values)})&&kind==Kind::Process)busy.store(false);
}
void __cdecl Monitor(const PluginContext*,void* token) noexcept {
    if(reinterpret_cast<std::uintptr_t>(token)!=epoch.load())return;
    if(!installed.load()||!ready.load()){monitoring.store(false);return;}
    const bool shown=IsOpen();
    if(!shown||routingFault.load()||!IsMerchant(clientUnit(merchantId.load(),1))||!InRange()) {
        if(shown)panels->closePanel(owner,panel);
        open.store(false);Cursor::Stop();scrapInteractionNpc.store(0);epoch.fetch_add(1);busy.store(false);
        try {if(!routingFault.load())QueuePage(Kind::Return);}catch(...){owner->LogWarn("Town Vendor Scrap: recovery could not be queued; items remain in the saved Scrap page.");}
        monitoring.store(false);return;
    }
    Widgets::WidgetHandle root{},button{};
    WidgetScope handles;
    if(widgets->findPanel(owner,"madmike-town-vendor/Scrap",&root)==Widgets::Result::Success) {
        handles.Keep(root);
        if(widgets->findWidget(owner,root,"scrap",&button)==Widgets::Result::Success) {
            handles.Keep(button);widgets->setWidgetEnabled(owner,button,!busy.load());
        }
        Widgets::WidgetHandle single{};
        if(widgets->findWidget(owner,root,"scrap_one",&single)==Widgets::Result::Success) {
            handles.Keep(single);widgets->setWidgetEnabled(owner,single,Cursor::available.load()&&!busy.load());
        }
    }
    if(threads->runOnUiThread(owner,Monitor,token)!=Threads::Result::Success)monitoring.store(false);
}
void __cdecl OpenQueued(const PluginContext*,void* token) noexcept {
    try {
        if(reinterpret_cast<std::uintptr_t>(token)!=epoch.load()||!ready.load()||!gameActive.load()
            ||!currentTown.load()||currentTown.load()!=openedTown.load())return;
        auto* npc=clientUnit(merchantId.load(),1);
        if(!IsMerchant(npc)||!Enabled(unitBank(npc)))return;
        CaptureScope binding;
        const auto result=panels->openPanel(owner,panel);
        if(result!=Panels::Result::Success) {
            char message[160]{};std::snprintf(message,sizeof(message),"Town Vendor Scrap: could not open its panel (PanelService result %u); Trade remains available.",static_cast<unsigned>(result));
            owner->LogWarn(message);return;
        }
        const auto selected=binding.Page();
        if(selected<0) {panels->closePanel(owner,panel);open.store(false);owner->LogWarn("Town Vendor Scrap: its bound grid identity/page could not be verified; no items were processed.");return;}
        observedPage.store(selected);
        openedTown.store(currentTown.load());open.store(true);scrapInteractionNpc.store(merchantId.load());monitoring.store(false);
        // A bound, active native InventoryGridWidget lets D2RCore route normal
        // cursor and Ctrl-click transfers. Do not cover it with plugin buttons.
        Widgets::WidgetHandle root{},grid{};WidgetScope view;
        bool inputReady=false;
        if(widgets->findPanel(owner,"madmike-town-vendor/Scrap",&root)==Widgets::Result::Success) {
            view.Keep(root);
            if(widgets->findWidget(owner,root,"madmike-town-vendor/Grid",&grid)==Widgets::Result::Success) {
                view.Keep(grid);
                inputReady=widgets->setWidgetEnabled(owner,grid,true)==Widgets::Result::Success;
            }
        }
        if(!inputReady) {
            panels->closePanel(owner,panel);open.store(false);scrapInteractionNpc.store(0);
            owner->LogWarn("Town Vendor Scrap: its native inventory grid could not be activated; no items were changed.");return;
        }
        PlayerHandle selectedPlayer{};
        if(inventory->getLocalPlayer(owner,&selectedPlayer)==Inventory::Result::Success)
            Queue({Kind::Synchronize,generation.load(),epoch.load(),selectedPlayer,{}});
        if(!monitoring.exchange(true)&&threads->runOnUiThread(owner,Monitor,reinterpret_cast<void*>(static_cast<std::uintptr_t>(epoch.load())))!=Threads::Result::Success)monitoring.store(false);
    } catch(...) {owner->LogError("Town Vendor Scrap: could not open the panel.");}
}
bool __fastcall Open() noexcept {
    if(!ready.load()||routingFault.load()||!*At<unsigned*>(0x2a48760))return true;
    const auto id=*At<unsigned*>(0x2a4875c);auto* npc=clientUnit(id,1);
    if(!IsMerchant(npc)||!Enabled(unitBank(npc))||!currentTown.load())return true;
    // NPC menu actions are native callbacks, not SDK UI callback scopes.
    // Finish conversation cleanup before opening on the next SDK UI dispatch.
    cancelAction();merchantId.store(id);const auto session=epoch.fetch_add(1)+1;busy.store(false);open.store(false);
    openedTown.store(currentTown.load());
    if(threads->runOnUiThread(owner,OpenQueued,reinterpret_cast<void*>(static_cast<std::uintptr_t>(session)))!=Threads::Result::Success)
        owner->LogWarn("Town Vendor Scrap: no UI queue is available; reopen the conversation and try again.");
    return true;
}
bool PhysicalControlHeld() noexcept {return (GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;}
bool (*controlHeld)() noexcept=PhysicalControlHeld;
bool OwnedGrid(void* grid) noexcept {
    void* vtable{};void* parent{};
    return Read(grid,0,vtable)&&vtable==At<void*>(Native::GridVtableRva)&&Read(grid,0x30,parent)
        &&WidgetNamed(grid,"madmike-town-vendor/Grid")&&WidgetNamed(parent,"madmike-town-vendor/Scrap");
}
bool QueueCursor(void* grid,const Cell* cell,Kind kind) noexcept {
    bool acquired=false;
    try {
        Cell selected{};unsigned char selectedPage{};unsigned width{},height{};
        if(!open.load()||!ready.load()||routingFault.load()||!gameActive.load()||!offline||!offline()
            ||!Read(cell,0,selected)||selected.x<0||selected.y<0||selected.x>=10||selected.y>=10
            ||!Read(grid,0x630,selectedPage)||selectedPage!=observedPage.load()
            ||!Read(grid,0x628,width)||width!=10||!Read(grid,0x62c,height)||height!=10)return false;
        PlayerHandle player{};if(inventory->getLocalPlayer(owner,&player)!=Inventory::Result::Success)return false;
        std::vector<Items::ItemInfo> inputs;
        ItemHandle cursor{};const auto held=inventory->getCursorItem(owner,player,&cursor);
        if(kind==Kind::CursorPut) {
            Items::ItemInfo item{};item.structSize=Items::ItemInfoSize;
            if(held!=Inventory::Result::Success||!cursor||items->getItemInfo(owner,cursor,&item)!=Items::Result::Success||item.container!=Items::ItemContainer::Cursor)return false;
            inputs.push_back(item);
        } else {
            if(held!=Inventory::Result::NotFound&&(held!=Inventory::Result::Success||cursor))return false;
            if(!ReadItems(player,Items::ContainerBit(Items::ItemContainer::CustomPage),inputs))return false;
            inputs.erase(std::remove_if(inputs.begin(),inputs.end(),[&](const auto& item){
                const auto definition=definitions.find(item.code);
                return item.inventoryPage!=selectedPage||selected.x<item.x||selected.y<item.y
                    ||definition==definitions.end()||selected.x>=item.x+static_cast<int>(definition->second.width)
                    ||selected.y>=item.y+static_cast<int>(definition->second.height);
            }),inputs.end());
            if(inputs.size()!=1)return false;
        }
        if(busy.exchange(true))return false;
        acquired=true;
        if(!Queue({kind,generation.load(),epoch.load(),player,std::move(inputs),static_cast<unsigned>(selected.x),static_cast<unsigned>(selected.y)})) {busy.store(false);return false;}
        return true;
    }catch(...){if(acquired)busy.store(false);return false;}
}
bool __fastcall Put(void* grid,const Cell* cell) noexcept {
    if(ShopSales::Drop(grid))return false;
    if(!OwnedGrid(grid))return nextPut?nextPut(grid,cell):false;
    // Never delegate the owned grid to the ambiguous legacy page-6 route.
    return QueueCursor(grid,cell,Kind::CursorPut);
}
bool __fastcall Take(void* grid,const Cell* cell) noexcept {
    if(!OwnedGrid(grid))return nextTake?nextTake(grid,cell):false;
    return QueueCursor(grid,cell,Kind::CursorTake);
}
void __fastcall Activate(void* grid,Cell cell) noexcept {
    if(ShopSales::Shortcut(grid,cell.x,cell.y))return;
    // Slot 32 is called before the loader's activation listener and legacy
    // custom-page shortcut. Its eight-byte cell is passed by VALUE, not pointer.
    if(!OwnedGrid(grid)) {if(nextActivate)nextActivate(grid,cell);return;}
    if(!ready.load()||!open.load()||routingFault.load()||!gameActive.load()||!offline||!offline())return;
    PlayerHandle player{};ItemHandle cursor{};
    if(!inventory||inventory->getLocalPlayer(owner,&player)!=Inventory::Result::Success)return;
    const auto held=inventory->getCursorItem(owner,player,&cursor);
    if(held==Inventory::Result::Success&&cursor)QueueCursor(grid,&cell,Kind::CursorPut);
    else if(held==Inventory::Result::NotFound||(held==Inventory::Result::Success&&!cursor))
        QueueCursor(grid,&cell,controlHeld&&controlHeld()?Kind::FromPage:Kind::CursorTake);
}
void* __fastcall CellItem(void* grid,const Cell* cell) noexcept {
    if(!OwnedGrid(grid)) {const auto next=nextCellItem.load();return next?next(grid,cell):nullptr;}
    try {
        Cell selected{};unsigned char physical{};void* player{};
        if(!open.load()||!ready.load()||routingFault.load()||!gameActive.load()||!offline||!offline()
            ||!Read(cell,0,selected)||selected.x<0||selected.y<0||selected.x>=10||selected.y>=10
            ||!Read(grid,0x630,physical)||physical!=observedPage.load()
            ||!Read(grid,0x5d0,player)||player!=LocalUnit())return nullptr;
        // Native cell lookup uses the legacy inventory record. Enumerate only
        // this page's bounded, game-verified projections instead. No SDK call
        // or retained native pointer is needed during native hover dispatch.
        Projection candidate;bool found=false;
        {
            std::lock_guard lock(projectionMutex);
            for(const auto& [id,projection]:projections) {
                (void)id;
                if(projection.game!=generation.load()||projection.physicalPage!=physical)continue;
                const auto& item=projection.item;const auto definition=definitions.find(item.code);
                if(definition==definitions.end()||item.x<0||item.y<0||selected.x<item.x||selected.y<item.y
                    ||selected.x-item.x>=static_cast<int>(definition->second.width)
                    ||selected.y-item.y>=static_cast<int>(definition->second.height))continue;
                if(found)return nullptr; // Ambiguous occupancy must not select an arbitrary item.
                candidate=projection;found=true;
            }
        }
        if(!found)return nullptr;
        void* native=clientUnit(candidate.item.runtimeId,4);void* data{};void* path{};
        unsigned char actualPage{};int x{},y{};
        if(!NativeProjectionMatches(native,candidate)||!Read(native,0x10,data)||!Read(data,0x55,actualPage)
            ||actualPage!=physical||!Read(native,0x38,path)||!Read(path,0x10,x)||!Read(path,0x14,y)
            ||x!=candidate.item.x||y!=candidate.item.y)return nullptr;
        return native;
    }catch(...){return nullptr;}
}
bool PrepareCursorRoutes(HMODULE core) noexcept {
    // Preserve the loader's public thunk chain for every other grid. A changed
    // vtable/thunk/export refuses Scrap rather than patching an unknown owner.
    void* lookup{};void* take{};void* put{};void* activate{};unsigned char takeThunk[6]{},putThunk[6]{},activateThunk[6]{};
    if(!Read(At<void*>(Native::GridVtableRva+25*8),0,lookup)||lookup!=At<void*>(Native::CellItemRva)
        ||!Read(At<void*>(Native::GridVtableRva+26*8),0,take)||take!=At<void*>(0x3e2be48)
        ||!Read(At<void*>(Native::GridVtableRva+28*8),0,put)||put!=At<void*>(0x3e2be42)
        ||!Read(At<void*>(Native::GridVtableRva+32*8),0,activate)||activate!=At<void*>(0x3e2be2a)
        ||!Read(activate,0,activateThunk)||std::memcmp(activateThunk,"\xff\x25\xb0\xf0\xff\xff",6)
        ||!Read(take,0,takeThunk)||!Read(put,0,putThunk)
        ||std::memcmp(takeThunk,"\xff\x25\xba\xf0\xff\xff",6)||std::memcmp(putThunk,"\xff\x25\xb8\xf0\xff\xff",6))return false;
    void* takeExport{};void* putExport{};void* activateExport{};unsigned char activateEntry[16]{};
    if(!Read(At<void*>(0x3e2af08),0,takeExport)||takeExport!=reinterpret_cast<void*>(GetProcAddress(core,"PickupItemFromInventoryGridWidget"))
        ||!takeExport||!Read(At<void*>(0x3e2af00),0,putExport)||putExport!=reinterpret_cast<void*>(GetProcAddress(core,"PutItemInInventoryGridWidget"))||!putExport
        ||!Read(At<void*>(0x3e2aee0),0,activateExport)||activateExport!=reinterpret_cast<void*>(GetProcAddress(core,"ActivateInventoryGridWidget"))
        ||!activateExport||!Read(activateExport,0,activateEntry)||std::memcmp(activateEntry,"\x55\x48\x83\xec\x40\x48\x8d\x6c\x24\x40\x48\xc7\x45\xf8\xfe\xff",16))return false;
    nextTake=reinterpret_cast<CursorGridFn>(take);nextPut=reinterpret_cast<CursorGridFn>(put);
    nextActivate=reinterpret_cast<ActivateFn>(activate);return true;
}
ItemInteractions::Decision __cdecl Interaction(const PluginContext*,const ItemInteractions::ItemInteractionEvent* event,void*) noexcept {
    using Decision=ItemInteractions::Decision;
    if(!event||event->structSize<ItemInteractions::ItemInteractionEventRequiredSize||!open.load()||!IsOpen())return Decision::Continue;
    if(Cursor::armed.load()) {
        if(event->container!=Items::ItemContainer::Inventory)return Decision::Consume;
        if((GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0){Cursor::Disarm();return Decision::Consume;}
        bool acquired=false;
        try {
            ItemHandle held{};
            if(inventory->getCursorItem(owner,event->player,&held)==Inventory::Result::Success&&held)return Decision::Consume;
            Items::ItemInfo item{};item.structSize=Items::ItemInfoSize;
            if(!routingFault.load()&&items->getItemInfo(owner,event->item,&item)==Items::Result::Success
                &&item.container==Items::ItemContainer::Inventory&&!busy.exchange(true)) {
                acquired=true;
                if(!Queue({Kind::Single,generation.load(),epoch.load(),event->player,{item},0,0,Cursor::ticket.load()}))busy.store(false);
            }
        }catch(...){if(acquired)busy.store(false);}
        return Decision::Consume;
    }
    if((event->modifiers&ItemInteractions::ModifierBit(ItemInteractions::Modifier::Control))||(controlHeld&&controlHeld())) {
        if(event->container!=Items::ItemContainer::Inventory
            &&(event->container!=Items::ItemContainer::CustomPage||event->inventoryPage!=observedPage.load()))return Decision::Continue;
        bool acquired=false;
        try {
            Items::ItemInfo item{};item.structSize=Items::ItemInfoSize;
            if(!routingFault.load()&&items->getItemInfo(owner,event->item,&item)==Items::Result::Success
                &&item.container==event->container&&item.inventoryPage==event->inventoryPage&&!busy.exchange(true)) {
                acquired=true;
                const auto kind=item.container==Items::ItemContainer::Inventory?Kind::ToPage:Kind::FromPage;
                if(!Queue({kind,generation.load(),epoch.load(),event->player,{item}}))busy.store(false);
            }
        }catch(...){if(acquired)busy.store(false);}
        return Decision::Consume;
    }
    return event->container==Items::ItemContainer::CustomPage&&event->inventoryPage==observedPage.load()?Decision::Consume:Decision::Continue;
}
SharedEvents::UiMessageAction __cdecl Message(const PluginContext*,const SharedEvents::UiMessageEvent* event,void*) noexcept {
    if(!event||event->structSize<SharedEvents::UiMessageEventRequiredSize||!event->target||!event->command||!event->text
        ||std::string_view(event->target)!="PanelManager"||std::string_view(event->command)!="OpenPanel")return SharedEvents::UiMessageAction::Continue;
    const std::string_view text=event->text;
    if(text=="MadMikeTownVendorScrapOne") {
        if(Cursor::armed.load())Cursor::Disarm();
        else if(open.load()&&IsOpen()&&InRange()&&!busy.load()&&!routingFault.load()) {
            if(Cursor::Load())Cursor::armed.store(true);
            else owner->LogWarn("Town Vendor Scrap: the targeting cursor is unavailable or another cursor action is active; single-item Scrap was not enabled.");
        }
        return SharedEvents::UiMessageAction::Consume;
    }
    if(text!="MadMikeTownVendorScrapBatch")return SharedEvents::UiMessageAction::Continue;
    Cursor::Disarm();
    try {if(open.load()&&IsOpen()&&InRange()&&!busy.exchange(true))QueuePage(Kind::Process);}catch(...){busy.store(false);}
    return SharedEvents::UiMessageAction::Consume;
}
Inventory::ItemPolicyDecision __cdecl Policy(const PluginContext*,const Inventory::ItemPolicyRequest* request,void*) noexcept {
    // A rollback or save restore can target the page after the panel closed.
    // Panel/busy state must not veto that recovery placement.
    if(!request||request->structSize<Inventory::ItemPolicyRequestRequiredSize)return Inventory::ItemPolicyDecision::Reject;
    // Admission is independent of recipes. Eligibility, including quest-item
    // protection, is checked only when the explicit Scrap batch is processed.
    return Inventory::ItemPolicyDecision::Allow;
}
void Reset() noexcept {
    Cursor::Reset();
    {std::lock_guard lock(pendingMutex);pendingRolls.clear();}
    {std::lock_guard lock(rewardMutex);rewardCount=0;}
    recoveredSavedPage.store(false);
    open.store(false);scrapInteractionNpc.store(0);busy.store(false);routingFault.store(false);observedPage.store(-1);epoch.fetch_add(1);monitoring.store(false);currentTown.store(0);openedTown.store(0);
    {std::lock_guard lock(queueMutex);requests.clear();scheduled.store(false);}
    {std::lock_guard lock(projectionMutex);projections.clear();}
}
void LevelChanged(unsigned level) noexcept {
    currentTown.store(TownIndex(level)<TownLevels.size()?level:0);
    if(open.load()&&currentTown.load()!=openedTown.load()) {
        Cursor::Stop();
        panels->closePanel(owner,panel);open.store(false);scrapInteractionNpc.store(0);busy.store(false);epoch.fetch_add(1);monitoring.store(false);
        try {QueuePage(Kind::Return);}catch(...){owner->LogWarn("Town Vendor Scrap: items remain in the saved Scrap page for recovery.");}
    }
}
std::span<const unsigned char> SpriteBytes(unsigned id,unsigned width,unsigned height) noexcept {
    HMODULE module{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&Message),&module))return {};
    const auto resource=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
    if(!resource)return {};
    const auto count=SizeofResource(module,resource);
    const auto* data=static_cast<const unsigned char*>(LockResource(LoadResource(module,resource)));
    if(!data||count!=40+width*height*4||std::memcmp(data,"SpA1",4))return {};
    return {data,count};
}
std::span<const unsigned char> BackgroundBytes() noexcept {return SpriteBytes(1100,1162,1507);}
bool Initialize(const PluginContext* context,const std::filesystem::path& package,std::string_view config,std::string& error) {
    if(!Scrap::Parse(config,settings,error)||!settings.enabled)return false;
    if(!nativeLayoutReady.load()){error="The native Scrap grid contract has not been validated; Trade remains available.";return false;}
    if(!Scrap::ReadDefinitions(package,definitions,error))return false;
    for(const auto& rule:settings.rules) {
        for(const auto code:rule.codes)if(!definitions.contains(code)){error="Unknown scrap input item code.";return false;}
        for(const auto& type:rule.types)if(std::none_of(definitions.begin(),definitions.end(),[&](const auto& pair){return pair.second.types.contains(type);}))
            {error="Unknown or unused scrap input item type: "+type;return false;}
        for(const auto& output:rule.outputs){if(!definitions.contains(output.code)){error="Unknown scrap output item code.";return false;}
            if(!Scrap::QualityAllowed(definitions.at(output.code),output.quality)){error="Scrap output quality is not legal for its item type.";return false;}}
    }
    if(!Scrap::ValidateRecipes(package,settings,definitions,error))return false;
    const ResourceService* resources{};const ItemInteractionService* interactions{};const SharedEventService* events{};
    if(context->QueryService(&inventory)!=ServiceQueryResult::Success||!HasInventoryServiceField(inventory,InventoryServiceRequiredSize)
        
        ||!inventory->registerPlayerPage||!inventory->unregisterPlayerPage||!inventory->configurePlayerPage||!inventory->getPlayerPageConfigurationInfo||!inventory->forEachInventoryItem||!inventory->getLocalPlayer||!inventory->configurePlayerPageItemPolicy||!inventory->getCursorItem||!inventory->executeLocalPlayerMove
        ||context->QueryService(&items)!=ServiceQueryResult::Success||!HasItemServiceField(items,ItemServiceRequiredSize)||!items->getItemInfo||!items->executeTransaction||!items->executeExistingItemTransaction
        ||context->QueryService(&panels)!=ServiceQueryResult::Success||!HasPanelServiceField(panels,PanelServiceBindPlayerPageGridFieldEnd)||!panels->registerPanel||!panels->unregisterPanel||!panels->bindPlayerPageGrid||!panels->openPanel||!panels->closePanel||!panels->getPanelInfo
        ||context->QueryService(&resources)!=ServiceQueryResult::Success||!HasResourceServiceField(resources,ResourceServiceRequiredSize)||!resources->registerResource||!resources->unregisterResource
        ||context->QueryService(&interactions)!=ServiceQueryResult::Success||!HasItemInteractionServiceField(interactions,ItemInteractionServiceRequiredSize)||!interactions->registerListener||!interactions->unregisterListener
        ||context->QueryService(&events)!=ServiceQueryResult::Success||!HasSharedEventServiceField(events,SharedEventServiceRequiredSize)||!events->registerUiMessageListener||!events->unregisterUiMessageListener||!threads->runOnGameThread
        ||!HasWidgetServiceField(widgets,WidgetServiceReleaseHandleFieldEnd)||!widgets->releaseHandle||!widgets->getWidgetRect||!widgets->getWidgetScreenRect||!widgets->setWidgetRect||!widgets->setWidgetVisible) {
        error="Scrap needs independent inventory-page, panel/grid, item-transaction and input services.";return false;
    }
    struct Rollback {
        const PluginContext* context;const ResourceService* resources;const ItemInteractionService* interactions;const SharedEventService* events;
        std::vector<Resources::RegistrationHandle> resourcesAdded;ItemInteractions::ListenerHandle input{};SharedEvents::ListenerHandle button{};
        bool hasPage{},hasPanel{},committed{};
        ~Rollback() {
            if(committed)return;
            if(button)events->unregisterUiMessageListener(context,button);
            if(input)interactions->unregisterListener(context,input);
            if(hasPanel)panels->unregisterPanel(context,panel);
            if(hasPage)inventory->unregisterPlayerPage(context,page);
            for(const auto handle:resourcesAdded)resources->unregisterResource(context,handle);
        }
    } rollback{context,resources,interactions,events,{}};
    struct Layout {const char* path;const char* bytes;std::size_t count;};
    const auto background=BackgroundBytes();
    const auto cursor=SpriteBytes(1101,128,128),smallCursor=SpriteBytes(1102,64,64);
    if(background.empty()||cursor.empty()||smallCursor.empty()){error="An embedded Scrap sprite is missing or invalid.";return false;}
    const Layout layouts[]{{"data/global/ui/layouts/madmike-town-vendor/Scraphd.json",ScrapAssets::Hd,sizeof(ScrapAssets::Hd)-1},
        {"data/global/ui/layouts/controller/madmike-town-vendor/Scraphd.json",ScrapAssets::Controller,sizeof(ScrapAssets::Controller)-1},
        {"data/hd/global/ui/panel/d2rloader/madmike-town-vendor/scrap_background.sprite",reinterpret_cast<const char*>(background.data()),background.size()},
        {"data/hd/global/ui/panel/d2rloader/madmike-town-vendor/scrap_cursor.sprite",reinterpret_cast<const char*>(cursor.data()),cursor.size()},
        {"data/hd/global/ui/panel/d2rloader/madmike-town-vendor/scrap_cursor.lowend.sprite",reinterpret_cast<const char*>(smallCursor.data()),smallCursor.size()}};
    for(const auto& layout:layouts) {
        const Resources::ResourceRegistration request{.structSize=Resources::ResourceRegistrationSize,.path=layout.path,.bytes=layout.bytes,.byteCount=layout.count};
        Resources::RegistrationHandle handle{};if(resources->registerResource(context,&request,&handle)!=Resources::Result::Success){error="Scrap layout resource registration failed.";return false;}
        rollback.resourcesAdded.push_back(handle);
    }
    const Inventory::PlayerPageRegistration registration{.structSize=Inventory::PlayerPageRegistrationSize,.logicalId="scrap"};
    const auto registrationResult=inventory->registerPlayerPage(context,&registration,&page);
    if(registrationResult!=Inventory::Result::Success) {
        error="Scrap page registration failed (Inventory result "+std::to_string(static_cast<unsigned>(registrationResult))+"). ";
        error+=registrationResult==Inventory::Result::Conflict?"Use extended saves when multiple custom pages are installed; no other page was reused.":"The loader refused the page registration; Trade remains available.";
        return false;
    }
    rollback.hasPage=true;
    const Inventory::PlayerPageConfiguration dimensions{.structSize=Inventory::PlayerPageConfigurationSize,.width=10,.height=10};
    Inventory::PlayerPageConfigurationInfo info{};info.structSize=Inventory::PlayerPageConfigurationInfoSize;
    if(inventory->configurePlayerPage(context,page,&dimensions)!=Inventory::Result::Success
        ||inventory->getPlayerPageConfigurationInfo(context,page,&info)!=Inventory::Result::Success
        ||(info.flags&Inventory::PlayerPageConfigurationInfoFlagSaveLoadProtected)==0){error="Scrap page save/load protection is unavailable.";return false;}
    const Inventory::PlayerPageItemPolicy policy{.structSize=Inventory::PlayerPageItemPolicySize,.page=page,.callback=Policy};
    if(inventory->configurePlayerPageItemPolicy(context,&policy)!=Inventory::Result::Success){error="Scrap page policy registration failed.";return false;}
    const Panels::PanelRegistration panelRegistration{.structSize=Panels::PanelRegistrationSize,
        .flags=Panels::PanelFlags::CloseOnEscape|Panels::PanelFlags::GameplayLeftSlot,.localId="Scrap"};
    if(panels->registerPanel(context,&panelRegistration,&panel)!=Panels::Result::Success){error="Scrap panel registration failed.";return false;}
    rollback.hasPanel=true;
    const Panels::PlayerPageGridBinding binding{.structSize=Panels::PlayerPageGridBindingSize,.panel=panel,.page=page,.childName="madmike-town-vendor/Grid"};
    if(panels->bindPlayerPageGrid(context,&binding)!=Panels::Result::Success){error="Scrap grid binding failed.";return false;}
    const ItemInteractions::ItemInteractionListener listener{.structSize=ItemInteractions::ItemInteractionListenerSize,.priority=20000,.callback=Interaction,
        .containerMask=Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage)};
    const SharedEvents::UiMessageListener button{.structSize=SharedEvents::UiMessageListenerSize,.callback=Message};
    if(interactions->registerListener(context,&listener,&rollback.input)!=ItemInteractions::Result::Success||events->registerUiMessageListener(context,&button,&rollback.button)!=SharedEvents::Result::Success){error="Scrap input registration failed.";return false;}
    randomEngine.seed(std::random_device{}());rollback.committed=true;ready.store(true);return true;
}
}
