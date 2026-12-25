#pragma once
#include "stock_config.h"
#include <cmath>
#include <map>
#include <sstream>
#include <random>
#include <iomanip>
#include <set>
#include <stdexcept>

namespace TownVendor::Market {
struct Band {double fraction{},low{},high{};};
struct Criterion {unsigned stat{},shift{};double low{},high{};};
struct Entry {
    std::string id,name,kind,icon,key;std::uint32_t code{};
    unsigned quality{2},level{99},sockets{};int record{-1},runeword{-1};bool ethereal{},offerable{true},automaticQuote{true},bundleEligible{};
    std::vector<unsigned> prefixes,suffixes;std::vector<Band> bands;std::vector<Criterion> criteria;
    bool gem{},perfectGem{}; // Resolved from active item type ancestry, not localized names.
    bool bundleOnly{},junkJewel{}; // Validated runtime templates; never parsed from arbitrary catalog flags.
    std::map<unsigned,std::pair<std::int64_t,std::int64_t>> junkRollBounds; // Minimum and worthless-roll cap, in raw stat units.
};
struct Currency {std::uint32_t code{};std::string name;double value{};};
struct Catalog {std::vector<Entry> entries;std::vector<Currency> currencies;unsigned suffixCount{};std::string digest;};
struct Settings {bool enabled{true};unsigned listings{40},refresh{600},minimumLife{1800},maximumLife{5400},saleLife{86400};};
inline std::string String(const toml::table& t,const char* key,std::string fallback={}) {return t[key].value<std::string>().value_or(fallback);}
inline std::int64_t Integer(const toml::table& t,const char* key,std::int64_t fallback=0) {return t[key].value<std::int64_t>().value_or(fallback);}
inline std::uint32_t Code(const toml::table& t,const char* key) {std::uint32_t code{};if(!PackItemCode(String(t,key),code))throw std::runtime_error("Invalid Market item code.");return code;}
inline std::string CodeText(std::uint32_t code) {std::string s;for(unsigned i=0;i<4;++i){const auto c=static_cast<char>(code>>(8*i));if(c!=' ')s+=c;}return s;}
inline const toml::array& Array(const toml::table& t,const char* key,unsigned maximum) {
    const auto* a=t[key].as_array();if(!a||a->size()>maximum)throw std::runtime_error("Invalid Market array.");return *a;
}
inline unsigned Bounded(const toml::table& t,const char* key,unsigned fallback,unsigned low,unsigned high) {
    const auto n=Integer(t,key,fallback);if(n<low||n>high)throw std::runtime_error(std::string("Invalid Market setting: ")+key);return static_cast<unsigned>(n);
}
inline Catalog ParseCatalog(std::string_view text) {
    const auto doc=toml::parse(text);Catalog result;result.digest=String(doc,"database_sha256");result.suffixCount=Bounded(doc,"suffix_count",0,1,10000);
    if(Integer(doc,"version")!=1)throw std::runtime_error("Unsupported Market catalog version.");
    for(const auto& n:Array(doc,"currencies",128)) {
        const auto* t=n.as_table();if(!t)throw std::runtime_error("Invalid Market currency.");
        Currency c{Code(*t,"code"),String(*t,"name"),(*t)["value"].value_or(0.0)};
        if(c.name.empty()||c.name.size()>100||!std::isfinite(c.value)||c.value<=0)throw std::runtime_error("Invalid Market currency value.");result.currencies.push_back(std::move(c));
    }
    std::set<std::string> ids;
    for(const auto& n:Array(doc,"entries",16384)) {
        const auto* t=n.as_table();if(!t)throw std::runtime_error("Invalid Market entry.");Entry e;
        e.id=String(*t,"id");e.name=String(*t,"name");e.kind=String(*t,"kind");e.icon=String(*t,"icon");e.key=String(*t,"record_key");e.code=Code(*t,"code");
        e.quality=Bounded(*t,"quality",2,2,7);e.level=Bounded(*t,"level",99,1,99);e.sockets=Bounded(*t,"sockets",0,0,6);e.record=static_cast<int>(Integer(*t,"record",-1));
        e.runeword=static_cast<int>(Integer(*t,"runeword",-1));e.ethereal=(*t)["ethereal"].value_or(false);e.offerable=(*t)["offerable"].value_or(true);
        if((*t)["automatic_quote"]&&!(*t)["automatic_quote"].is_boolean())throw std::runtime_error("Invalid Market automatic quote flag.");
        e.automaticQuote=(*t)["automatic_quote"].value_or(true);
        if(e.id.empty()||e.id.size()>256||e.name.empty()||e.name.size()>512||!ids.insert(e.id).second)throw std::runtime_error("Duplicate or invalid Market entry.");
        for(const auto* key:{"prefixes","suffixes"})for(const auto& v:Array(*t,key,3)){
            const auto id=v.value<std::int64_t>();if(!v.is_integer()||!id||*id<1||*id>65535)throw std::runtime_error("Invalid Market affix ID.");
            auto& target=std::string_view(key)=="prefixes"?e.prefixes:e.suffixes;
            if(std::find(target.begin(),target.end(),static_cast<unsigned>(*id))!=target.end())throw std::runtime_error("Duplicate Market affix ID.");target.push_back(static_cast<unsigned>(*id));
        }
        for(const auto& b:Array(*t,"bands",16)) {const auto* row=b.as_table();if(!row)throw std::runtime_error("Invalid Market price band.");
            Band band{(*row)["fraction"].value_or(.5),(*row)["low"].value_or(0.0),(*row)["high"].value_or(0.0)};
            if(!std::isfinite(band.low)||!std::isfinite(band.high)||band.low<=0||band.high<band.low||band.high>1e9)throw std::runtime_error("Invalid Market price bounds.");e.bands.push_back(band);
        }
        if(e.bands.empty())throw std::runtime_error("Market entry has no price.");
        for(const auto& v:Array(*t,"criteria",12)) {const auto* row=v.as_table();if(!row)throw std::runtime_error("Invalid Market criterion.");
            e.criteria.push_back({Bounded(*row,"stat",0,0,32767),Bounded(*row,"shift",0,0,16),(*row)["low"].value_or(0.0),(*row)["high"].value_or(0.0)});
        }
        result.entries.push_back(std::move(e));
    }
    if(result.currencies.empty()||result.entries.empty())throw std::runtime_error("Market catalog is empty.");return result;
}
inline Settings ParseSettings(std::string_view text) {
    const auto doc=toml::parse(text);Settings s;const auto* t=doc["market"].as_table();if(!t)return s;
    for(const auto& [key,v]:*t){(void)v;if(key!="enabled"&&key!="listings"&&key!="refresh_seconds"&&key!="minimum_lifetime_seconds"&&key!="maximum_lifetime_seconds"&&key!="sale_lifetime_seconds")throw std::runtime_error("Unknown Market setting.");}
    if((*t)["enabled"]&&!(*t)["enabled"].is_boolean())throw std::runtime_error("Market enabled must be boolean.");s.enabled=(*t)["enabled"].value_or(true);
    s.listings=Bounded(*t,"listings",40,8,80);s.refresh=Bounded(*t,"refresh_seconds",600,30,86400);
    s.minimumLife=Bounded(*t,"minimum_lifetime_seconds",1800,60,604800);s.maximumLife=Bounded(*t,"maximum_lifetime_seconds",5400,s.minimumLife,604800);
    s.saleLife=Bounded(*t,"sale_lifetime_seconds",86400,300,604800);return s;
}
struct Payment {std::uint32_t code{};unsigned quantity{};};
inline std::string Lower(std::string s) {for(auto& c:s)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');return s;}
inline std::string Trim(std::string s) {const auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return {};return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline const Currency* FindCurrency(const Catalog& c,std::uint32_t code) {for(const auto& v:c.currencies)if(v.code==code)return &v;return nullptr;}
inline double Value(const Catalog& c,const std::vector<Payment>& p) {double n=0;for(auto v:p){const auto* currency=FindCurrency(c,v.code);if(!currency)throw std::runtime_error("Unknown Market payment.");n+=v.quantity*currency->value;}return n;}
inline std::string PaymentText(const Catalog& c,const std::vector<Payment>& price) {
    std::string out;for(const auto& p:price){const auto* currency=FindCurrency(c,p.code);if(!currency)throw std::runtime_error("Unknown Market payment.");if(!out.empty())out+=" + ";out+=std::to_string(p.quantity)+" "+currency->name;}return out;
}
inline std::vector<Payment> ParsePayment(const Catalog& c,const std::string& text) {
    if(text.size()>256)throw std::runtime_error("Payment is too long.");std::map<std::uint32_t,unsigned> combined;std::istringstream input(text);std::string part;
    while(std::getline(input,part,'+')) {part=Trim(part);std::istringstream token(part);unsigned quantity=0;std::string name;
        if(!(token>>quantity)||quantity<1||quantity>60)throw std::runtime_error("Use a quantity and currency, for example 2 Ist + 5 Perfect Amethyst.");
        std::getline(token,name);name=Lower(Trim(name));const Currency* found=nullptr;
        for(const auto& currency:c.currencies)if(name==Lower(currency.name)||name==Lower(CodeText(currency.code))||name==Lower(currency.name+" Rune")){found=&currency;break;}
        if(!found)throw std::runtime_error("Unknown payment currency. Use rune names, perfect gem names or keys.");combined[found->code]+=quantity;
    }
    std::vector<Payment> out;unsigned count=0;for(auto [code,q]:combined){out.push_back({code,q});count+=q;}
    if(out.empty()||out.size()>3||count>60)throw std::runtime_error("A payment may contain up to three currencies and 60 items.");return out;
}
inline double UnitRandom(std::mt19937_64& random) {return std::generate_canonical<double,53>(random);}
struct PaymentUnavailable:std::runtime_error {using std::runtime_error::runtime_error;};
inline bool SameItemChangeOnly(const Catalog& c,const std::vector<Payment>& payment,std::uint32_t offeredCode) {
    if(!offeredCode)return true;
    unsigned matching=0;for(const auto& p:payment)if(p.code==offeredCode)matching+=p.quantity;
    if(!matching)return true;
    const auto* currency=FindCurrency(c,offeredCode);
    // One matching item may make change, but other currencies must cover at
    // least three quarters of the actual payment. Never trade a pack for itself.
    return matching==1&&payment.size()>1&&currency&&currency->value*4<=Value(c,payment)+1e-10;
}
inline std::vector<Payment> VariedPayment(const Catalog& c,double value,std::mt19937_64& rng,std::uint32_t offeredCode=0,unsigned maxItems=60) {
    if(!maxItems||maxItems>60)throw PaymentUnavailable("Invalid payment item budget.");
    value=std::max(value,.005);std::vector<const Currency*> options;
    for(const auto& v:c.currencies)if(v.code!=offeredCode&&v.value<=value*1.5&&value/v.value<=std::min(40u,maxItems))options.push_back(&v);
    if(options.empty()) {
        const Currency* largest=nullptr;const Currency* nearest=nullptr;
        for(const auto& v:c.currencies)if(v.code!=offeredCode){if(!largest||v.value>largest->value)largest=&v;
            if(!nearest||std::abs(v.value-value)<std::abs(nearest->value-value))nearest=&v;}
        if(!largest)throw PaymentUnavailable("No alternative payment currency is available for this item.");
        if(value>largest->value*maxItems)throw PaymentUnavailable("This item's value exceeds its alternative payment item budget.");
        return {{nearest->code,static_cast<unsigned>(std::clamp(std::floor(value/nearest->value+.5),1.0,static_cast<double>(maxItems)))}};
    }
    const auto* a=options[static_cast<std::size_t>(rng()%options.size())];auto quantity=static_cast<unsigned>(std::clamp(std::floor(value/a->value+.5),1.0,static_cast<double>(std::min(40u,maxItems))));
    std::vector<Payment> result{{a->code,quantity}};
    if(quantity>1&&UnitRandom(rng)<.3) {
        const auto reduced=quantity-1;const auto remaining=std::max(0.0,value-reduced*a->value);std::vector<const Currency*> others;
        for(const auto& v:c.currencies)if(v.code!=a->code&&remaining/v.value>=.6&&remaining/v.value<=std::min(12u,maxItems-reduced)){
            const auto count=static_cast<unsigned>(std::max(1.0,std::floor(remaining/v.value+.5)));
            if(v.code!=offeredCode||SameItemChangeOnly(c,{{a->code,reduced},{v.code,count}},offeredCode))others.push_back(&v);}
        if(!others.empty()){const auto* b=others[static_cast<std::size_t>(rng()%others.size())];result[0].quantity=reduced;result.push_back({b->code,static_cast<unsigned>(std::max(1.0,std::floor(remaining/b->value+.5)))});}
    }
    return result;
}
inline std::vector<Payment> MakePayment(const Catalog& c,double value,std::mt19937_64& rng,std::uint32_t offeredCode=0,unsigned maxItems=60) {
    if(!maxItems||maxItems>60)throw PaymentUnavailable("Invalid payment item budget.");
    // Keep occasional bulk requests, while most sellers prefer a compact price.
    if(rng()%100<12)return VariedPayment(c,value,rng,offeredCode,maxItems);
    value=std::max(value,.005);
    struct Choice {double score;std::vector<Payment> payment;};std::vector<Choice> choices;
    auto consider=[&](std::vector<Payment> payment){if(!SameItemChangeOnly(c,payment,offeredCode))return;unsigned count=0;for(auto p:payment)count+=p.quantity;if(count>maxItems)return;
        const auto error=std::abs(std::log(Value(c,payment)/value));
        if(error<=std::log(1.25))choices.push_back({error+count*.012+(static_cast<double>(payment.size())-1)*.07,std::move(payment)});
    };
    for(const auto& a:c.currencies)if(a.code!=offeredCode){const auto n=static_cast<unsigned>(std::clamp(std::floor(value/a.value+.5),1.0,8.0));consider({{a.code,n}});
        for(unsigned q=1;q<=4;++q){const auto remaining=value-a.value*q;if(remaining<=0)break;
            for(const auto& b:c.currencies)if(b.code!=a.code){const auto m=static_cast<unsigned>(std::clamp(std::floor(remaining/b.value+.5),1.0,static_cast<double>(8-q)));consider({{a.code,q},{b.code,m}});}}
    }
    if(choices.empty())return VariedPayment(c,value,rng,offeredCode,maxItems);
    std::sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){return a.score<b.score;});
    const auto cutoff=choices.front().score+.025;std::size_t count=0;while(count<choices.size()&&choices[count].score<=cutoff)++count;
    return choices[static_cast<std::size_t>(rng()%count)].payment;
}
inline double Price(const Entry& e,double fraction) {
    const Band* chosen=&e.bands.front();double distance=2;
    for(const auto& b:e.bands)if(std::abs(b.fraction-fraction)<distance){chosen=&b;distance=std::abs(b.fraction-fraction);}
    return std::sqrt(chosen->low*chosen->high);
}
inline double SuggestedPrice(const Entry& e,double fraction) {return e.automaticQuote?Price(e,fraction):0;}
struct Fingerprint {
    std::uint32_t code{},quality{},generation{},seed{};int record{-1};unsigned quantity{1};
    bool operator==(const Fingerprint&)const=default;
};
struct CompletedPlan {
    std::uint32_t code{},quality{2},level{99},flags{},sockets{},generation{},seed{};
    std::string proof;
    unsigned staffmods{};
    std::vector<std::array<std::uint32_t,2>> runeSeeds;
};
struct Listing {
    std::uint64_t id{};std::string entry,status{"available"},owner,name,condition;std::uint32_t generation{},seed{};
    std::int64_t created{},expires{},saleAt{};double seller{1},fair{};std::vector<Payment> payment;Fingerprint item;
    bool player{},saleNotified{};CompletedPlan completed;
    unsigned itemFlags{UINT32_MAX}; // Absent in legacy ledgers; verify before a hidden-roll sale.
    unsigned bundleCount{1};std::vector<Fingerprint> bundleItems;
    std::vector<std::string> bundleEntries; // Random Jewels: exact per-member template, including the first.
    std::string historyIcon;char historyColor{};int historyGraphic{-1}; // Receipt artwork retained before collection.
    bool bundleUnit{}; // Transient unit creation hint; never a persisted item property.
};
inline std::vector<Fingerprint> Parts(const Listing& l){auto result=l.bundleItems;result.insert(result.begin(),l.item);return result;}
inline bool Owns(const Listing& l,const Fingerprint& f){return l.item==f||std::find(l.bundleItems.begin(),l.bundleItems.end(),f)!=l.bundleItems.end();}
inline std::string ListingName(const Listing& l){return l.bundleCount>1?std::to_string(l.bundleCount)+" \xc3\x97 "+l.name:l.name;}
#include "market_activity_types.h"
struct State {std::uint64_t seed{},nextId{1};std::int64_t lastTime{},nextRefresh{};std::vector<Listing> listings;unsigned offerPolicy{};
    unsigned historyPolicy{1};std::vector<SavedSearch> watches;std::vector<TradeRecord> history;std::vector<BuyingRequest> requests;};
inline constexpr unsigned CurrentOfferPolicy=12,MaxBundleCount=40;
inline bool RandomJewels(const Listing& l){return !l.bundleEntries.empty();}
inline const Entry* FindEntry(const Catalog& c,std::string_view id) {for(const auto& e:c.entries)if(e.id==id)return &e;return nullptr;}
inline std::string Quote(std::string_view value);
#include "market_activity.h"
#include "market_compaction.h"
inline void RepairSelfPayments(State& state,const Catalog& economy) {
    if(state.offerPolicy>=8)return;
    for(auto& listing:state.listings)if(!listing.player&&listing.status=="available"&&!listing.payment.empty()) {
        const auto* entry=FindEntry(economy,listing.entry);const auto code=listing.item.code?listing.item.code:entry?entry->code:0;
        if(SameItemChangeOnly(economy,listing.payment,code))continue;
        std::mt19937_64 random(state.seed^listing.id);
        try {listing.payment=MakePayment(economy,Value(economy,listing.payment),random,code,std::min(60u,64u-listing.bundleCount));}
        catch(const PaymentUnavailable&){listing.status="expired";state.nextRefresh=0;}
    }
    state.offerPolicy=8;
}
inline void RetireUnsupported(State& s,Catalog& c,std::string_view id) {
    // Keep valuation and all player escrow/history. Withdraw only generated
    // stock for this exact rejected template and exclude it from this session.
    for(auto& e:c.entries)if(e.id==id)e.offerable=false;
    for(auto& l:s.listings)if(!l.player&&l.status=="available"&&(l.entry==id||std::find(l.bundleEntries.begin(),l.bundleEntries.end(),id)!=l.bundleEntries.end()))l.status="expired";
    s.nextRefresh=0;
}
inline void AdvanceSales(State& s,const Catalog& c,std::int64_t now) {
    now=std::max(now,s.lastTime);s.lastTime=now;
    for(auto& l:s.listings)if(l.player&&l.status=="active") {
        const auto* entry=FindEntry(c,l.entry);
        if(!entry||!entry->automaticQuote||l.fair<=0||Value(c,l.payment)>l.fair*3)l.saleAt=0;
        if(l.saleAt&&l.saleAt<=now&&l.saleAt<=l.expires){l.status="sold";}else if(l.expires<=now)l.status="expired";
    }
}
inline unsigned GemQuantity(std::mt19937_64& random) {
    static constexpr unsigned large[]{20,30,40},other[]{1,2,3,5,8,10,12};
    return random()%100<70?large[random()%3]:other[random()%7];
}
inline void Advance(State& s,const Catalog& c,const Settings& settings,std::int64_t now) {
    AdvanceSales(s,c,now);now=s.lastTime;RetireRequests(s);
    if(s.nextRefresh>now)return;
    ExpireOffers(s,now);
    std::erase_if(s.listings,[](const auto& l){return !l.player&&l.status=="expired"&&l.owner.empty()&&!l.item.code&&std::none_of(l.bundleItems.begin(),l.bundleItems.end(),[](const auto& f){return f.code!=0;});});
    unsigned active=0,completed=0,bundles=0,jewelPacks=0,largePacks=0,rareOffers=0;for(const auto& l:s.listings)if(!l.player&&l.status=="available"){++active;if(l.bundleCount>1)++bundles;if(RandomJewels(l))++jewelPacks;const auto* e=FindEntry(c,l.entry);if(l.bundleCount>=20&&(!e||!e->gem))++largePacks;if(e&&e->kind=="runeword")++completed;if(e&&e->quality==6&&l.bundleCount==1)++rareOffers;}
    std::array<std::vector<const Entry*>,7> pools;
    for(const auto& e:c.entries)if(e.offerable&&!e.bundleOnly) {unsigned group=e.kind=="runeword"?5:e.kind=="base"?0:e.quality==7?1:e.quality==5?2:e.quality==4?3:e.quality==6?6:4;pools[group].push_back(&e);}
    std::mt19937_64 rng(s.seed^s.nextId^static_cast<std::uint64_t>(s.nextRefresh));
    std::vector<const Entry*> commodities;for(const auto& e:c.entries)if(e.offerable&&e.bundleEligible)commodities.push_back(&e);
    std::array<std::vector<const Entry*>,2> gemGrades;
    for(const auto& e:c.entries)if(e.offerable&&e.gem&&!e.bundleOnly)gemGrades[e.perfectGem?0:1].push_back(&e);
    std::array<std::vector<const Entry*>,2> jewels;for(const auto& e:c.entries)if(e.offerable&&e.junkJewel)jewels[e.quality==6?1:0].push_back(&e);
    const bool jewelsReady=!jewels[0].empty()&&!jewels[1].empty();
    const unsigned needed=static_cast<unsigned>(!completed&&!pools[5].empty())+static_cast<unsigned>(!bundles&&!commodities.empty())+static_cast<unsigned>(!jewelPacks&&jewelsReady)+static_cast<unsigned>(!rareOffers&&!pools[6].empty());
    for(auto& l:s.listings)if(active+needed>settings.listings&&!l.player&&l.status=="available"&&l.bundleCount==1){const auto* e=FindEntry(c,l.entry);if(e&&e->kind!="runeword"&&e->quality!=6){l.status="expired";--active;}}
    const auto oldCount=s.listings.size();
    while(active<settings.listings&&s.listings.size()<StockRecordBudget) {
        auto roll=rng()%100;unsigned group=roll<30?0:roll<60?1:roll<75?2:roll<85?3:roll<95?6:4;
        const bool firstCompleted=!completed&&!pools[5].empty();
        if(firstCompleted||(!pools[5].empty()&&rng()%100<8))group=5;
        if(pools[group].empty()){group=0;while(group<pools.size()&&pools[group].empty())++group;if(group==pools.size())throw std::runtime_error("No Market offers are supported.");}
        const auto* e=pools[group][static_cast<std::size_t>(rng()%pools[group].size())];const bool firstBundle=!firstCompleted&&!bundles&&!commodities.empty();
        if(firstBundle)e=commodities[rng()%commodities.size()];
        const bool randomJewels=!firstCompleted&&!firstBundle&&jewelsReady&&(!jewelPacks||rng()%100<3);
        if(randomJewels){const auto& choices=jewels[rng()%100<70?0:1];e=choices[rng()%choices.size()];}
        if(!firstCompleted&&!firstBundle&&!randomJewels&&!rareOffers&&!pools[6].empty())e=pools[6][rng()%pools[6].size()];
        if(e->gem){auto grade=rng()%100<70?0u:1u;if(gemGrades[grade].empty())grade=1-grade;
            if(!gemGrades[grade].empty())e=gemGrades[grade][rng()%gemGrades[grade].size()];}
        if(e->kind=="runeword")++completed;if(e->quality==6&&!randomJewels)++rareOffers;
        Listing l;l.id=s.nextId++;l.entry=e->id;l.name=e->name;
        l.generation=static_cast<std::uint32_t>(rng());l.seed=static_cast<std::uint32_t>(rng());l.created=now;
        l.expires=now+settings.minimumLife+static_cast<std::int64_t>(rng()%(settings.maximumLife-settings.minimumLife+1));
        l.seller=.72+UnitRandom(rng)*.7;if(rng()%30==0)l.seller=.4+UnitRandom(rng)*1.6;
        if(e->gem&&e->bundleEligible){l.bundleCount=GemQuantity(rng);if(l.bundleCount>1){l.bundleItems.resize(l.bundleCount-1);++bundles;}}
        else if(randomJewels||(e->bundleEligible&&(firstBundle||rng()%100<70))){static constexpr unsigned counts[]{2,3,5,8,10,12};
            l.bundleCount=randomJewels?counts[2+rng()%4]:counts[rng()%6];
            if((randomJewels||Price(*e,.5)<=.1)&&largePacks<2&&rng()%100<25){static constexpr unsigned large[]{20,30,40};l.bundleCount=large[rng()%3];++largePacks;}
            l.bundleItems.resize(l.bundleCount-1);++bundles;
            if(randomJewels){++jewelPacks;l.name="Random Jewels";l.bundleEntries.push_back(e->id);
                for(unsigned i=1;i<l.bundleCount;++i){const auto& choices=jewels[rng()%100<70?0:1];l.bundleEntries.push_back(choices[rng()%choices.size()]->id);}}
        }
        s.listings.push_back(std::move(l));++active;
    }
    // Only unpublished new offers may be removed to leave journal byte headroom.
    while(s.listings.size()>oldCount&&Serialize(s).size()>StockByteBudget)s.listings.pop_back();
    s.nextRefresh=now+settings.refresh;
}
inline void ScheduleSale(Listing& l,const Catalog& c,const Settings& settings,std::int64_t now,std::mt19937_64& rng) {
    l.created=now;l.expires=now+settings.saleLife;l.status="active";
    const auto* entry=FindEntry(c,l.entry);
    if(!entry||!entry->automaticQuote||l.fair<=0||Value(c,l.payment)>l.fair*3){l.saleAt=0;return;}
    const auto ratio=Value(c,l.payment)/l.fair;const auto chance=ratio<.75?.98:ratio<1.25?.8:ratio<1.8?.4:.12;
    const auto minutes=ratio<.75?2.0:ratio<1.25?15.0:ratio<1.8?60.0:180.0;
    l.saleAt=UnitRandom(rng)<chance?now+static_cast<std::int64_t>(60*minutes*(.3+UnitRandom(rng)*3)):0;
}
inline std::string Quote(std::string_view value) {
    std::ostringstream s;s<<'"';for(unsigned char c:value){if(c=='"'||c=='\\')s<<'\\'<<c;else if(c=='\n')s<<"\\n";else if(c=='\r')s<<"\\r";else if(c=='\t')s<<"\\t";else if(c<32)s<<' ';else s<<c;}s<<'"';return s.str();
}
inline std::string Serialize(const State& s) {
    std::ostringstream o;o<<std::setprecision(17)<<"version = 1\noffer_policy = "<<s.offerPolicy<<"\nhistory_policy = "<<s.historyPolicy<<"\nseed = "<<Quote(std::to_string(s.seed))<<"\nnext_id = "<<s.nextId<<"\nlast_time = "<<s.lastTime<<"\nnext_refresh = "<<s.nextRefresh<<'\n';
    for(const auto& l:s.listings) {
        o<<"\n[[listings]]\nid = "<<l.id<<"\nentry = "<<Quote(l.entry)<<"\nstatus = "<<Quote(l.status)<<"\nowner = "<<Quote(l.owner)<<"\nname = "<<Quote(l.name)<<"\ncondition = "<<Quote(l.condition)
         <<"\ngeneration = "<<l.generation<<"\nseed = "<<l.seed<<"\ncreated = "<<l.created<<"\nexpires = "<<l.expires<<"\nsale_at = "<<l.saleAt<<"\nseller = "<<l.seller<<"\nfair = "<<l.fair<<"\nplayer = "<<(l.player?"true":"false")
         <<"\nitem = ["<<l.item.code<<','<<l.item.quality<<','<<l.item.generation<<','<<l.item.seed<<','<<l.item.record<<','<<l.item.quantity<<"]\npayment = [";
        bool first=true;for(const auto& p:l.payment){if(!first)o<<',';first=false;o<<'['<<p.code<<','<<p.quantity<<']';}o<<"]\n";
        if(l.saleNotified)o<<"sale_notified = true\n";
        if(!l.historyIcon.empty())o<<"history_icon = "<<Quote(l.historyIcon)<<'\n';if(l.historyColor)o<<"history_color = "<<Quote(std::string(1,l.historyColor))<<'\n';if(l.historyGraphic>=0)o<<"history_graphic = "<<l.historyGraphic<<'\n';
        if(l.bundleCount>1){o<<"bundle_count = "<<l.bundleCount<<"\nbundle_items = [";bool separator=false;for(const auto& f:l.bundleItems){if(separator)o<<',';separator=true;o<<'['<<f.code<<','<<f.quality<<','<<f.generation<<','<<f.seed<<','<<f.record<<','<<f.quantity<<']';}o<<"]\n";}
        if(RandomJewels(l)){o<<"bundle_entries = [";bool firstEntry=true;for(const auto& id:l.bundleEntries){if(!firstEntry)o<<',';firstEntry=false;o<<Quote(id);}o<<"]\n";}
        if(l.itemFlags!=UINT32_MAX)o<<"item_flags = "<<l.itemFlags<<'\n';
        if(l.completed.code){o<<"completed = ["<<l.completed.code<<','<<l.completed.quality<<','<<l.completed.level<<','<<l.completed.flags<<','<<l.completed.sockets<<','<<l.completed.generation<<','<<l.completed.seed<<"]\ncompleted_proof = "<<Quote(l.completed.proof)<<"\ncompleted_staffmods = "<<l.completed.staffmods<<"\ncompleted_runes = [";
            bool firstSeed=true;for(const auto& seed:l.completed.runeSeeds){if(!firstSeed)o<<',';firstSeed=false;o<<seed[0]<<','<<seed[1];}o<<"]\n";}
    }
    SerializeActivity(o,s);return o.str();
}
inline State ParseState(std::string_view text,const Catalog& c) {
    if(text.size()>MaxStateBytes)throw std::runtime_error("Market state is too large.");const auto doc=toml::parse(text);State s;
    if(Integer(doc,"version")!=1)throw std::runtime_error("Unsupported Market state version.");
    s.offerPolicy=Bounded(doc,"offer_policy",0,0,CurrentOfferPolicy);s.historyPolicy=Bounded(doc,"history_policy",0,0,1);
    s.seed=std::stoull(String(doc,"seed"));s.nextId=static_cast<std::uint64_t>(Integer(doc,"next_id",1));s.lastTime=Integer(doc,"last_time");s.nextRefresh=Integer(doc,"next_refresh");
    if(s.lastTime<0||s.nextRefresh<0||!s.nextId||s.nextId>1000000000)throw std::runtime_error("Invalid Market clock or sequence.");
    if(!doc["listings"]){ParseActivity(doc,s,c);return s;}std::set<std::uint64_t> ids;
    for(const auto& n:Array(doc,"listings",MaxListingRecords)) {
        const auto* t=n.as_table();if(!t)throw std::runtime_error("Invalid Market listing.");Listing l;l.id=static_cast<std::uint64_t>(Integer(*t,"id"));
        l.entry=String(*t,"entry");l.status=String(*t,"status");l.owner=String(*t,"owner");l.name=String(*t,"name");l.condition=String(*t,"condition");l.player=(*t)["player"].value_or(false);
        if((*t)["sale_notified"]&&!(*t)["sale_notified"].is_boolean())throw std::runtime_error("Invalid Market sale notification flag.");
        ReadArtwork(*t,l.historyIcon,l.historyColor,l.historyGraphic,"history_icon","history_color","history_graphic");
        l.saleNotified=(*t)["sale_notified"].value_or(false);if(l.saleNotified&&!l.player)throw std::runtime_error("NPC offers cannot have sale notifications.");
        if((*t)["item_flags"]){if(!(*t)["item_flags"].is_integer())throw std::runtime_error("Invalid Market item state.");l.itemFlags=Bounded(*t,"item_flags",0,0,3);}
        if((*t)["bundle_count"]&&!(*t)["bundle_count"].is_integer())throw std::runtime_error("Invalid Market bundle count.");l.bundleCount=Bounded(*t,"bundle_count",1,1,MaxBundleCount);
        if((*t)["bundle_entries"]){for(const auto& id:Array(*t,"bundle_entries",MaxBundleCount)){const auto key=id.value<std::string>();
            if(!key||key->empty()||key->size()>256)throw std::runtime_error("Invalid jewel member template.");l.bundleEntries.push_back(*key);}
            if(l.player||l.bundleCount<2||l.bundleEntries.size()!=l.bundleCount||l.entry!=l.bundleEntries.front())throw std::runtime_error("Invalid random jewel pack.");
            for(const auto& id:l.bundleEntries){const auto* e=FindEntry(c,id);if(!e||!e->junkJewel||(e->quality!=4&&e->quality!=6))throw std::runtime_error("Unqualified random jewel member.");}}
        l.generation=static_cast<std::uint32_t>(Integer(*t,"generation"));l.seed=static_cast<std::uint32_t>(Integer(*t,"seed"));l.created=Integer(*t,"created");l.expires=Integer(*t,"expires");l.saleAt=Integer(*t,"sale_at");l.seller=(*t)["seller"].value_or(1.0);l.fair=(*t)["fair"].value_or(0.0);
        if(!l.id||l.id>=s.nextId||!ids.insert(l.id).second||l.owner.size()>64||l.name.size()>512||l.condition.size()>512||!std::isfinite(l.fair)||l.fair<0||l.fair>1e9||!std::isfinite(l.seller)||l.seller<=0||l.seller>10)throw std::runtime_error("Invalid Market listing identity or value.");
        if(!l.player&&!FindEntry(c,l.entry))throw std::runtime_error("Market catalog changed; retained listings need migration.");
        const std::set<std::string> statuses{"available","reserved","purchased","listing","active","sold","expired","claiming","claimed","cancelled"};
        if(!statuses.contains(l.status)||l.created<0||l.expires<l.created||l.saleAt<0)throw std::runtime_error("Invalid Market listing state.");
        const auto& f=Array(*t,"item",6);if(f.size()!=6)throw std::runtime_error("Invalid Market item fingerprint.");
        l.item={f[0].value_or(0u),f[1].value_or(0u),f[2].value_or(0u),f[3].value_or(0u),f[4].value_or(-1),f[5].value_or(1u)};
        if(l.bundleCount>1){const auto* e=FindEntry(c,l.entry);if(l.player||!e||(!RandomJewels(l)&&(e->quality!=2||(e->kind!="rune"&&e->kind!="material"))))throw std::runtime_error("Invalid Market bundle definition.");
            for(unsigned j=0;j<6;++j)if(!f[j].is_integer())throw std::runtime_error("Invalid bundle root fingerprint.");
            const auto& parts=Array(*t,"bundle_items",MaxBundleCount-1);if(parts.size()!=l.bundleCount-1)throw std::runtime_error("Incomplete Market bundle identity.");
            std::vector<Fingerprint> seen{l.item};
            for(const auto& part:parts){const auto* a=part.as_array();if(!a||a->size()!=6)throw std::runtime_error("Invalid Market bundle item.");std::array<std::int64_t,6> v{};
                for(unsigned j=0;j<6;++j){const auto value=(*a)[j].value<std::int64_t>();if(!(*a)[j].is_integer()||!value||*value<(j==4?-1:0)||*value>(j==4?INT32_MAX:static_cast<std::int64_t>(UINT32_MAX)))throw std::runtime_error("Invalid bundle fingerprint.");v[j]=*value;}
                Fingerprint p{static_cast<unsigned>(v[0]),static_cast<unsigned>(v[1]),static_cast<unsigned>(v[2]),static_cast<unsigned>(v[3]),static_cast<int>(v[4]),static_cast<unsigned>(v[5])};
                const auto* member=RandomJewels(l)?FindEntry(c,l.bundleEntries[seen.size()]):e;
                if(p.code&&(p.code!=member->code||p.quality!=member->quality||p.record!=-1||p.quantity!=1||std::find(seen.begin(),seen.end(),p)!=seen.end()))throw std::runtime_error("Invalid or duplicated bundle unit.");
                if(l.status!="expired"&&static_cast<bool>(l.item.code)!=static_cast<bool>(p.code))throw std::runtime_error("Market bundle has a partial identity.");seen.push_back(p);l.bundleItems.push_back(p);
            }
            if(l.item.code&&(l.item.code!=e->code||l.item.quality!=e->quality||l.item.record!=-1||l.item.quantity!=1))throw std::runtime_error("Invalid bundle root.");
        }else if((*t)["bundle_items"])throw std::runtime_error("Unexpected Market bundle items.");
        if((*t)["completed"]){const auto& a=Array(*t,"completed",7);if(a.size()!=7||l.player)throw std::runtime_error("Invalid completed offer plan.");
            l.completed={a[0].value_or(0u),a[1].value_or(0u),a[2].value_or(0u),a[3].value_or(UINT32_MAX),a[4].value_or(0u),a[5].value_or(0u),a[6].value_or(0u),String(*t,"completed_proof")};
            l.completed.staffmods=Bounded(*t,"completed_staffmods",0,0,3);
            if((*t)["completed_runes"]){const auto& seeds=Array(*t,"completed_runes",12);if(seeds.size()%2||(!seeds.empty()&&seeds.size()!=2*l.completed.sockets))throw std::runtime_error("Invalid completed rune seeds.");
                for(std::size_t i=0;i<seeds.size();i+=2){std::array<std::uint32_t,2> pair{};for(unsigned part=0;part<2;++part){const auto value=seeds[i+part].value<std::int64_t>();if(!seeds[i+part].is_integer()||!value||*value<0||static_cast<std::uint64_t>(*value)>UINT32_MAX)throw std::runtime_error("Invalid completed rune seed.");pair[part]=static_cast<std::uint32_t>(*value);}l.completed.runeSeeds.push_back(pair);}}
            const auto* entry=FindEntry(c,l.entry);if(!entry||entry->kind!="runeword"||!l.completed.code||(l.completed.quality!=2&&l.completed.quality!=3)||!l.completed.level||l.completed.level>99||(l.completed.flags&~3u)||l.completed.sockets<2||l.completed.sockets>6
                ||(!l.completed.proof.empty()&&(l.completed.proof.size()!=64||!std::all_of(l.completed.proof.begin(),l.completed.proof.end(),[](char x){return (x>='0'&&x<='9')||(x>='a'&&x<='f');})))||(l.item.code&&l.item.code!=l.completed.code))throw std::runtime_error("Invalid completed offer identity.");}
        unsigned total=0;for(const auto& p:Array(*t,"payment",3)){const auto* a=p.as_array();if(!a||a->size()!=2)throw std::runtime_error("Invalid Market payment.");Payment v{(*a)[0].value_or(0u),(*a)[1].value_or(0u)};if(!FindCurrency(c,v.code)||!v.quantity||v.quantity>60)throw std::runtime_error("Invalid Market payment.");total+=v.quantity;l.payment.push_back(v);}
        if(total>60)throw std::runtime_error("Market payment exceeds the transaction limit.");s.listings.push_back(std::move(l));
    }
    ParseActivity(doc,s,c);return s;
}
}
