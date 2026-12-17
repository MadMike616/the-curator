#pragma once
inline void RecoveryCases(const std::filesystem::path& directory,const M::Catalog& data) {
    const auto priorCatalog=R::catalog;const auto priorEscrow=R::escrowIndex.load();R::catalog=data;R::escrowIndex=12;
    const auto* commodity=M::FindEntry(data,"material:skl");Check(commodity&&R::generationRules.Commodity(*commodity),"reload recovery uses a genuine plain Skull commodity from current mod rules");
    auto gem=Item(1,"skl",Items::ItemContainer::Inventory);gem.generationSeed=0;gem.itemSeed=1858996142;gem.stateFlags=Items::ItemStateIdentified;
    M::Listing retained;retained.id=1;retained.entry=commodity->id;retained.player=true;retained.owner="Seller";retained.name="Flawless Skull";retained.status="sold";retained.item=R::Fingerprint(gem);retained.item.seed=1181966416;retained.itemFlags=gem.stateFlags;retained.payment=M::ParsePayment(data,"1 El");retained.created=1;retained.expires=9999999999;
    M::State state;state.nextId=10;state.listings={retained};world={gem};const auto moved=commits,paid=exchanges,created=nextId;
    R::Reconcile(55,state,world,"Seller",directory/"returned.market");
    Check(state.listings[0].status=="cancelled"&&state.listings[0].item==R::Fingerprint(gem),"reported zero-initialization Skull with changed starting seed retires its stale sold listing");
    Check(world.size()==1&&commits==moved&&exchanges==paid&&nextId==created,"returned commodity recovery keeps the original gem without moving, creating, consuming or paying anything");
    M::Save(directory/"returned.market",state);Check(M::Load(directory/"returned.market",data).listings[0].status=="cancelled","returned listing repair persists so it stays out of My Listings after restart");
    auto oldCancelled=retained;oldCancelled.id=2;oldCancelled.status="cancelled";state.listings={retained,oldCancelled};R::Reconcile(55,state,world,"Seller",{});
    Check(state.listings[0].status=="cancelled","an older cancelled listing of the same gem cannot block recovery");
    for(const auto* phase:{"active","listing","expired","sold"}){state.listings={retained};state.listings[0].status=phase;world={gem};R::Reconcile(55,state,world,"Seller",{});Check(state.listings[0].status=="cancelled","returned plain commodity recovery handles pending, active, expired and unclaimed sold phases");}
    state.listings={retained};auto duplicate=gem;duplicate.handle=duplicate.runtimeId=2;duplicate.itemSeed++;world={gem,duplicate};R::Reconcile(55,state,world,"Seller",{});
    Check(state.listings[0].status=="sold","two identical carried commodities are ambiguous and cannot retire a listing");
    auto competing=retained;competing.id=2;state.listings={retained,competing};world={gem};R::Reconcile(55,state,world,"Seller",{});
    Check(state.listings[0].status=="sold"&&state.listings[1].status=="sold","two outstanding listings cannot claim the same returned gem");
    state.listings={retained};world={gem};world[0].container=Items::ItemContainer::CustomPage;world[0].inventoryPage=12;R::Reconcile(55,state,world,"Seller",{});
    Check(state.listings[0].status=="sold"&&state.listings[0].item==R::Fingerprint(world[0]),"unique zero-seed commodity still in owned escrow rebinds its fingerprint for collection");
    state.listings={retained};world[0].inventoryPage=6;R::Reconcile(55,state,world,"Seller",{});Check(state.listings[0].item==retained.item,"foreign custom pages never provide replacement escrow identities");
    state.listings={retained};world={gem};world[0].quality=Items::Quality::Magic;R::Reconcile(55,state,world,"Seller",{});Check(state.listings[0].status=="sold","a magic gem cannot satisfy plain commodity recovery");
    for(unsigned property:{1u,2u,3u}){state.listings={retained};world={gem};if(property==1)world[0].socketCount=1;if(property==2)world[0].prefixIds[0]=1;if(property==3)world[0].stateFlags|=Items::ItemStateEthereal;R::Reconcile(55,state,world,"Seller",{});Check(state.listings[0].status=="sold","socketed, affixed or ethereal commodity candidates fail closed");}
    state.listings={retained};state.listings[0].status="claiming";world={gem};R::Reconcile(55,state,world,"Seller",{});Check(state.listings[0].status=="claiming","an uncertain payment claim is never discarded as a returned commodity");
    state.listings={retained};world={gem};R::Reconcile(55,state,world,"AnotherSeller",{});Check(state.listings[0].status=="sold","another character cannot reconcile or cancel the seller's listing");
    auto compact=retained;compact.item.generation=2393760865u;compact.item.seed=3497150770u;
    for(const auto* phase:{"active","listing","expired","sold"}){
        state.listings={compact};state.listings[0].status=phase;world={gem};R::Reconcile(55,state,world,"Seller",{});
        Check(state.listings[0].status=="cancelled"&&state.listings[0].item==R::Fingerprint(gem),"compact saved Skull losing a nonzero initialization seed retires the returned listing without payment");
        state.listings={compact};state.listings[0].status=phase;world={gem};world[0].container=Items::ItemContainer::CustomPage;world[0].inventoryPage=12;R::Reconcile(55,state,world,"Seller",{});
        Check(state.listings[0].status==(std::string(phase)=="listing"?"active":phase)&&state.listings[0].item==R::Fingerprint(world[0]),"compact zero-seed commodity still in owned escrow remains collectable after reload");
    }
    state.listings={compact};state.listings[0].status="claiming";world={gem};R::Reconcile(55,state,world,"Seller",{});
    Check(state.listings[0].status=="claiming"&&state.listings[0].item==compact.item,"weak commodity identity cannot settle an uncertain payment journal");
    competing=compact;competing.id=2;competing.item.generation=999;state.listings={compact,competing};world={gem};R::Reconcile(55,state,world,"Seller",{});
    Check(state.listings[0].status=="sold"&&state.listings[0].item==compact.item,"a second outstanding commodity blocks recovery even when its old seed differs");
    for(unsigned property:{1u,2u,3u,4u}){state.listings={compact};world={gem};if(property==1)world[0].socketCount=1;if(property==2)world[0].prefixIds[0]=1;if(property==3)world[0].stateFlags|=Items::ItemStateEthereal;if(property==4)world[0].suffixIds[2]=1;R::Reconcile(55,state,world,"Seller",{});Check(state.listings[0].status=="sold"&&state.listings[0].item==compact.item,"seed-loss fallback refuses modified commodities");}
    Check(commits==moved&&exchanges==paid&&nextId==created,"compact recovery creates no items or payments and performs no item moves");
    world.clear();R::catalog=priorCatalog;R::escrowIndex=priorEscrow;
}
