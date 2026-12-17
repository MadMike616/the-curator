#pragma once
namespace PortableMarketTests {
inline void Run() {
    namespace M=TownVendor::Market;
    const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    std::vector<unsigned char> member;TownVendor::RecipeFile::Read(source/"presets/base.curator",&member);
    auto c=M::ParseCatalog(TownVendor::RecipeFile::Inflate(member));
    Check(c.entries.size()==9010&&c.currencies.size()==43,"native parser reads the complete public economy member");
    std::mt19937_64 random(1234);unsigned converted=0,refused=0;
    for(auto& e:c.entries) {
        const auto price=M::Price(e,.5);Check(std::isfinite(price)&&price>0,"each researched midpoint is finite and positive");
        try {
            const auto payment=M::MakePayment(c,price,random);unsigned count=0;std::set<std::uint32_t> unique;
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
