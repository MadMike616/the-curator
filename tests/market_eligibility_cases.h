#pragma once
unsigned protectedDetailCalls{};
Items::Result __cdecl ProtectedDetails(const PluginContext* context,ItemHandle item,Items::ItemDetails* out,Items::ItemStatValue* values,unsigned capacity) noexcept {
    ++protectedDetailCalls;return Details(context,item,out,values,capacity);
}
inline void EligibilityCases(const std::filesystem::path& package,const M::Catalog& data) {
    using Q=Items::Quality;auto policy=R::eligibility;std::set<std::uint32_t> materials;
    for(const auto& entry:data.entries)if(entry.kind=="material"||entry.kind=="rune")materials.insert(entry.code);
    const auto ordinary=[&](const char* code){return Item(1,code,Items::ItemContainer::Inventory);};
    for(const auto* code:{"ear","d01","d22","s01","s30","mvw","mva","sol","hpo","rps","0sc","box","ass","xyz","tr2","qey","vip"})
        Check(!policy.Allowed(ordinary(code),materials)&&!policy.Allowed(ordinary(code),materials,true),"ears, dyes, collectibles, internal gear, unused rows and quest rewards cannot be bought or sold");
    for(const auto* code:{"key","r01","r33","gpv","jew","pk1","pk2","pk3","toa","tes","ceh","bet","fed","xa1","xa2","xa3","xa4","xa5","rt1","rt2","rt3"})
        Check(policy.Allowed(ordinary(code),materials)&&policy.Allowed(ordinary(code),materials,true),"ordinary gear/currencies and legitimate quest-flagged trade materials retain both directions");
    auto unknown=ordinary("zzz");Check(!policy.Allowed(unknown,materials),"unknown item codes cannot become merchandise");
    auto item=ordinary("rin");item.quality=Q::Magic;
    for(unsigned quality=4;quality<=8;++quality){item.quality=static_cast<Q>(quality);Check(!policy.Allowed(item,materials),"every identifyable quality requires its native identified state");}
    item.quality=Q::Magic;item.stateFlags=Items::ItemStateIdentified;Check(policy.Allowed(item,materials),"identified magic equipment remains eligible");
    for(unsigned quality:{1u,2u,3u}){item.quality=static_cast<Q>(quality);item.stateFlags=0;Check(policy.Allowed(item,materials),"ordinary white/gray equipment does not need a redundant identified bit");}
    std::array<Items::ItemInfo,2> bossCharms{};unsigned bossIndex=0;
    for(const auto* key:{"Annihilus","Hellfire Torch"}){
        const auto entry=std::find_if(data.entries.begin(),data.entries.end(),[&](const auto& e){return e.key==key;});Check(entry!=data.entries.end(),"boss charm resolves from its active unique key");
        auto charm=ordinary("cm1");charm.code=entry->code;charm.quality=Q::Unique;charm.qualityRecordId=entry->record;charm.stateFlags=Items::ItemStateIdentified;
        Check(policy.Allowed(charm,materials)&&!policy.Allowed(charm,materials,true)&&!policy.Offer(*entry,materials),"Annihilus/Torch remain sellable but cannot be generated or purchased");bossCharms[bossIndex++]=charm;
    }
    const auto gheedEntry=std::find_if(data.entries.begin(),data.entries.end(),[](const auto& e){return e.key=="Gheed's Fortune";});
    auto g=ordinary("cm3");g.quality=Q::Unique;g.qualityRecordId=gheedEntry->record;g.stateFlags=Items::ItemStateIdentified;
    Check(policy.Allowed(g,materials,true),"Gheed's Fortune is not caught by the Annihilus/Torch rule");
    auto edited=materials;edited.insert(ordinary("ass").code);Check(!policy.Allowed(ordinary("ass"),edited),"a catalog material label cannot whitelist a permanent quest reward");
    // Non-droppable base rows can legitimately host enabled named reward gear.
    auto custom=ordinary("xnp");custom.quality=Q::Unique;custom.qualityRecordId=static_cast<int>(policy.unique.size());custom.stateFlags=Items::ItemStateIdentified;
    policy.codes[custom.code]={};policy.unique.push_back({custom.code,true,false});
    Check(policy.Allowed(custom,materials),"an enabled unique on a non-droppable mod base remains legitimate");custom.quality=Q::Normal;
    Check(!policy.Allowed(custom,materials),"the unused ordinary version of that base stays excluded");
    const auto oldItems=R::items;const auto oldCatalog=R::catalog;const auto oldMaterials=R::declaredMaterials;const auto oldPage=R::escrowIndex.load();const auto oldStock=R::stockIndex.load();
    ItemService service{};service.getItemInfo=Get;service.getItemDetails=ProtectedDetails;service.executeExistingItemTransaction=Move;R::items=&service;R::catalog=data;R::declaredMaterials=materials;R::escrowIndex=12;R::stockIndex=11;
    for(const auto& charm:bossCharms){const auto entry=std::find_if(data.entries.begin(),data.entries.end(),[&](const auto& e){return e.code==charm.code&&e.record==charm.qualityRecordId;});
        Check(R::Eligible(charm)&&entry!=data.entries.end()&&R::FairValue(&*entry,charm)>0,"identified Annihilus/Torch retain Sell eligibility and a suggested value");}
    item=ordinary("rin");item.quality=Q::Magic;item.stateFlags=0;protectedDetailCalls=0;
    Check(!R::Eligible(item)&&!R::Match(item)&&!R::Perfect(item)&&R::FairValue(&data.entries[0],item)==0&&protectedDetailCalls==0,"unidentified items cannot reveal a name, perfect roll or quote through modifier reads");
    R::Row preview;preview.item=item;R::CapturePreview(preview);Check(!preview.previewValid&&protectedDetailCalls==0,"unidentified escrow does not capture hidden preview modifiers");
    M::State state;state.seed=1234;state.nextId=100;state.nextRefresh=100600;
    const auto pending=[&](Items::ItemInfo actual,const char* status,unsigned flags){M::Listing l;l.id=state.listings.size()+1;l.player=true;l.owner="Tester";l.status=status;l.item=R::Fingerprint(actual);l.itemFlags=flags;l.created=100000;l.expires=105400;l.fair=5;l.saleAt=100010;state.listings.push_back(l);};
    auto dye=ordinary("d01");dye.container=Items::ItemContainer::CustomPage;dye.inventoryPage=12;
    pending(dye,"active",0);pending(item,"active",0);pending(dye,"sold",0);pending(dye,"claiming",0);
    auto foreign=item;foreign.handle=foreign.runtimeId=90;foreign.generationSeed=90;pending(foreign,"active",UINT32_MAX);
    pending(bossCharms[0],"active",Items::ItemStateIdentified);pending(bossCharms[1],"active",Items::ItemStateIdentified);
    const auto initial=state.listings;world={dye};R::WithdrawIneligibleSales(state,world);
    Check(state.listings[0].status=="expired"&&state.listings[1].status=="expired"&&!state.listings[0].fair&&!state.listings[1].saleAt&&state.listings[0].item==initial[0].item,"pending excluded escrow becomes returnable with exact ownership retained");
    Check(state.listings[2].status=="sold"&&state.listings[3].status=="claiming"&&state.listings[2].saleAt==initial[2].saleAt,"sold and claiming history preserve payout recovery");
    Check(state.listings[4].status=="active"&&!state.listings[4].saleAt&&state.listings[4].fair==5&&state.listings[4].itemFlags==UINT32_MAX,"unverified legacy hidden-state sales pause until their original escrow can be checked");
    Check(state.listings[5].status=="active"&&state.listings[6].status=="active"&&state.listings[5].saleAt==100010,"known identified player Annihilus/Torch sales are unaffected");
    auto restored=M::ParseState(M::Serialize(state),data);Check(restored.listings[0].itemFlags==0&&restored.listings[4].itemFlags==UINT32_MAX&&restored.listings[5].itemFlags==Items::ItemStateIdentified,"known and legacy-unknown native item flags roundtrip without guessing");
    for(const auto* flags:{"-1","4","'1'","true"}){auto bad=M::Serialize(state);const auto at=bad.find("item_flags = 0");bad.replace(at,14,std::string("item_flags = ")+flags);bool refused=false;try{M::ParseState(bad,data);}catch(...){refused=true;}Check(refused,"invalid native state flags fail before any trade");}
    R::Claim(55,state.listings[0],world,state,package/"market-fixtures/eligibility-return.market");
    Check(state.listings[0].status=="cancelled"&&world.size()==1&&world[0].container==Items::ItemContainer::Inventory&&R::Fingerprint(world[0])==initial[0].item,"excluded legacy escrow can still return the exact original item");
    // A stale selected boss offer cannot reach payment/delivery even if its old
    // entry was marked offerable by a previous version or custom catalog.
    auto stock=bossCharms[0];stock.container=Items::ItemContainer::CustomPage;stock.inventoryPage=11;world={stock};M::Listing sale;sale.item=R::Fingerprint(stock);M::State trade;bool refused=false;
    try{R::Buy(55,sale,world,"Tester",trade,{});}catch(...){refused=true;}
    Check(refused&&world.size()==1&&sale.status=="available","purchase eligibility is rechecked before journaling or consuming payment");
    R::items=oldItems;R::catalog=oldCatalog;R::declaredMaterials=oldMaterials;R::escrowIndex=oldPage;R::stockIndex=oldStock;world.clear();
}
