#pragma once
// Included inside MarketRuntime. Route only freshly proven Market escrow
// placements through the already witnessed native client placement helper.
struct EscrowProjection {Items::ItemInfo item{};std::uint64_t game{};bool pending{};};
std::mutex escrowProjectionMutex;
std::map<unsigned,EscrowProjection> escrowProjections;
std::vector<Items::ItemInfo> escrowMirrorItems;
std::atomic_bool escrowMirrorQueued{};
bool EscrowRoutingReady() noexcept {return ready.load()&&installed.load()&&gameActive.load()&&offline&&offline()&&pageGame.load()==generation.load()&&escrowIndex.load()>=6&&ScrapRuntime::nextClientPlace.load();}
void UntrackEscrow(unsigned id) noexcept {std::lock_guard lock(escrowProjectionMutex);escrowProjections.erase(id);}
bool TrackEscrow(const Items::ItemInfo& item,bool pending) {
    if(!EscrowRoutingReady()||!item.runtimeId)return false;std::lock_guard lock(escrowProjectionMutex);
    if(!escrowProjections.contains(item.runtimeId)&&escrowProjections.size()>=256)return false;
    auto copy=item;copy.container=Items::ItemContainer::CustomPage;copy.inventoryPage=escrowIndex.load();if(pending)copy.x=copy.y=-1;
    const auto at=escrowProjections.find(item.runtimeId);pending=pending||(at!=escrowProjections.end()&&at->second.pending);
    escrowProjections[item.runtimeId]={copy,generation.load(),pending};return true;
}
bool EscrowFits(const Items::ItemInfo& item,unsigned x,unsigned y) {
    const auto at=definitions.find(item.code);return at!=definitions.end()&&x<16&&y<16&&at->second.width<=16-x&&at->second.height<=16-y;
}
bool EscrowNativeMatches(void* native,const EscrowProjection& projection) noexcept {
    Head head{};void* data{};unsigned seed{};
    return Read(native,0,head)&&head.type==4&&head.id==projection.item.runtimeId&&head.classId==projection.item.classId
        &&Read(native,0x10,data)&&data&&Read(data,0x10,seed)&&(!seed||seed==projection.item.itemSeed);
}
bool RouteEscrow(unsigned short x,unsigned short y,unsigned char received,void* player,void* item,unsigned char& routedPage) noexcept {
    try {if(!EscrowRoutingReady()||player!=LocalUnit())return false;Head head{};if(!Read(item,0,head))return false;
        std::lock_guard lock(escrowProjectionMutex);const auto at=escrowProjections.find(head.id);if(at==escrowProjections.end())return false;auto& projection=at->second;
        if(projection.game!=generation.load()||projection.item.inventoryPage!=escrowIndex.load()||!EscrowNativeMatches(item,projection))return false;
        if(!projection.pending){escrowProjections.erase(at);return false;} // A later unrelated update cannot borrow an old destination.
        if((received!=6&&received!=projection.item.inventoryPage)||!EscrowFits(projection.item,x,y)
            ||(projection.item.x>=0&&projection.item.x!=x)||(projection.item.y>=0&&projection.item.y!=y))return false;
        routedPage=static_cast<unsigned char>(projection.item.inventoryPage);projection.pending=false;return true;
    }catch(...){return false;}
}
void __cdecl MirrorEscrow(const PluginContext*,void* token) noexcept {
    const auto game=reinterpret_cast<std::uintptr_t>(token);if(game!=generation.load())return;escrowMirrorQueued=false;
    try {if(!EscrowRoutingReady())return;std::vector<Items::ItemInfo> expected;{std::lock_guard lock(escrowProjectionMutex);expected=escrowMirrorItems;}
        PlayerHandle actor{};if(inventory->getLocalPlayer(owner,&actor)!=Inventory::Result::Success||!actor)return;
        const auto client=ReadItems(actor,Items::ContainerBit(Items::ItemContainer::CustomPage));
        for(const auto& server:expected){EscrowProjection projection;{std::lock_guard lock(escrowProjectionMutex);const auto at=escrowProjections.find(server.runtimeId);if(at==escrowProjections.end())continue;projection=at->second;}
            if(projection.game!=game||!ScrapRuntime::SameItem(server,projection.item))continue;
            const auto found=std::find_if(client.begin(),client.end(),[&](const auto& item){auto normalized=item;normalized.inventoryPage=server.inventoryPage;return item.inventoryPage==6&&ScrapRuntime::MatchesClientSnapshot(normalized,server);});
            if(found==client.end()||server.x<0||server.y<0||!EscrowFits(server,static_cast<unsigned>(server.x),static_cast<unsigned>(server.y)))continue;
            void* native=clientUnit(server.runtimeId,4);if(!EscrowNativeMatches(native,projection))continue;
            if(const auto next=ScrapRuntime::nextClientPlace.load())next(static_cast<unsigned short>(server.x),static_cast<unsigned short>(server.y),static_cast<unsigned char>(server.inventoryPage),LocalUnit(),native);
        }
    }catch(...){owner->LogWarn("Curator Market: escrow client page synchronization will retry.");}
}
void QueueEscrowMirror(const std::vector<Items::ItemInfo>& world) {
    if(!EscrowRoutingReady())return;std::vector<Items::ItemInfo> expected;
    for(const auto& item:world)if(item.container==Items::ItemContainer::CustomPage&&item.inventoryPage==escrowIndex.load()){
        if(!TrackEscrow(item,false))throw std::runtime_error("Market escrow client synchronization limit exceeded.");expected.push_back(item);
    }
    {std::lock_guard lock(escrowProjectionMutex);escrowMirrorItems=std::move(expected);if(escrowMirrorItems.empty()){std::erase_if(escrowProjections,[](const auto& pair){return !pair.second.pending;});return;}}
    if(!escrowMirrorQueued.exchange(true)&&threads->runOnUiThread(owner,MirrorEscrow,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())))!=Threads::Result::Success)escrowMirrorQueued=false;
}
void ResetEscrowMirror() noexcept {escrowMirrorQueued=false;std::lock_guard lock(escrowProjectionMutex);escrowMirrorItems.clear();escrowProjections.clear();}
