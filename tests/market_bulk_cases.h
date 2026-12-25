#pragma once
namespace MarketBulkTests {
namespace M=TownVendor::Market;namespace G=TownVendor::MarketGeneration;namespace J=TownVendor::MarketJewelPacks;
struct Fixture {M::Catalog economy;G::Definitions rules;};
inline unsigned badRolls=2,rejectedRolls=0;
inline D2RL::Items::Result __cdecl RolledDetails(const D2RL::PluginContext* ctx,D2RL::ItemHandle handle,D2RL::Items::ItemDetails* out,D2RL::Items::ItemStatValue* values,unsigned capacity) noexcept {
    const auto result=MarketTests::Details(ctx,handle,out,values,capacity);
    if(capacity){const auto item=std::find_if(MarketTests::world.begin(),MarketTests::world.end(),[&](const auto& i){return i.handle==handle;});
        if(item!=MarketTests::world.end()&&(std::find(std::begin(item->prefixIds),std::end(item->prefixIds),10u)!=std::end(item->prefixIds)
            ||std::find(std::begin(item->suffixIds),std::end(item->suffixIds),5u)!=std::end(item->suffixIds))){
            if(badRolls){--badRolls;++rejectedRolls;values[0].value=15;}else values[0].value=5;}}
    return result;
}
inline Fixture Make(const M::Catalog& data) {
    Fixture f;f.economy.currencies=data.currencies;f.economy.suffixCount=5;f.rules.prefixes.resize(5);f.rules.suffixes.resize(5);
    std::uint32_t jewel{},gem{};TownVendor::PackItemCode("jew",jewel);TownVendor::PackItemCode("gpv",gem);
    G::Base base;base.level=1;base.rare=true;base.magicOnly=true;base.types={"jewl"};f.rules.bases[jewel]=base;
    base.magicOnly=false;base.rare=false;base.normalOnly=true;base.types={"gem"};f.rules.bases[gem]=base;
    M::Entry commodity;commodity.id="gem";commodity.name="Perfect Amethyst";commodity.code=gem;commodity.kind="material";commodity.bands={{.5,.05,.05}};commodity.bundleEligible=true;f.economy.entries.push_back(commodity);
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<5;++i){auto& a=(side?f.rules.suffixes:f.rules.prefixes)[i];
        a.enabled=a.rare=true;a.group=1+side*10+i;a.level=i==4?31:1;a.allowed={"jewl"};a.junkJewel=true;
        if(i==4){a.junkStats[17]={5,40,10};a.junkChance=1.0/6;}
        M::Entry e;e.id="cheap:"+std::to_string(side)+":"+std::to_string(i);e.name="Jewel";e.code=jewel;e.quality=4;e.kind="magic_pattern";
        (side?e.suffixes:e.prefixes).push_back(i+1+(side?0:5));e.bands={{.5,.01,i==4?2.0:.03}};f.economy.entries.push_back(e);}
    J::Add(f.economy,f.rules);return f;
}
inline void Audit(const std::filesystem::path& package,const std::filesystem::path& recipe) {
    TownVendor::Scrap::Definitions items;std::string error;Check(TownVendor::Scrap::ReadDefinitions(package,items,error),"read active jewel ancestry");
    auto rules=G::Read(package,items);std::vector<unsigned char> member;TownVendor::RecipeFile::Read(recipe,&member);auto economy=M::ParseCatalog(TownVendor::RecipeFile::Inflate(member));
    Check(economy.suffixCount==rules.suffixes.size(),"active recipe and affix offsets agree");J::Add(economy,rules);unsigned magic=0,rare=0;
    for(const auto& e:economy.entries)if(e.junkJewel&&e.offerable){Check(rules.Offer(e),"active junk jewel template obeys all generation constraints");(e.quality==4?magic:rare)++;}
    std::cout<<magic<<" magic and "<<rare<<" rare inexpensive jewel templates available\n";Check(magic&&rare,"active mod supports a mixed Random Jewels pack");
}
inline void Run(const M::Catalog& data) {
    Check(G::LowJewelAffix({{"mod1code","mana"},{"mod1min","5"},{"mod1max","10"}}),"small ordinary mana rolls qualify as crafting-jewel material");
    Check(G::LowJewelAffix({{"mod1code","dmg%"},{"mod1min","5"},{"mod1max","10"}}),"a normally desirable property is allowed when all its legal rolls are weak");
    for(const auto* code:{"swing1","skill","dmg-max","custom-unknown"})Check(!G::LowJewelAffix({{"mod1code",code},{"mod1min","1"},{"mod1max","1"}}),"fixed valuable and unsupported modifiers cannot enter the junk-jewel pool");
    Check(!G::LowJewelAffix({{"mod1code","mana"},{"mod1min","5"},{"mod1max","40"}}),"a modded high-value roll cannot qualify merely through its low affix level");
    M::Entry rollCheck;rollCheck.junkRollBounds[17]={5,10};std::array<D2RL::Items::ItemStatValue,1> rolled{{{17,0,5,0}}};
    Check(J::WorthlessRolls(rollCheck,rolled),"a weak roll from a stronger affix qualifies");rolled[0].value=30;
    Check(!J::WorthlessRolls(rollCheck,rolled)&&!J::WorthlessRolls(rollCheck,{}),"valuable or unreadable rolls are rejected before pack delivery");
    auto fixture=Make(data);auto& economy=fixture.economy;unsigned magic=0,rare=0,higherTier=0;
    for(const auto& e:economy.entries)if(e.junkJewel&&e.offerable){Check(e.bundleOnly&&!e.automaticQuote&&fixture.rules.Offer(e),"junk templates remain legal and separate from researched sale quotes");
        Check(e.quality!=6||e.prefixes.size()+e.suffixes.size()<=4,"rare jewel templates obey the four-affix limit");
        Check(M::Price(e,.5)<=.05,"random jewel members use inexpensive crafting-material value");
        for(auto id:e.prefixes){Check(fixture.rules.prefixes[id-6].junkJewel,"every prefix supports worthless legal rolls");higherTier+=fixture.rules.prefixes[id-6].level>12;}
        for(auto id:e.suffixes){Check(fixture.rules.suffixes[id-1].junkJewel,"every suffix supports worthless legal rolls");higherTier+=fixture.rules.suffixes[id-1].level>12;}(e.quality==4?magic:rare)++;}
    Check(magic&&rare,"active low-tier affixes create both magic and rare jewel templates");
    Check(higherTier>0,"higher-tier affixes are eligible when their actual rolls are constrained to junk values");
    std::uint32_t jewel{};TownVendor::PackItemCode("jew",jewel);const auto& jewelBase=fixture.rules.bases.at(jewel);
    Check(fixture.rules.Affixes(jewelBase,6,99,{6,7},{1,2})&&fixture.rules.Affixes(jewelBase,6,99,{6,7,8},{1})
        &&fixture.rules.Affixes(jewelBase,6,99,{6},{1,2,3}),"rare jewels allow the legal 2+2, 3+1 and 1+3 affix splits");
    Check(!fixture.rules.Affixes(jewelBase,6,99,{6,7,8},{1,2})&&!fixture.rules.Affixes(jewelBase,6,99,{6,7,8},{1,2,3}),"rare jewels reject five or six total affixes");
    const auto legacy=std::find_if(economy.entries.begin(),economy.entries.end(),[](const auto& e){return e.junkJewel&&!e.offerable&&e.quality==6;});
    Check(legacy!=economy.entries.end()&&!fixture.rules.Offer(*legacy),"old six-affix templates remain only as non-offerable ledger identities");
    M::State legacyState;legacyState.nextId=2;M::Listing oldPack;oldPack.id=1;oldPack.entry=legacy->id;oldPack.bundleEntries={legacy->id,legacy->id};oldPack.bundleCount=2;oldPack.bundleItems.resize(1);legacyState.listings={oldPack};
    const auto retained=M::Serialize(legacyState);Check(M::Serialize(M::ParseState(retained,economy))==retained,"old rejected packs still load without invalidating the rest of the Market ledger");
    M::RetireUnsupported(legacyState,economy,legacy->id);Check(legacyState.listings[0].status=="expired","an invalid old pack is withdrawn without rebuilding impossible members");
    auto balanced=economy;const auto rareEntry=std::find_if(balanced.entries.begin(),balanced.entries.end(),[](const auto& e){return e.junkJewel&&e.offerable&&e.quality==6;});
    auto ordinaryRare=*rareEntry;ordinaryRare.id="ordinary:rare";ordinaryRare.bundleOnly=ordinaryRare.junkJewel=false;balanced.entries.push_back(ordinaryRare);
    for(unsigned seed=1;seed<=50;++seed){M::State stock;stock.seed=seed;M::Settings settings;M::Advance(stock,balanced,settings,1000);
        Check(std::any_of(stock.listings.begin(),stock.listings.end(),[](const auto& l){return l.status=="available"&&l.entry=="ordinary:rare"&&l.bundleCount==1;}),"supported Rare singles receive a stock slot independently of Magic template count");}
    std::set<unsigned> counts;unsigned large=0,ordinaryPacks=0;std::set<std::string> assorted;
    for(unsigned seed=1;seed<=160;++seed){M::State state;state.seed=seed;M::Settings settings;settings.listings=24;M::Advance(state,economy,settings,1000);
        unsigned largeInStock=0,packs=0;for(auto& lot:state.listings)if(lot.bundleCount>1){++packs;if(lot.bundleCount>=20){++large;++largeInStock;counts.insert(lot.bundleCount);}else ++ordinaryPacks;
            if(M::RandomJewels(lot)){Check(lot.bundleEntries.size()==lot.bundleCount&&lot.name=="Random Jewels","mixed pack persists an independent template for every member");
                for(unsigned i=0;i<lot.bundleCount;++i){const auto* e=J::Member(economy,lot,i);Check(e&&e->junkJewel,"every random member comes from the qualified inexpensive pool");assorted.insert(e->id);}}
            const auto* entry=M::FindEntry(economy,lot.entry);std::mt19937_64 random(seed+lot.id);
            lot.payment=M::MakePayment(economy,M::Price(*entry,.5)*lot.bundleCount,random,entry->code,std::min(60u,64u-lot.bundleCount));
            unsigned payment=0;for(auto p:lot.payment)payment+=p.quantity;Check(payment+lot.bundleCount<=64,"large packs reserve transaction space for their full payment");}
        Check(packs>=2&&largeInStock<=2,"fresh stock includes commodity and jewel packs with bounded large-lot frequency");
        const auto saved=M::Serialize(state);Check(M::Serialize(M::ParseState(saved,economy))==saved,"all sizes and exact jewel member choices survive restart");}
    Check(counts==std::set<unsigned>{20,30,40}&&large>50&&large<ordinaryPacks,"20/30/40 packs appear occasionally rather than dominating ordinary packs");
    Check(assorted.size()>20,"random packs draw varied magic and rare property combinations");
    auto onlyExpensive=economy;for(auto& e:onlyExpensive.entries){e.junkJewel=false;e.bundleOnly=false;e.bundleEligible=e.kind=="material";e.bands={{.5,4,4}};}
    for(unsigned seed=1;seed<20;++seed){M::State s;s.seed=seed;M::Settings settings;M::Advance(s,onlyExpensive,settings,1000);Check(std::none_of(s.listings.begin(),s.listings.end(),[](const auto& l){return l.bundleCount>12;}),"expensive commodities keep ordinary pack sizes");}
    // Exercise production preparation and the existing atomic exchange through SDK fixtures.
    namespace R=TownVendor::MarketRuntime;namespace T=MarketTests;using namespace D2RL;
    const auto oldEconomy=R::catalog;const auto oldRules=R::generationRules;const auto oldPolicy=R::eligibility;const auto* oldItems=R::items;const auto* oldInventory=R::inventory;
    const auto oldPage=R::stockPage;const auto oldIndex=R::stockIndex.load();const auto oldId=TownVendor::stringId;const auto oldText=TownVendor::stringText;
    R::catalog=economy;R::generationRules=fixture.rules;R::eligibility={};for(const auto& [code,base]:fixture.rules.bases){(void)base;R::eligibility.codes[code]={false,true};}
    ItemService service{};service.createItem=T::CreateItem;service.getItemInfo=T::Get;service.getItemDetails=RolledDetails;service.destroyItem=T::Destroy;service.executeExistingItemTransaction=T::Move;
    InventoryService inventory{};inventory.forEachInventoryItem=T::Enumerate;R::items=&service;R::inventory=&inventory;R::stockPage=100;R::stockIndex=11;TownVendor::stringId=T::UiStringId;TownVendor::stringText=T::UiStringText;
    M::State state;state.nextId=2;M::Listing lot;lot.id=1;lot.name="Random Jewels";lot.bundleCount=40;lot.bundleItems.resize(39);
    std::vector<std::string> choices;for(const auto& e:economy.entries)if(e.junkJewel&&e.offerable)choices.push_back(e.id);
    for(unsigned i=0;i<40;++i)lot.bundleEntries.push_back(choices[i%choices.size()]);lot.entry=lot.bundleEntries.front();state.listings={lot};T::world.clear();
    std::vector<Items::ItemInfo> snapshot;R::PrepareOffer(55,state.listings[0],snapshot);auto& offer=state.listings[0];
    Check(T::world.size()==40&&std::any_of(T::world.begin(),T::world.end(),[](const auto& i){return i.quality==Items::Quality::Rare;}),"production prepares forty independently rolled magic/rare jewels as real single items");
    Check(rejectedRolls==2&&!badRolls,"useful rolls are discarded and rerolled before a random-jewel pack is offered");
    const auto exact=M::Serialize(state);{R::TemporaryStock temporary{55,state};Check(temporary.Clear()&&T::world.empty(),"all forty previews are reclaimed after browsing");}
    snapshot.clear();R::PrepareOffer(55,offer,snapshot);Check(M::Serialize(state)==exact,"reopening reconstructs every member's actual seeds and exact stats");
    auto extra=T::world.front();extra.prefixIds[0]=10;Check(!J::ExactAffixes(*J::Member(economy,offer,0),extra),"an unexpected premium affix cannot be sold in a junk pack");
    const auto directory=std::filesystem::temp_directory_path()/("curator-bulk-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));std::filesystem::create_directories(directory);
    const auto path=directory/"trade.market";offer.payment={{economy.currencies.front().code,1}};auto coin=T::Item(1,"r24",Items::ItemContainer::Inventory);coin.code=offer.payment[0].code;T::world.push_back(coin);snapshot=T::world;
    const auto committed=T::commits;T::failMoves=true;bool stopped=false;try{R::Buy(55,offer,snapshot,"Tester",state,path);}catch(...){stopped=true;}
    Check(stopped&&T::world.size()==41&&offer.status=="available"&&T::commits==committed,"failed forty-item purchase preserves the complete pack and payment");
    T::failMoves=false;R::Buy(55,offer,snapshot,"Tester",state,path);Check(offer.status=="purchased"&&T::commits==committed+1&&T::world.size()==40
        &&std::all_of(T::world.begin(),T::world.end(),[](const auto& i){return i.container==Items::ItemContainer::Inventory;}),"one atomic trade delivers all forty jewels and charges once");
    const auto tempParent=std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());Check(directory.parent_path()==tempParent,"fixture cleanup stays in its own temporary directory");std::filesystem::remove_all(directory);
    R::catalog=oldEconomy;R::generationRules=oldRules;R::eligibility=oldPolicy;R::items=oldItems;R::inventory=oldInventory;R::stockPage=oldPage;R::stockIndex=oldIndex;TownVendor::stringId=oldId;TownVendor::stringText=oldText;T::world.clear();
}
}
