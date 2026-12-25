#pragma once
// Included inside MarketRuntime. SDK-only local chat; no item creation or
// movement, no network packets and no new native hooks. MIT, MadMike.
const ChatCommandService* saleChat{};
bool (*saleIdentity)(std::string&,bool&)=Identity;
std::atomic_bool salesQueued{},noticeQueued{},salesMonitorQueued{},salesWarning{};
std::atomic_ullong nextSalesCheck{};
std::mutex noticesMutex;
using NoticeKey=std::tuple<bool,std::string,std::uint64_t>;
std::set<NoticeKey> sentNotices;
std::atomic_bool watchNoticeQueued{};
std::set<std::tuple<bool,std::string,std::uint64_t,std::uint64_t>> sentWatchNotices;
struct SalesSource {std::uint64_t game{};PlayerHandle actor{};std::string who;bool hardcore{};};
SalesSource salesSource;std::mutex salesSourceMutex;
bool SalesActive(std::uint64_t game){return ready.load()&&installed.load()&&gameActive.load()&&generation.load()==game&&offline&&offline()&&saleChat&&saleChat->postLocalLine;}
struct SalesTaskGuard {std::atomic_bool& flag;std::uint64_t game;~SalesTaskGuard(){if(game==generation.load())flag=false;}};
std::string SaleMessage(std::string pattern,std::string name) {
    const auto at=pattern.find("{item}");if(at==std::string::npos||pattern.find("{item}",at+6)!=std::string::npos)return {};
    name=MarketDisplay::Plain(std::move(name));for(auto& c:name)if(static_cast<unsigned char>(c)<32||c==127)c=' ';
    const auto overhead=pattern.size()-6;if(overhead>=ChatCommands::MaxReplyBytes)return {};
    const auto limit=ChatCommands::MaxReplyBytes-overhead;
    if(name.size()>limit){auto end=limit;while(end&&(static_cast<unsigned char>(name[end])&0xc0)==0x80)--end;name.resize(end);}
    pattern.replace(at,6,name);return pattern;
}
void __cdecl NotifySales(const PluginContext*,void* token) noexcept {
    const auto game=reinterpret_cast<std::uintptr_t>(token);if(game!=generation.load())return;SalesTaskGuard pending{noticeQueued,game};
    if(!SalesActive(game))return;
    try {std::string who;bool hc{};if(!saleIdentity(who,hc))return;
        Market::StoreLock lock(modDirectory);const auto path=StatePath(hc);if(!std::filesystem::exists(path))return;auto state=Market::Load(path,catalog);
        for(auto& listing:state.listings)if(listing.player&&listing.owner==who&&listing.status=="sold"&&!listing.saleNotified){
            if(!SalesActive(game))return;const NoticeKey key{hc,who,listing.id};bool sent=false;{std::lock_guard memory(noticesMutex);sent=sentNotices.contains(key);}
            if(!sent){const auto message=SaleMessage(L("SaleNotification"),listing.name);if(message.empty())return;
                if(saleChat->postLocalLine(owner,message.c_str())!=ChatCommands::Result::Success)return;
                std::lock_guard memory(noticesMutex);sentNotices.insert(key);
            }
            // Record only accepted chat lines. Retain the in-memory receipt if
            // the disk write fails, so a retry can save it without reposting.
            listing.saleNotified=true;Market::Save(path,state);
        }salesWarning=false;
    }catch(const std::exception& e){if(!salesWarning.exchange(true))Error(e);}catch(...){if(!salesWarning.exchange(true))owner->LogWarn("Curator Market: sale notifications will retry after their saved state can be checked.");}
}
void QueueSaleNotices(const Market::State& state,const std::string& who,bool hc) {
    (void)hc;
    if(!saleChat||noticeQueued.load()||!std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.player&&l.owner==who&&l.status=="sold"&&!l.saleNotified;}))return;
    if(!noticeQueued.exchange(true)&&threads->runOnUiThread(owner,NotifySales,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())))!=Threads::Result::Success)noticeQueued=false;
}
void __cdecl NotifyWatches(const PluginContext*,void* token) noexcept {
    const auto game=reinterpret_cast<std::uintptr_t>(token);if(game!=generation.load())return;SalesTaskGuard pending{watchNoticeQueued,game};if(!SalesActive(game))return;
    try {std::string who;bool hc{};if(!saleIdentity(who,hc))return;Market::StoreLock lock(modDirectory);const auto path=StatePath(hc);if(!std::filesystem::exists(path))return;auto state=Market::Load(path,catalog);
        for(auto& watch:state.watches)if(watch.owner==who&&!watch.pending.empty()){
            if(!SalesActive(game))return;std::vector<std::uint64_t> fresh;
            {std::lock_guard memory(noticesMutex);for(auto id:watch.pending)if(!sentWatchNotices.contains({hc,who,watch.id,id}))fresh.push_back(id);}
            if(!fresh.empty()){const auto pattern=Substitution(L("WatchNotification"),"{count}",std::to_string(fresh.size()));const auto message=SaleMessage(pattern,watch.query.empty()?L("Watchlist"):watch.query);if(message.empty())return;
                if(saleChat->postLocalLine(owner,message.c_str())!=ChatCommands::Result::Success)return;std::lock_guard memory(noticesMutex);for(auto id:fresh)sentWatchNotices.insert({hc,who,watch.id,id});}
            watch.seen.insert(watch.seen.end(),watch.pending.begin(),watch.pending.end());watch.pending.clear();Market::Save(path,state);
        }
    }catch(const std::exception& e){if(!salesWarning.exchange(true))Error(e);}catch(...){if(!salesWarning.exchange(true))owner->LogWarn("Curator Market: watch notifications will retry after saved state can be checked.");}
}
void QueueWatchNotices(const Market::State& state,const std::string& who) {
    if(!saleChat||watchNoticeQueued.load()||!std::any_of(state.watches.begin(),state.watches.end(),[&](const auto& w){return w.owner==who&&!w.pending.empty();}))return;
    if(!watchNoticeQueued.exchange(true)&&threads->runOnUiThread(owner,NotifyWatches,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())))!=Threads::Result::Success)watchNoticeQueued=false;
}
void __cdecl PollSales(const PluginContext*,void* token) noexcept {
    const auto game=reinterpret_cast<std::uintptr_t>(token);if(game!=generation.load())return;SalesTaskGuard pending{salesQueued,game};if(!SalesActive(game))return;
    try {SalesSource source;{std::lock_guard lock(salesSourceMutex);source=salesSource;}if(source.game!=game||!source.actor||source.who.empty())return;
        const auto actor=source.actor;const auto& who=source.who;const bool hc=source.hardcore;
        QualifyCatalog();Market::StoreLock lock(modDirectory);const auto path=StatePath(hc);if(!std::filesystem::exists(path))return;
        auto state=Market::Load(path,catalog);const auto before=Market::Serialize(state);const auto oldTime=state.lastTime;Market::NormalizeHistory(state);
        const bool watched=std::any_of(state.watches.begin(),state.watches.end(),[&](const auto& w){return w.owner==who;});
        const bool retained=std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.player&&l.owner==who&&l.status!="cancelled"&&l.status!="claimed";})
            ||std::any_of(state.requests.begin(),state.requests.end(),[&](const auto& r){return r.status=="fulfilling"&&r.owner==who;});
        if(!watched&&!retained)return;
        std::vector<Items::ItemInfo> world;
        if(retained){EnsurePages(actor,game);world=ReadItems(actor,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage));
            Reconcile(actor,state,world,who,path);RecoverRequests(state,world,who);Market::RetireRequests(state);WithdrawIneligibleSales(state,world);QueueEscrowMirror(world);}
        Market::AdvanceSales(state,catalog,Market::Now());
        if(watched)RequalifyOffers(state);Market::ExpireOffers(state,Market::Now());
        CompactMarketState(actor,state,who,world);
        if(watched){Market::Advance(state,catalog,settings,Market::Now());AssignCompleted(state);ObserveWatches(state,who);}
        CaptureHistoryArt(state,world,who);
        auto compare=state;compare.lastTime=oldTime;if(Market::Serialize(compare)!=before){if(!SalesActive(game))return;Market::Save(path,state);}
        QueueSaleNotices(state,who,hc);QueueWatchNotices(state,who);
    }catch(const std::exception& e){if(!salesWarning.exchange(true))Error(e);}catch(...){if(!salesWarning.exchange(true))owner->LogWarn("Curator Market: background sale checks will retry; retained items and payments were not changed.");}
}
void __cdecl SalesMonitor(const PluginContext*,void* token) noexcept {
    const auto game=reinterpret_cast<std::uintptr_t>(token);if(game!=generation.load())return;
    if(!SalesActive(game)){salesMonitorQueued=false;return;}
    try {const auto now=GetTickCount64();if(now>=nextSalesCheck.load()){
        nextSalesCheck=now+5000;
        if(!salesQueued.exchange(true)){
            // getLocalPlayer is UI-only; reuse this UI-minted handle in the
            // authoritative game callback, just as Market panel jobs do.
            SalesSource source;source.game=game;
            if(inventory->getLocalPlayer(owner,&source.actor)!=Inventory::Result::Success||!source.actor||!saleIdentity(source.who,source.hardcore))salesQueued=false;
            else {{std::lock_guard lock(salesSourceMutex);salesSource=std::move(source);}if(threads->runOnGameThread(owner,PollSales,token)!=Threads::Result::Success)salesQueued=false;}
        }
    }}catch(const std::exception& e){salesQueued=false;if(!salesWarning.exchange(true))Error(e);}catch(...){salesQueued=false;if(!salesWarning.exchange(true))owner->LogWarn("Curator Market: sale identity checks will retry.");}
    if(threads->runOnUiThread(owner,SalesMonitor,token)!=Threads::Result::Success)salesMonitorQueued=false;
}
void StartSales() {
    if(!SalesActive(generation.load())||salesMonitorQueued.exchange(true))return;
    nextSalesCheck=GetTickCount64();
    if(threads->runOnUiThread(owner,SalesMonitor,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())))!=Threads::Result::Success)salesMonitorQueued=false;
}
void ResetSales() {
    salesQueued=false;noticeQueued=false;watchNoticeQueued=false;salesMonitorQueued=false;nextSalesCheck=0;salesWarning=false;{std::lock_guard lock(salesSourceMutex);salesSource={};}std::lock_guard memory(noticesMutex);sentNotices.clear();sentWatchNotices.clear();
}
