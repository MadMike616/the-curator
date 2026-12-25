#pragma once
namespace MarketPaymentTests {
inline void Run(const TownVendor::Market::Catalog& publicCatalog) {
    namespace M=TownVendor::Market;
    M::Catalog c;c.currencies={{33,"Zod",4},{30,"Ber",6},{24,"Ist",1},{23,"Mal",.5},{1,"El",.02},{2,"Key",.3}};
    M::Entry e;e.id="rune:zod";e.name="Zod Rune";e.kind="rune";e.code=33;e.quality=2;c.entries={e};
    Check(!M::SameItemChangeOnly(c,{{33,1}},33),"a rune cannot pay for itself");
    Check(!M::SameItemChangeOnly(c,{{30,1},{33,4}},33),"five Zod for four Zod plus Ber is rejected");
    Check(M::SameItemChangeOnly(c,{{30,3},{33,1}},33),"one Zod can fill the small remainder after three Ber");
    Check(!M::SameItemChangeOnly(c,{{30,1},{33,1}},33),"one matching item cannot be a large part of payment");
    Check(!M::SameItemChangeOnly(c,{{30,10},{33,2}},33),"matching change is limited to one item");
    Check(!M::SameItemChangeOnly(c,{{30,10},{33,1},{33,1}},33),"duplicate payment components cannot bypass the change limit");
    auto verify=[&](const M::Catalog& catalog,const std::vector<M::Payment>& payment,unsigned code){
        Check(!payment.empty()&&payment.front().code!=code,"generated main payment always uses a different item");
        unsigned matching=0,totalItems=0;double matchingValue=0,totalValue=0;
        for(const auto& part:payment){const auto* currency=M::FindCurrency(catalog,part.code);Check(currency&&part.quantity,"generated payment contains known positive denominations");
            totalItems+=part.quantity;totalValue+=currency->value*part.quantity;if(part.code==code){matching+=part.quantity;matchingValue+=currency->value*part.quantity;}}
        Check(totalItems<=60&&payment.size()<=3&&matching<=1&&matchingValue<=totalValue*.25+1e-10,"same-item change stays minor and within atomic payment limits");
        return matching;
    };
    std::mt19937_64 random(23191);unsigned change=0;
    for(unsigned i=0;i<500;++i){change+=verify(c,M::MakePayment(c,22,random,33),33);verify(c,M::VariedPayment(c,22,random,33),33);
        const auto singlePayment=M::MakePayment(c,4,random,33);verify(c,singlePayment,33);
        Check(std::none_of(singlePayment.begin(),singlePayment.end(),[](const auto& p){return p.code==33;}),"a single Zod offer asks for other currencies");}
    Check(change>0,"valid matching top-ups remain possible rather than being banned entirely");
    for(const auto& currency:publicCatalog.currencies)for(unsigned count:{1u,2u,5u,12u})for(unsigned i=0;i<4;++i)
        verify(publicCatalog,M::MakePayment(publicCatalog,currency.value*count,random,currency.code),currency.code);

    M::Listing bad;bad.id=1;bad.entry=e.id;bad.name=e.name;bad.created=100;bad.expires=500;bad.fair=20;bad.seller=1.1;
    bad.item={33,2,1,1,-1,1};bad.payment={{30,1},{33,4}};bad.bundleCount=5;
    for(unsigned i=2;i<=5;++i)bad.bundleItems.push_back({33,2,1,i,-1,1});
    auto valid=bad;valid.id=2;valid.payment={{30,3},{33,1}};
    auto playerSale=bad;playerSale.id=3;playerSale.player=true;playerSale.owner="Player";playerSale.bundleCount=1;playerSale.bundleItems.clear();playerSale.status="sold";playerSale.saleAt=120;
    auto purchased=bad;purchased.id=4;purchased.status="purchased";
    auto unprepared=bad;unprepared.id=5;unprepared.item={};unprepared.bundleCount=1;unprepared.bundleItems.clear();
    M::State state;state.seed=731;state.nextId=6;state.nextRefresh=999;state.lastTime=123;state.offerPolicy=7;state.listings={bad,valid,playerSale,purchased,unprepared};
    const auto identities=M::Parts(bad);M::RepairSelfPayments(state,c);
    Check(state.offerPolicy==8&&M::SameItemChangeOnly(c,state.listings[0].payment,33),"legacy circular pack prices are migrated once");
    Check(M::Parts(state.listings[0])==identities&&state.listings[0].created==100&&state.listings[0].expires==500&&state.listings[0].fair==20
        &&state.listings[0].seller==1.1&&state.nextId==6&&state.nextRefresh==999,"repricing preserves exact pack identities, values, clocks and stock cadence");
    Check(M::PaymentText(c,state.listings[1].payment)==M::PaymentText(c,valid.payment),"valid small top-ups are not rerolled");
    Check(M::PaymentText(c,state.listings[2].payment)==M::PaymentText(c,playerSale.payment)&&state.listings[2].status=="sold"&&state.listings[2].saleAt==120,
        "player-entered prices and pending payment collection remain untouched");
    Check(M::PaymentText(c,state.listings[3].payment)==M::PaymentText(c,purchased.payment)&&state.listings[3].status=="purchased","completed purchase history is not repriced");
    Check(M::SameItemChangeOnly(c,state.listings[4].payment,33),"unprepared offers use the catalog's sold-item code for migration");
    const auto saved=M::Serialize(state);M::RepairSelfPayments(state,c);Check(M::Serialize(state)==saved,"payment migration is idempotent");
    Check(M::ParseState(saved,c).offerPolicy==8,"new payment policy survives the existing ledger format");
    auto isolated=c;isolated.currencies.resize(1);bool refused=false;
    try{M::MakePayment(isolated,4,random,33);}catch(const M::PaymentUnavailable&){refused=true;}
    Check(refused,"a catalog with no alternative currency refuses a circular offer");
    state.offerPolicy=7;state.listings={bad,playerSale};state.listings[0].payment={{33,5}};M::RepairSelfPayments(state,isolated);
    Check(state.listings[0].status=="expired"&&M::Parts(state.listings[0])==identities&&state.listings[1].status=="sold"&&state.nextRefresh==0,
        "unpriceable generated offers withdraw without deleting stock identities or player escrow");
    const auto previous=TownVendor::MarketRuntime::catalog;TownVendor::MarketRuntime::catalog=isolated;refused=false;
    try{TownVendor::MarketRuntime::OfferPayment(4,random,33);}catch(const TownVendor::MarketRuntime::UnsupportedOffer&){refused=true;}
    TownVendor::MarketRuntime::catalog=previous;Check(refused,"unpriceable new stock follows the existing safe offer-withdrawal path");
}
}
