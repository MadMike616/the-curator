#pragma once
bool purchasePlacementFails{};
Items::Result __cdecl CommunityMove(const PluginContext* context,const Items::ExistingItemTransaction* tx,Items::ExistingItemTransactionResult* result) noexcept {
    if(purchasePlacementFails){result->failureIndex=tx->operationCount-1;return Items::Result::Conflict;}return Move(context,tx,result);
}
inline void CommunityCases() {
    using namespace TownVendor;const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();std::vector<unsigned char> bytes;RecipeFile::Read(source/"presets/base.curator",&bytes);const auto publicData=M::ParseCatalog(RecipeFile::Inflate(bytes));
    M::Catalog economy;economy.suffixCount=1;economy.currencies=publicData.currencies;
    M::Entry gem;gem.id="community:gem";gem.name="Perfect Sapphire";PackItemCode("gpb",gem.code);gem.kind="material";gem.bundleEligible=true;gem.bands={{.5,.02,.02}};
    M::Entry base;base.id="community:base";base.name="Archon Plate";PackItemCode("utp",base.code);base.kind="base";base.sockets=4;base.ethereal=true;base.bands={{.5,.2,.3}};
    auto other=gem;other.id="community:other";other.name="Perfect Ruby";PackItemCode("gpr",other.code);economy.entries={gem,base,other};
    for(unsigned seed=1;seed<=8;++seed){M::State rotated;rotated.seed=seed;M::Settings settings;
        for(unsigned round=0;round<3;++round){M::Advance(rotated,economy,settings,1000+round*10000);Check(rotated.requests.empty(),"ordinary stock rotations never create removed NPC requests");}}
    M::State state;state.seed=9;state.nextId=2;M::Listing offer;offer.id=1;offer.entry=gem.id;offer.name=gem.name;offer.created=100;offer.expires=10000000000ll;state.listings={offer};
    const auto oldCatalog=R::catalog;const auto oldRules=R::generationRules;const auto oldPolicy=R::eligibility;const auto oldTraits=R::traits;const auto oldIndex=R::searchIndex;const auto oldCategories=R::categories;
    const auto oldItems=R::items;const auto oldInventory=R::inventory;const auto oldPage=R::stockPage;const auto oldStock=R::stockIndex.load();const auto oldStrings=stringId;const auto oldText=stringText;
    R::catalog=economy;R::generationRules={};R::eligibility={};R::traits={};R::searchIndex.clear();R::categories.clear();R::stockPage=100;R::stockIndex=11;stringId=UiStringId;stringText=UiStringText;
    for(const auto& e:economy.entries)R::eligibility.codes[e.code]={false,true};
    MarketGeneration::Base nativeBase;nativeBase.normalOnly=true;nativeBase.types={"gem"};R::generationRules.bases[gem.code]=nativeBase;
    ItemService service{};service.getItemInfo=Get;service.getItemDetails=Details;service.executeExistingItemTransaction=CommunityMove;R::items=&service;
    InventoryService inventory{};inventory.forEachInventoryItem=Enumerate;R::inventory=&inventory;
    R::Job job;job.character="CommunityTester";job.search="Perfect Sapphire";R::SaveWatch(state,job);
    Check(state.watches.size()==1&&state.watches[0].seen==std::vector<std::uint64_t>{1},"saving a search establishes a baseline without notifying for old stock");
    bool duplicate=false;try{R::SaveWatch(state,job);}catch(const R::TradeFailure& e){duplicate=e.key=="SearchExists";}Check(duplicate,"duplicate saved searches are rejected");
    auto fresh=offer;fresh.id=state.nextId++;state.listings.push_back(fresh);R::ObserveWatches(state,job.character);
    Check(state.watches[0].pending==std::vector<std::uint64_t>{fresh.id},"only newly matching offers become pending alerts");
    R::ObserveWatches(state,job.character);Check(state.watches[0].pending.size()==1,"repeated polls cannot duplicate a pending match");
    auto wrong=fresh;wrong.id=state.nextId++;wrong.name="Wrong Gem";wrong.entry=base.id;state.listings.push_back(wrong);R::ObserveWatches(state,"OtherCharacter");Check(state.watches[0].pending.size()==1,"another character's polling cannot change private watch receipts");
    const auto saved=M::Serialize(state);Check(M::Serialize(M::ParseState(saved,economy))==saved,"saved search terms, quality and accepted/pending receipts roundtrip");
    M::RecordTrade(state,offer.id,"Bought",job.character,gem.name,"Normal",gem.code,2,1,{{economy.currencies[0].code,1}},1000);const auto records=state.history.size();
    M::RecordTrade(state,offer.id,"Bought",job.character,gem.name,"Normal",gem.code,2,1,{{economy.currencies[0].code,1}},1000);Check(state.history.size()==records,"a recovered purchase is recorded once");
    auto bounded=state;for(unsigned i=0;i<205;++i){const auto origin=bounded.nextId++;M::RecordTrade(bounded,origin,"Returned",job.character,gem.name,"Normal",gem.code,2,1,{},1001+i);}
    Check(bounded.history.size()==200&&bounded.history.front().at==1006&&bounded.history.back().at==1205,"trade history retains the latest two hundred real events");
    Check(M::Serialize(M::ParseState(M::Serialize(bounded),economy))==M::Serialize(bounded),"bounded history with empty return payments survives reload");
    auto malformed=state;malformed.watches[0].pending.push_back(1);bool badReceipt=false;try{M::ParseState(M::Serialize(malformed),economy);}catch(const std::exception&){badReceipt=true;}Check(badReceipt,"a watch cannot mark the same listing both seen and pending");
    malformed=state;for(unsigned i=1;i<13;++i){auto extra=state.watches[0];extra.id=malformed.nextId++;malformed.watches.push_back(extra);}bool badLimit=false;try{M::ParseState(M::Serialize(malformed),economy);}catch(const std::exception&){badLimit=true;}Check(badLimit,"on-disk searches enforce the same twelve-per-character limit as the UI");
    const auto directory=std::filesystem::temp_directory_path()/("curator-community-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));Check(!std::filesystem::exists(directory),"activity fixture has an unused temporary directory");std::filesystem::create_directories(directory);const auto path=directory/"trade.market";
    // Read/reconcile old journals without creating, consuming or moving items.
    const std::vector<M::Payment> payment{{economy.currencies[0].code,1}};
    auto legacyState=state;M::BuyingRequest legacy;legacy.id=legacyState.nextId++;legacy.entry=gem.id;legacy.name=gem.name;legacy.quantity=1;legacy.created=100;legacy.expires=10000;legacy.reward=payment;
    legacyState.requests={legacy};Check(M::ParseState(M::Serialize(legacyState),economy).requests.size()==1,"a testing.5 open request remains readable during migration");
    M::RetireRequests(legacyState);Check(legacyState.requests.empty()&&legacyState.watches.size()==state.watches.size()&&legacyState.history.size()==state.history.size(),"removed open requests retire without changing searches or history");
    auto original=Item(800,"gpb",Items::ItemContainer::Inventory);auto reward=Item(801,"r01",Items::ItemContainer::Inventory);reward.code=payment[0].code;
    legacy.status="fulfilling";legacy.owner=job.character;legacy.inputs={M::RequestInput{R::Fingerprint(original),1}};legacy.outputs={R::Fingerprint(reward)};
    legacyState.requests={legacy};Check(M::Serialize(M::ParseState(M::Serialize(legacyState),economy))==M::Serialize(legacyState),"legacy pending request identities roundtrip unchanged");
    world={original};R::RecoverRequests(legacyState,world,job.character);M::RetireRequests(legacyState);
    Check(legacyState.requests.empty()&&world.size()==1&&R::Fingerprint(world[0])==R::Fingerprint(original),"an uncommitted legacy request retires without consuming its original");
    legacyState.requests={legacy};world={reward};const auto historyBefore=legacyState.history.size();R::RecoverRequests(legacyState,world,job.character);M::RetireRequests(legacyState);
    Check(legacyState.requests.empty()&&legacyState.history.size()==historyBefore+1&&world.size()==1,"a committed legacy request records its existing result without another payment");
    legacyState.requests={legacy};world.clear();R::RecoverRequests(legacyState,world,job.character);M::RetireRequests(legacyState);
    Check(legacyState.requests.size()==1&&legacyState.requests[0].status=="fulfilling"&&world.empty(),"an ambiguous old journal stays retained without minting replacement items");
    M::Save(path,legacyState);Check(M::Serialize(M::Load(path,economy))==M::Serialize(legacyState),"unresolved legacy journals and activity survive reload");
    std::vector<Items::ItemInfo> snapshot;
    M::State purchase;purchase.nextId=2;auto stock=Item(600,"gpb",Items::ItemContainer::CustomPage,11);stock.itemLevel=99;M::Listing lot;lot.id=1;lot.entry=gem.id;lot.name=gem.name;lot.item=R::Fingerprint(stock);lot.payment=payment;purchase.listings={lot};world={stock};snapshot=world;
    bool missing=false;try{R::Buy(55,purchase.listings[0],snapshot,job.character,purchase,path);}catch(const R::TradeFailure& e){missing=e.key=="MissingPayment"&&e.detail==M::PaymentText(economy,payment);}Check(missing&&purchase.listings[0].status=="available"&&world.size()==1,"purchase errors name the exact missing currency without mutating inventory");
    auto coin=Item(601,"r01",Items::ItemContainer::Inventory);coin.code=payment[0].code;world.push_back(coin);snapshot=world;purchasePlacementFails=true;bool placement=false;
    try{R::Buy(55,purchase.listings[0],snapshot,job.character,purchase,path);}catch(const R::TradeFailure& e){placement=e.key=="PlacementFailed";}purchasePlacementFails=false;
    Check(placement&&world.size()==2&&purchase.listings[0].status=="available","a failed delivery is identified separately from missing payment and preserves both sides");
    // Exercise accepted chat delivery and its persisted acknowledgement through the real notification path.
    const auto oldChat=R::saleChat;const auto oldIdentity=R::saleIdentity;const auto oldMod=R::modDirectory,oldData=R::dataDirectory;const auto oldOffline=offline;
    const auto oldReady=R::ready.load(),oldInstalled=installed.load(),oldGame=gameActive.load(),oldSingle=single;const auto oldSaleOwner=saleOwner;const auto oldSaleHc=saleHardcore,oldIdentityValid=saleIdentityValid,oldGameThread=saleGameThread;
    ChatCommandService chat{};chat.postLocalLine=PostSale;R::saleChat=&chat;R::saleIdentity=SaleIdentity;R::modDirectory=R::dataDirectory=directory;R::ready=true;installed=true;gameActive=true;single=true;offline=Offline;saleOwner=job.character;saleHardcore=false;saleIdentityValid=true;saleGameThread=false;
    const auto statePath=R::StatePath(false);M::Save(statePath,state);chatLines.clear();chatResult=ChatCommands::Result::Unavailable;
    R::NotifyWatches(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())));Check(chatLines.empty()&&!M::Load(statePath,economy).watches[0].pending.empty(),"a rejected chat line leaves its watch receipt pending for retry");
    chatResult=ChatCommands::Result::Success;R::NotifyWatches(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())));Check(chatLines.size()==1&&chatLines[0].find("1 new matching offers")!=std::string::npos,"a new matching offer produces one local chat notification");
    R::sentWatchNotices.clear();R::NotifyWatches(owner,reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load())));Check(chatLines.size()==1&&M::Load(statePath,economy).watches[0].pending.empty(),"persisted watch acknowledgements prevent repeats after restarting");
    R::saleChat=oldChat;R::saleIdentity=oldIdentity;R::modDirectory=oldMod;R::dataDirectory=oldData;R::ready=oldReady;installed=oldInstalled;gameActive=oldGame;single=oldSingle;offline=oldOffline;saleOwner=oldSaleOwner;saleHardcore=oldSaleHc;saleIdentityValid=oldIdentityValid;saleGameThread=oldGameThread;R::sentWatchNotices.clear();chatLines.clear();
    const auto tempParent=std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());Check(directory.parent_path()==tempParent,"activity fixture cleanup is confined to its own temp directory");std::filesystem::remove_all(directory);
    R::catalog=oldCatalog;R::generationRules=oldRules;R::eligibility=oldPolicy;R::traits=oldTraits;R::searchIndex=oldIndex;R::categories=oldCategories;R::items=oldItems;R::inventory=oldInventory;R::stockPage=oldPage;R::stockIndex=oldStock;stringId=oldStrings;stringText=oldText;world.clear();
}
