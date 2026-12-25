#pragma once
inline void SettlementCases() {
    using namespace TownVendor;M::Catalog economy;std::uint32_t payCode{};PackItemCode("r01",payCode);economy.currencies.push_back({payCode,"El",.01});
    M::Entry gem;gem.id="settlement:gem";gem.name="Perfect Sapphire";gem.kind="material";gem.icon="ITEMS/misc/gem/perfect_sapphire";PackItemCode("gpb",gem.code);economy.entries={gem};
    const std::string who="SettlementTester";auto original=Item(880,"gpb",Items::ItemContainer::CustomPage,12);
    M::Listing sale;sale.id=1;sale.entry=gem.id;sale.owner=who;sale.name=gem.name;sale.player=true;sale.status="active";sale.created=10;sale.expires=10000;sale.saleAt=100;sale.fair=1;sale.payment={{payCode,1}};sale.item=R::Fingerprint(original);
    M::State state;state.nextId=2;state.listings={sale};M::AdvanceSales(state,economy,101);
    Check(state.listings[0].status=="sold"&&state.history.empty(),"finding a buyer marks My Listings sold without creating premature History");
    M::RecordListing(state,state.listings[0],"Sold",101);Check(state.history.empty(),"the receipt writer rejects an uncollected sale");
    const auto oldItems=R::items;const auto oldCatalog=R::catalog;const auto oldEscrow=R::escrowIndex.load();const auto oldFails=failExchange,oldFault=faultExchangeAfterCommit;const auto oldExchanges=exchanges,oldNext=nextId;
    ItemService service{};service.getItemInfo=Get;service.getItemDetails=Details;service.executeTransaction=Exchange;R::items=&service;R::catalog=economy;R::escrowIndex=12;world={original};exchanges=0;
    const auto directory=std::filesystem::temp_directory_path()/("curator-settlement-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));Check(!std::filesystem::exists(directory),"settlement fixture uses an unused directory");std::filesystem::create_directories(directory);const auto path=directory/"trade.market";
    failExchange=true;bool failed=false;try{R::Claim(55,state.listings[0],world,state,path);}catch(const R::TradeFailure& e){failed=e.key=="CollectFailed";}
    Check(failed&&state.history.empty()&&world.size()==1&&exchanges==0,"failed collection creates no Sold entry and keeps the original");R::Reconcile(55,state,world,who,path);Check(state.listings[0].status=="sold"&&state.history.empty(),"retryable collection recovery still has no completed sale receipt");
    failExchange=false;faultExchangeAfterCommit=true;failed=false;try{R::Claim(55,state.listings[0],world,state,path);}catch(const R::TradeFailure& e){failed=e.key=="CollectFailed";}
    Check(failed&&state.history.empty()&&exchanges==1&&state.listings[0].status=="claiming","an uncertain callback after commit waits for authoritative receipt recovery");
    faultExchangeAfterCommit=false;R::Reconcile(55,state,world,who,path);
    Check(state.listings[0].status=="claimed"&&state.history.size()==1&&state.history[0].event=="Sold"&&state.history[0].at>101,"verified collected payment creates exactly one Sold entry at confirmation time");
    R::Reconcile(55,state,world,who,path);M::RecordListing(state,state.listings[0],"Sold",M::Now());Check(state.history.size()==1&&exchanges==1,"repeated recovery or receipt recording cannot duplicate a sale or payout");
    M::Save(path,state);auto reloaded=M::Load(path,economy);M::NormalizeHistory(reloaded);Check(reloaded.history.size()==1&&reloaded.history[0].event=="Sold","completed sale survives reload without a separate Payment Collected event");
    auto legacy=state;legacy.history.clear();legacy.historyPolicy=0;legacy.nextId=2;legacy.listings[0].status="claimed";
    M::RecordTrade(legacy,1,"Sold",who,gem.name,"Normal",gem.code,2,1,sale.payment,100);legacy.history.back().icon=gem.icon;legacy.history.back().color='0';legacy.history.back().graphic=2;
    M::RecordTrade(legacy,1,"Collected",who,gem.name,"Normal",gem.code,2,1,sale.payment,200);
    auto pending=sale;pending.id=legacy.nextId++;pending.status="sold";legacy.listings.push_back(pending);M::RecordTrade(legacy,pending.id,"Sold",who,gem.name,"Normal",gem.code,2,1,sale.payment,150);
    M::RecordTrade(legacy,99,"Bought",who,gem.name,"Normal",gem.code,2,1,sale.payment,50);
    auto before=legacy;before.history.clear();before.historyPolicy=1;M::NormalizeHistory(legacy);
    Check(legacy.historyPolicy==1&&legacy.history.size()==2&&legacy.history[0].event=="Sold"&&legacy.history[0].at==200,"legacy Sold/Collected pairs become one completed sale using collection time; unpaid sales disappear");
    Check(legacy.history[0].icon==gem.icon&&legacy.history[0].color=='0'&&legacy.history[0].graphic==2,"legacy pair consolidation retains known artwork and sprite metadata");
    auto withoutHistory=legacy;withoutHistory.history.clear();Check(M::Serialize(withoutHistory)==M::Serialize(before),"history migration never changes listing states, terms, item identities or payment balances");
    const auto migrated=M::Serialize(legacy);auto restored=M::ParseState(migrated,economy);M::NormalizeHistory(restored);Check(M::Serialize(restored)==migrated,"history migration is idempotent and its policy survives reload");
    Check(directory.parent_path()==std::filesystem::weakly_canonical(std::filesystem::temp_directory_path()),"settlement fixture cleanup stays in its own temporary directory");std::filesystem::remove_all(directory);
    R::items=oldItems;R::catalog=oldCatalog;R::escrowIndex=oldEscrow;failExchange=oldFails;faultExchangeAfterCommit=oldFault;exchanges=oldExchanges;nextId=oldNext;world.clear();
}
