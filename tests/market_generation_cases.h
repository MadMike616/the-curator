#pragma once
inline void GenerationCases(const std::filesystem::path& package) {
    using namespace TownVendor;namespace G=MarketGeneration;
    std::vector<unsigned char> member;RecipeFile::Read(package/"full.curator",&member);const auto data=M::ParseCatalog(RecipeFile::Inflate(member));const auto& rules=R::generationRules;
    unsigned offered=0,sets=0;
    for(const auto& e:data.entries)if(e.offerable&&e.kind!="runeword"){
        Check(rules.Offer(e),"every shipped offer satisfies active named records, affix levels/types/groups and socket/ethereal rules");++offered;
        if(e.quality==5){++sets;Check(R::eligibility.Offer(e,{}),"enabled Set records use the item column and remain eligible");}
    }
    Check(offered>9900&&sets==461,"generation audit covers the full live catalog, including every enabled Set");
    const auto get=[&](const std::string& id){const auto i=std::find_if(data.entries.begin(),data.entries.end(),[&](const auto& e){return e.id==id;});Check(i!=data.entries.end(),"requested adversarial generation fixture exists");return *i;};
    auto orb=get("base:ob1:4:noneth");orb.offerable=true;Check(!rules.Offer(orb),"four-socket orb request fails before native creation");
    auto low=get("magic:aq1:prefix:322");Check(low.level<99&&rules.Offer(low),"low-tier affix receives a naturally eligible item level");low.level=99;Check(!rules.Offer(low),"expired low-level affix is rejected at item level 99");
    {M::State state;state.offerPolicy=5;state.nextRefresh=100;state.nextId=5;M::Listing legacy;legacy.entry=low.id;legacy.item.code=low.code;state.listings={legacy,legacy,legacy,legacy};for(unsigned i=0;i<4;++i)state.listings[i].id=i+1;state.listings[1].player=true;state.listings[2].status="purchased";state.listings[3].status="purchased";state.listings[3].entry=std::find_if(data.entries.begin(),data.entries.end(),[](const auto& entry){return entry.key=="Mara's Kaleidoscope";})->id;
        const auto original=M::Serialize(state);G::Requalify(state,data);Check(state.offerPolicy==6&&!state.nextRefresh&&state.listings[0].status=="expired"&&state.listings[1].status=="available"&&state.listings[2].status=="purchased"&&state.listings[3].status=="available","one-time level correction retires only affected advertised unpaid NPC offers");
        Check(M::ParseState(M::Serialize(state),data).offerPolicy==6,"generation qualification roundtrips in the existing ledger format");
        state.listings[0].status="available";G::Requalify(state,data);Check(state.listings[0].status=="available"&&M::Serialize(state)!=original,"qualified new low-level offers are not repeatedly retired");}
    auto elite=get("magic:7cr:suffix:737");Check(!elite.offerable&&!rules.Offer(elite),"elite quality level cannot be bypassed to force a low-level affix");
    auto magic=std::find_if(data.entries.begin(),data.entries.end(),[&](const auto& e){return e.offerable&&e.quality==4&&!e.prefixes.empty();});Check(magic!=data.entries.end(),"legal Magic fixture exists");
    auto bad=*magic;bad.prefixes.push_back(bad.prefixes[0]);Check(!rules.Offer(bad),"Magic cannot have two prefixes or repeat a group");
    bad=*magic;bad.quality=6;bad.prefixes.push_back(bad.prefixes[0]);Check(!rules.Offer(bad),"Rare cannot duplicate an affix group");
    bad=*magic;bad.code=0x20313072u;Check(!rules.Offer(bad),"weapon or armor affixes cannot be forced onto a rune");
    const auto named=std::find_if(data.entries.begin(),data.entries.end(),[](const auto& e){return e.offerable&&e.quality==5;});bad=*named;bad.key+="wrong";Check(!rules.Offer(bad),"named record code, key and native index must agree");
    auto base=std::find_if(data.entries.begin(),data.entries.end(),[](const auto& e){return e.offerable&&e.kind=="base"&&e.quality==2&&!e.ethereal&&!e.sockets;});
    Check(base!=data.entries.end(),"legal empty base fixture exists");M::Listing listing;listing.id=1;listing.seed=10;listing.generation=11;const auto spec=R::Spec(*base,listing);
    auto item=Item(1,"key",Items::ItemContainer::CustomPage,11);item.code=spec.code;item.quality=spec.quality;item.itemLevel=spec.itemLevel;item.stateFlags=spec.stateFlags;
    Check(rules.Actual(item,spec,*base,6),"native base matching requested identity and properties passes");
    item.socketCount=6;Check(!rules.Actual(item,spec,*base,6),"unrequested native sockets fail post-creation validation");item.socketCount=0;item.itemLevel=1;
    Check(!rules.Actual(item,spec,*base,6),"native generation cannot silently substitute the requested item level");item.itemLevel=spec.itemLevel;item.stateFlags|=Items::ItemStateEthereal;
    Check(!rules.Actual(item,spec,*base,6),"native generation cannot silently substitute ethereal state");
    // Independent rule fixture checks same-group conflicts across prefix/suffix,
    // magic-only Rare affixes and a legal socket affix exceeding Larzuk's cap.
    G::Definitions fixture;G::Base b;b.level=1;b.sockets=4;b.caps={4,4,4};b.types.insert("armo");fixture.bases.emplace(item.code,b);
    G::Affix a;a.enabled=true;a.rare=true;a.group=1;a.allowed.insert("armo");fixture.prefixes={a};a.group=2;fixture.suffixes={a};
    Check(fixture.Affixes(b,6,99,{2},{1}),"Rare accepts distinct valid prefix and suffix groups");fixture.suffixes[0].group=1;
    Check(!fixture.Affixes(b,6,99,{2},{1}),"same group cannot occur across prefix and suffix");fixture.suffixes[0].group=2;fixture.prefixes[0].rare=false;
    Check(!fixture.Affixes(b,6,99,{2},{1}),"magic-only affix cannot appear on Rare");fixture.prefixes[0].sockets=4;
    M::Entry e;e.code=item.code;e.quality=4;e.prefixes={2};auto actual=item;actual.stateFlags=spec.stateFlags;actual.quality=Items::Quality::Magic;actual.prefixIds[0]=2;actual.socketCount=4;auto request=spec;request.quality=Items::Quality::Magic;
    Check(fixture.Actual(actual,request,e,2),"legal four-socket Magic prefix remains valid when Larzuk would only add two");actual.prefixIds[0]=3;
    Check(!fixture.Actual(actual,request,e,2),"unknown or silently substituted native affix is refused");
    auto invalidQuality=*base;invalidQuality.code=0x20313072u;invalidQuality.quality=4;Check(!rules.Offer(invalidQuality),"normal-only rune cannot become Magic");
    invalidQuality=*base;PackItemCode("jew",invalidQuality.code);Check(!rules.Offer(invalidQuality),"magic-only jewel cannot become Normal");
    const auto oldService=R::items;const auto oldCatalog=R::catalog;const auto oldStock=R::stockIndex.load();const auto oldPage=R::stockPage;
    ItemService service{};service.createItem=CreateItem;service.getItemInfo=Get;service.destroyItem=Destroy;R::items=&service;R::catalog=data;R::stockPage=100;R::stockIndex=11;
    for(unsigned fault:{1u,2u,3u}){creationFault=fault;M::Listing rejected;rejected.id=900+fault;rejected.entry=base->id;std::vector<Items::ItemInfo> snapshot;bool refused=false;
        try{R::PrepareOffer(55,rejected,snapshot);}catch(const R::UnsupportedOffer&){refused=true;}
        Check(refused&&world.empty()&&snapshot.empty()&&!rejected.item.code,"invalid native result is destroyed and never advertised or silently rerolled");}
    creationFault=0;R::items=oldService;R::catalog=oldCatalog;R::stockIndex=oldStock;R::stockPage=oldPage;
}
