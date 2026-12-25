#pragma once
// Compaction/recovery, capacity and SDK-failure regressions. MIT, MadMike.
inline bool cleanupDestroyFails{},cleanupReadFails{},cleanupPretendDestroy{};
inline unsigned cleanupDestroyCalls{};
inline Inventory::Result __cdecl CleanupEnumerate(const PluginContext* context,PlayerHandle cleanupActor,const Inventory::ItemFilter* filter,Inventory::ItemCallback visitor,void* token) noexcept {
    if(cleanupReadFails)return Inventory::Result::Busy;return Enumerate(context,cleanupActor,filter,visitor,token);
}
inline Items::Result __cdecl CleanupDestroy(const PluginContext* context,PlayerHandle cleanupActor,ItemHandle handle,Items::SocketedItemPolicy policy) noexcept {
    ++cleanupDestroyCalls;if(cleanupDestroyFails)return Items::Result::Conflict;if(cleanupPretendDestroy)return Items::Result::Success;
    return Destroy(context,cleanupActor,handle,policy);
}
inline M::Listing CleanupListing(std::uint64_t id,const char* status,bool playerOwned=false,const char* ownerName="") {
    M::Listing value;value.id=id;value.status=status;value.player=playerOwned;value.owner=ownerName;value.entry="cap";value.name="Cap";value.created=1;value.expires=100;
    const auto native=Item(static_cast<unsigned>(id),"cap",Items::ItemContainer::Inventory);value.item=R::Fingerprint(native);return value;
}
inline void CompactionCases() {
    using namespace TownVendor;
    M::State cleanupState;cleanupState.nextId=1000;cleanupState.seed=1234;cleanupState.lastTime=12;cleanupState.nextRefresh=123;
    cleanupState.listings={CleanupListing(1,"expired"),CleanupListing(2,"purchased",false,"Seller"),CleanupListing(3,"claimed",true,"Seller"),CleanupListing(4,"cancelled",true,"Seller")};
    for(const auto* phase:{"active","expired","sold","claiming","listing"})cleanupState.listings.push_back(CleanupListing(cleanupState.listings.size()+1,phase,true,"Seller"));
    cleanupState.listings.push_back(CleanupListing(10,"available"));cleanupState.listings.push_back(CleanupListing(11,"reserved",false,"Seller"));
    cleanupState.listings.push_back(CleanupListing(12,"expired",false,"Unknown"));
    M::SavedSearch watch;watch.id=900;watch.owner="Seller";watch.query="cap";watch.seen={1,10};watch.pending={2};cleanupState.watches={watch};
    M::TradeRecord receipt;receipt.id=901;receipt.origin=3;receipt.owner="Seller";receipt.name="Preserved receipt";receipt.event="Sold";receipt.code=cleanupState.listings[2].item.code;receipt.quality=2;receipt.at=10;receipt.color='0';receipt.icon="ITEMS/armor/helmet/cap";cleanupState.history={receipt};
    const auto unchangedClock=std::tuple{cleanupState.seed,cleanupState.nextId,cleanupState.lastTime,cleanupState.nextRefresh};std::set<std::uint64_t> everything;for(const auto& l:cleanupState.listings)everything.insert(l.id);
    Check(M::Compact(cleanupState,everything)==4&&cleanupState.listings.size()==8,"even an overbroad proof cannot remove active, uncollected, unresolved or owner-ambiguous records");
    Check(cleanupState.history.size()==1&&cleanupState.history[0].origin==3&&cleanupState.history[0].icon==receipt.icon,"independent history receipt and artwork survive full-record removal");
    Check(cleanupState.watches[0].query=="cap"&&cleanupState.watches[0].seen==std::vector<std::uint64_t>{10}&&cleanupState.watches[0].pending.empty(),"saved search remains while obsolete offer receipts are removed");
    Check(unchangedClock==std::tuple{cleanupState.seed,cleanupState.nextId,cleanupState.lastTime,cleanupState.nextRefresh}&&M::Compact(cleanupState,everything)==0,"compaction is idempotent and never reuses IDs or changes clocks/seeds");
    {M::State shared;shared.nextId=10;shared.listings={CleanupListing(1,"expired"),CleanupListing(2,"claiming",true,"Seller")};shared.listings[1].item=shared.listings[0].item;
        Check(M::Compact(shared,{1})==0,"an expired record sharing an unresolved transaction identity remains protected");
        shared.listings.resize(1);M::BuyingRequest journal;journal.id=3;journal.owner="Seller";journal.status="fulfilling";journal.inputs.push_back({shared.listings[0].item,1});shared.requests={journal};
        Check(M::Compact(shared,{1})==0&&M::ProtectedTemporary(shared,shared.listings[0].item),"legacy request input journals protect both metadata and native stock");
        shared.requests[0].inputs.clear();shared.requests[0].outputs={shared.listings[0].item};Check(M::Compact(shared,{1})==0,"uncertain request outputs remain protected too");}
    const auto oldItems=R::items;const auto oldInventory=R::inventory;const auto oldStock=R::stockIndex.load(),oldEscrow=R::escrowIndex.load();const auto oldPageGame=R::pageGame.load();const auto oldFault=R::stockFault.load();auto oldWorld=world;auto oldOwned=MarketCompletedNative::owned;
    ItemService cleanupService{};cleanupService.getItemInfo=Get;cleanupService.destroyItem=CleanupDestroy;InventoryService cleanupInventory{};cleanupInventory.forEachInventoryItem=CleanupEnumerate;
    R::items=&cleanupService;R::inventory=&cleanupInventory;R::stockIndex=11;R::escrowIndex=12;R::pageGame=generation.load();R::stockFault=false;MarketCompletedNative::owned.clear();cleanupDestroyCalls=0;cleanupDestroyFails=cleanupReadFails=cleanupPretendDestroy=false;
    {M::State proof;proof.nextId=20;proof.listings={CleanupListing(1,"expired"),CleanupListing(2,"claimed",true,"Seller"),CleanupListing(3,"cancelled",true,"Other"),CleanupListing(4,"sold",true,"Seller")};
        world.clear();std::vector<Items::ItemInfo> observed;Check(R::CompactMarketState(55,proof,"Seller",observed)==2&&proof.listings.size()==2,"runtime only compacts this character's settled records and verified absent unpaid stock");
        Check(proof.listings[0].owner=="Other"&&proof.listings[1].status=="sold","other characters and uncollected payment remain byte-for-byte records");}
    {M::State proof;proof.nextId=20;proof.listings={CleanupListing(1,"expired"),CleanupListing(2,"claimed",true,"Seller")};
        auto stockItem=Item(1,"cap",Items::ItemContainer::CustomPage,11);auto escrowItem=Item(2,"cap",Items::ItemContainer::CustomPage,12);world={stockItem,escrowItem};std::vector<Items::ItemInfo> observed;
        Check(R::CompactMarketState(55,proof,"Seller",observed)==1&&world.size()==1&&world[0].handle==escrowItem.handle&&proof.listings[0].id==2,"native cleanup removes exact unpaid stock but preserves any original still in escrow");}
    for(unsigned fault=0;fault<3;++fault){M::State proof;proof.nextId=5;proof.listings={CleanupListing(1,"expired")};world={Item(1,"cap",Items::ItemContainer::CustomPage,11)};std::vector<Items::ItemInfo> observed;R::stockFault=false;
        cleanupDestroyFails=fault==0;cleanupReadFails=fault==1;cleanupPretendDestroy=fault==2;bool rejected=false;try{R::CompactMarketState(55,proof,"Seller",observed);}catch(...){rejected=true;}
        Check(proof.listings.size()==1&&(fault==2||rejected),"failed reads, failed deletion and false-success deletion never authorize record removal");}
    cleanupDestroyFails=cleanupReadFails=cleanupPretendDestroy=false;R::stockFault=false;
    {M::State proof;proof.nextId=10;proof.listings={CleanupListing(1,"expired"),CleanupListing(2,"reserved",false,"Seller")};proof.listings[1].item=proof.listings[0].item;
        world={Item(1,"cap",Items::ItemContainer::CustomPage,11)};std::vector<Items::ItemInfo> observed;const auto previousDeletes=cleanupDestroyCalls;
        Check(R::CompactMarketState(55,proof,"Seller",observed)==0&&cleanupDestroyCalls==previousDeletes&&world.size()==1,"a shared reserved identity is never destroyed as disposable stock");}
    {M::State proof;proof.nextId=10;proof.listings={CleanupListing(1,"expired"),CleanupListing(2,"reserved",false,"Seller")};proof.listings[1].item=proof.listings[0].item;
        auto root=Item(1,"cap",Items::ItemContainer::CustomPage,11);world={root};MarketCompletedNative::owned.push_back({root,{},{}});const auto previousDeletes=cleanupDestroyCalls;
        Check(!MarketCompletedNative::Cleanup(&cleanupService,55,11,&proof)&&cleanupDestroyCalls==previousDeletes&&!MarketCompletedNative::owned.empty(),"runeword cleanup retains a protected stock root and its provenance");MarketCompletedNative::owned.clear();}
    {M::State proof;proof.nextId=10;proof.listings={CleanupListing(1,"expired"),CleanupListing(3,"claiming",true,"Seller")};
        auto root=Item(1,"cap",Items::ItemContainer::CustomPage,11);root.socketCount=root.socketedItemCount=1;auto component=Item(3,"cap",Items::ItemContainer::CustomPage,11);world={root,component};
        MarketCompletedNative::owned.push_back({root,{component},{component.handle}});const auto previousDeletes=cleanupDestroyCalls;std::vector<Items::ItemInfo> observed;bool rejected=false;
        try{R::CompactMarketState(55,proof,"Seller",observed);}catch(...){rejected=true;}
        Check(rejected&&cleanupDestroyCalls==previousDeletes&&world.size()==2&&proof.listings.size()==2,"a protected runeword component prevents root destruction and all record pruning");
        MarketCompletedNative::owned.clear();R::stockFault=false;
    }
    {M::State proof;proof.nextId=10;proof.listings={CleanupListing(1,"expired")};world={Item(1,"cap",Items::ItemContainer::Inventory)};std::vector<Items::ItemInfo> observed;
        Check(R::CompactMarketState(55,proof,"Seller",observed)==0&&world.size()==1,"unexpected expired stock found in player inventory remains for review");}
    {M::State bounded;bounded.nextId=100000;M::Catalog economy;M::Entry base;base.id="cap";base.name="Cap";base.code=Item(1,"cap",Items::ItemContainer::Inventory).code;base.kind="base";base.bands={{.5,.01,.02}};economy.entries={base};
        for(unsigned i=0;i<M::MaxListingRecords;++i)bounded.listings.push_back(CleanupListing(i+1,"sold",true,"Seller"));
        M::Settings limits;M::Advance(bounded,economy,limits,100);Check(bounded.listings.size()==M::MaxListingRecords&&M::StockLimited(bounded,limits),"a full protected ledger permits updates/collection views while stock refill stops");
        bounded.listings.resize(M::StockRecordBudget-2);bounded.nextRefresh=0;M::Advance(bounded,economy,limits,101);Check(bounded.listings.size()==M::StockRecordBudget,"new NPC stock leaves eight record slots for player journals");
        M::State repeat;repeat.nextId=100000;repeat.listings={CleanupListing(1,"sold",true,"Seller")};world.clear();std::vector<Items::ItemInfo> observed;
        for(unsigned tick=0;tick<600;++tick){for(unsigned n=0;n<40;++n){auto l=CleanupListing(repeat.nextId++,"expired");repeat.listings.push_back(std::move(l));}R::CompactMarketState(55,repeat,"Seller",observed);
            Check(repeat.listings.size()==1&&repeat.listings[0].status=="sold","repeated stock retirement cannot grow the ledger or consume uncollected payment");}
    }
    R::items=oldItems;R::inventory=oldInventory;R::stockIndex=oldStock;R::escrowIndex=oldEscrow;R::pageGame=oldPageGame;R::stockFault=oldFault;world=std::move(oldWorld);MarketCompletedNative::owned=std::move(oldOwned);
}
inline void CompactionAudit(const std::filesystem::path& package,const std::filesystem::path& recipe,const std::filesystem::path& ledger,const std::filesystem::path& output) {
    using namespace TownVendor;Scrap::Definitions actualItems;std::string error;Check(Scrap::ReadDefinitions(package,actualItems,error),"read compaction audit definitions");
    const auto actualRules=MarketGeneration::Read(package,actualItems);std::vector<unsigned char> catalogMember;RecipeFile::Read(recipe,&catalogMember);auto economy=M::ParseCatalog(RecipeFile::Inflate(catalogMember));MarketJewelPacks::Add(economy,actualRules);
    auto state=M::Load(ledger,economy);const auto original=M::Serialize(state);std::set<std::uint64_t> absentSimulation;for(const auto& l:state.listings)if(!l.player&&l.status=="expired"&&l.owner.empty())absentSimulation.insert(l.id);
    const auto originalCount=state.listings.size();const auto originalHistory=state.history.size();std::map<std::uint64_t,std::string> protectedRecords;
    for(const auto& l:state.listings)if(M::Unresolved(l)||l.player){M::State one;one.listings={l};protectedRecords[l.id]=M::Serialize(one);}
    const auto removed=M::Compact(state,absentSimulation);
    for(const auto& [id,serialized]:protectedRecords){const auto found=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id==id;});Check(found!=state.listings.end(),"audit retains every player/pending record");M::State one;one.listings={*found};Check(M::Serialize(one)==serialized,"audit protected fields are unchanged");}
    Check(state.history.size()==originalHistory,"audit retains history");const auto compacted=M::Serialize(state);Check(M::ParseState(compacted,economy).listings.size()==state.listings.size(),"compacted actual-mod state roundtrips without old origin records");
    std::ofstream report(output);report<<R"({"simulation_only":true,"requires_runtime_stock_absence_verification":true,"before_records":)"<<originalCount<<R"(,"removed_expired_records":)"<<removed<<R"(,"after_records":)"<<state.listings.size()<<R"(,"before_bytes":)"<<original.size()+40<<R"(,"after_bytes":)"<<compacted.size()+40<<R"(,"protected_records_unchanged":true,"history_unchanged":true})";
    std::cout<<"Read-only simulation: "<<originalCount<<" -> "<<state.listings.size()<<" records; "<<removed<<" expired records removable only after runtime stock verification.\n";
}
