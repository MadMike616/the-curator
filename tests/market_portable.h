#pragma once
#include "market_payment_cases.h"
#include "market_bulk_cases.h"
namespace PortableMarketTests {
inline void DistributionRegression(const TownVendor::Market::Catalog& data) {
    namespace M=TownVendor::Market;M::Catalog gems;gems.currencies=data.currencies;gems.suffixCount=data.suffixCount;
    for(unsigned grade=0;grade<5;++grade){M::Entry e;e.id="gem:"+std::to_string(grade);e.name=e.id;e.code=0x20307667+grade*256;e.kind="material";e.gem=e.bundleEligible=true;e.perfectGem=grade==4;e.bands={{.5,.05,.05}};gems.entries.push_back(e);}
    unsigned total=0,large=0,perfect=0;std::set<unsigned> counts;
    for(unsigned seed=1;seed<=500;++seed){M::State state;state.seed=seed;M::Settings settings;M::Advance(state,gems,settings,1000);
        unsigned big=0;for(const auto& listing:state.listings){++total;const auto* e=M::FindEntry(gems,listing.entry);perfect+=e->perfectGem;
            if(listing.bundleCount>=20){++large;++big;counts.insert(listing.bundleCount);}else Check(listing.bundleCount<=12,"other gem quantities remain ordinary single/small lots");}
        Check(big>2,"large gem stacks are no longer limited by the separate jewel/material bulk cap");}
    Check(large*100>total*68&&large*100<total*72&&counts==std::set<unsigned>{20,30,40},"roughly 70 percent of gem listings are 20/30/40 stacks");
    Check(perfect*100>total*68&&perfect*100<total*72,"roughly 70 percent of gem listings use the Perfect grade independently of quantity");
    M::Catalog mixed;mixed.currencies=data.currencies;mixed.suffixCount=data.suffixCount;
    for(unsigned group=0;group<3;++group){M::Entry e;e.id=std::to_string(group);e.name=e.id;e.code=1+group;e.kind=group==0?"base":"named";e.quality=group==0?2u:group==1?7u:6u;e.bands={{.5,1,1}};mixed.entries.push_back(e);}
    unsigned rare=0;total=0;
    for(unsigned seed=1;seed<=500;++seed){M::State state;state.seed=seed;M::Settings settings;M::Advance(state,mixed,settings,1000);for(const auto& listing:state.listings){++total;rare+=M::FindEntry(mixed,listing.entry)->quality==6;}}
    Check(rare*100>total*10&&rare*100<total*15,"the 10-percent Rare draw plus reserved Rare slot produces a modest, measurable increase");
}
inline void Run() {
    namespace M=TownVendor::Market;
    const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    std::vector<unsigned char> member;TownVendor::RecipeFile::Read(source/"presets/base.curator",&member);
    auto c=M::ParseCatalog(TownVendor::RecipeFile::Inflate(member));
    Check(c.entries.size()==9010&&c.currencies.size()==43,"native parser reads the complete public economy member");
    DistributionRegression(c);
    MarketPaymentTests::Run(c);
    MarketBulkTests::Run(c);
    std::mt19937_64 random(1234);unsigned converted=0,refused=0;
    for(auto& e:c.entries) {
        const auto price=M::Price(e,.5);Check(std::isfinite(price)&&price>0,"each researched midpoint is finite and positive");
        try {
            const auto payment=M::MakePayment(c,price,random,e.code);unsigned count=0;std::set<std::uint32_t> unique;
            for(const auto& p:payment){count+=p.quantity;Check(p.quantity>0&&M::FindCurrency(c,p.code)&&unique.insert(p.code).second,"generated denominations are positive, known and distinct");}
            Check(count<=60&&payment.size()<=3&&M::Value(c,payment)>0,"generated payment respects the public transaction limits");
            const auto text=M::PaymentText(c,payment);const auto parsed=M::ParsePayment(c,text);
            Check(std::abs(M::Value(c,parsed)-M::Value(c,payment))<1e-8,"every generated payment survives its displayed text roundtrip");++converted;
        }catch(const std::runtime_error&){++refused;}
        if(e.kind=="runeword")e.offerable=true; // Core scheduling fixture; native qualification is separate.
        if(e.kind=="rune")e.bundleEligible=true;
    }
    Check(converted>8000&&converted+refused==c.entries.size(),"all base-game prices are converted or explicitly refused without overflow");
    M::State state;state.seed=731;M::Settings settings;M::Advance(state,c,settings,100000);
    Check(state.listings.size()==settings.listings,"default scheduler creates the target offer count");
    Check(std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){return M::FindEntry(c,l.entry)->kind=="runeword";}),"qualified completed recipes participate in ordinary offer scheduling");
    Check(std::any_of(state.listings.begin(),state.listings.end(),[](const auto& l){return l.bundleCount>1;}),"eligible commodities produce at least one multi-item listing");
    auto saved=M::Serialize(state);auto restored=M::ParseState(saved,c);M::Advance(restored,c,settings,100001);
    Check(M::Serialize(restored)!=saved&&restored.listings.size()==state.listings.size(),"clock advances without rerolling unexpired stock");
    for(unsigned i=0;i<state.listings.size();++i)Check(state.listings[i].id==restored.listings[i].id&&state.listings[i].seed==restored.listings[i].seed,"opening again preserves each offer identity and seed");
    const auto entry=std::find_if(c.entries.begin(),c.entries.end(),[](const auto& e){return e.automaticQuote;});
    M::Listing sale;sale.id=state.nextId++;sale.player=true;sale.owner="Example";sale.entry=entry->id;sale.created=100000;sale.expires=200000;sale.status="active";sale.fair=1;sale.payment=M::ParsePayment(c,"1 El");sale.saleAt=100010;
    state.listings.push_back(sale);M::AdvanceSales(state,c,100020);Check(state.listings.back().status=="sold","elapsed offline time recognizes a scheduled player sale");
    state.listings.back().status="active";state.listings.back().saleAt=0;state.listings.back().expires=100025;M::AdvanceSales(state,c,100030);Check(state.listings.back().status=="expired","an unsold player listing becomes returnable at expiry");
}
}
