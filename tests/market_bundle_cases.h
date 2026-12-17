#pragma once
inline void BundleCases(const std::filesystem::path& package,const M::Catalog& data) {
    using namespace TownVendor;const auto oldCatalog=R::catalog;const auto oldService=R::items;const auto oldInventory=R::inventory;
    const auto oldStringId=stringId;const auto oldStringText=stringText;const auto oldPage=R::stockPage;const auto oldIndex=R::stockIndex.load();stringId=UiStringId;stringText=UiStringText;
    ItemService service{};service.createItem=CreateItem;service.getItemInfo=Get;service.getItemDetails=Details;service.destroyItem=Destroy;service.executeExistingItemTransaction=Move;
    InventoryService inventories{};inventories.forEachInventoryItem=Enumerate;R::inventory=&inventories;R::items=&service;R::catalog=data;R::stockPage=100;R::stockIndex=11;
    const auto e=std::find_if(data.entries.begin(),data.entries.end(),[](const auto& entry){return entry.code==0x20767067u&&entry.kind=="material";});Check(e!=data.entries.end()&&R::generationRules.Commodity(*e),"Perfect Amethyst is a normal active-mod bundle commodity");
    M::State state;state.seed=1234;state.nextId=43;M::Listing lot;lot.id=42;lot.entry=e->id;lot.name=e->name;lot.bundleCount=3;lot.bundleItems.resize(2);state.listings={lot};world.clear();
    std::vector<Items::ItemInfo> snapshot;R::PrepareOffer(55,state.listings[0],snapshot);auto& listing=state.listings[0];
    Check(world.size()==3&&snapshot.size()==3&&listing.item.quantity==1&&listing.bundleItems.size()==2,"one bundle prepares three distinct native items, not an impossible gem stack");
    Check(M::ListingName(listing).starts_with("3 \xc3\x97 ")&&listing.fair>0,"displayed quantity and lot valuation cover the whole bundle");
    Check(std::abs(listing.fair-M::Price(*e,.5)*3)<1e-8,"lot valuation prices all three units rather than just the first gem");
    const auto persisted=M::Serialize(state);Check(M::Serialize(M::ParseState(persisted,data))==persisted,"bundle count and all exact native identities survive ledger roundtrip");
    {R::TemporaryStock temporary{55,state};Check(temporary.Clear()&&world.empty(),"browsing cleans up every bundle unit");}snapshot.clear();R::PrepareOffer(55,listing,snapshot);
    Check(M::Serialize(state)==persisted&&world.size()==3,"reopening replays every original unit and preserves the exact lot price");
    {const auto missing=world.back();world.pop_back();snapshot=world;bool stopped=false;try{R::Buy(55,listing,snapshot,"Tester",state,package/"market-fixtures/bundle-missing.market");}catch(...){stopped=true;}Check(stopped&&listing.status=="available"&&world.size()==2,"a missing bundle unit prevents payment and purchase journaling");world.push_back(missing);}
    listing.payment=M::ParsePayment(data,"2 Ist");auto currency=Item(1,"r24",Items::ItemContainer::Inventory,0,2);world.push_back(currency);snapshot=world;commits=0;failMoves=true;bool refused=false;
    try{R::Buy(55,listing,snapshot,"Tester",state,package/"market-fixtures/bundle.market");}catch(...){refused=true;}
    Check(refused&&world.size()==4&&listing.status=="available"&&commits==0,"failed atomic bundle delivery preserves the whole lot and payment");
    failMoves=false;R::Buy(55,listing,snapshot,"Tester",state,package/"market-fixtures/bundle.market");
    Check(commits==1&&listing.status=="purchased"&&world.size()==3&&std::all_of(world.begin(),world.end(),[](const auto& item){return item.container==Items::ItemContainer::Inventory;}),"one atomic exchange delivers all gems and charges the total once");
    refused=false;try{R::PrepareOffer(55,listing,snapshot);}catch(...){refused=true;}Check(refused&&world.size()==3,"purchased bundles cannot be recreated through a stale action");
    auto recovery=state;recovery.listings[0].status="reserved";R::Reconcile(55,recovery,world,"Tester",{});Check(recovery.listings[0].status=="purchased","all delivered units reconcile a reserved bundle without another charge");
    recovery.listings[0].status="reserved";world[0].container=Items::ItemContainer::CustomPage;world[0].inventoryPage=11;R::Reconcile(55,recovery,world,"Tester",{});
    Check(recovery.listings[0].status=="reserved","partial or uncertain delivery stays journaled and cannot recreate missing units");
    for(const auto* change:{"bundle_count = 13","bundle_count = 0","bundle_count = '3'"}){auto bad=persisted;const auto at=bad.find("bundle_count = 3");bad.replace(at,16,change);refused=false;try{M::ParseState(bad,data);}catch(...){refused=true;}Check(refused,"invalid bundle quantities are refused");}
    auto singleton=state;singleton.listings[0].bundleCount=1;singleton.listings[0].bundleItems.clear();Check(M::ParseState(M::Serialize(singleton),data).listings[0].bundleCount==1,"legacy singleton format remains readable");
    auto economy=data;for(auto& entry:economy.entries)entry.bundleEligible=R::generationRules.Commodity(entry);M::State fresh;fresh.seed=200;M::Settings settings;settings.listings=8;M::Advance(fresh,economy,settings,1000);
    Check(std::any_of(fresh.listings.begin(),fresh.listings.end(),[](const auto& item){return item.bundleCount>1;}),"fresh stock guarantees a bundle when eligible commodities exist");
    {auto key=*e;PackItemCode("key",key.code);key.id="bundle-key";key.name="Key";R::catalog.entries.push_back(key);world.clear();M::State keys;keys.nextId=45;M::Listing keyLot;keyLot.id=44;keyLot.entry=key.id;keyLot.bundleCount=3;keyLot.bundleItems.resize(2);keys.listings={keyLot};snapshot.clear();R::PrepareOffer(55,keys.listings[0],snapshot);
        Check(world.size()==3&&std::all_of(world.begin(),world.end(),[](const auto& unit){return unit.quantity==1;}),"stackable key bundles request exact single-key units instead of native default stacks");R::TemporaryStock temporary{55,keys};Check(temporary.Clear()&&world.empty(),"all stackable key units are reclaimed after browsing");}
    R::catalog=oldCatalog;R::items=oldService;R::inventory=oldInventory;R::stockPage=oldPage;R::stockIndex=oldIndex;stringId=oldStringId;stringText=oldStringText;world.clear();
}
