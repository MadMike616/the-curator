#pragma once
// Synthetic active-table, SDK and scheduling regressions. MIT, MadMike.
inline void SuperiorParserRegression() {
    using namespace TownVendor;
    const auto root=std::filesystem::temp_directory_path()/("curator-superior-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    const auto excel=root/"data/global/excel";std::filesystem::create_directories(excel);
    const auto write=[&](const char* name,const char* text){std::ofstream f(excel/name,std::ios::binary);f<<text;};
    write("itemstatcost.txt","Stat\tID\tValShift\nitem_mindamage_percent\t17\t0\nitem_maxdamage_percent\t18\t0\nitem_maxdurability_percent\t75\t0\n");
    write("properties.txt","code\tfunc1\tstat1\ndmg%\t7\t\ndur%\t13\titem_maxdurability_percent\n");
    write("qualityitems.txt","mod1code\tmod1min\tmod1max\tmod2code\tmod2min\tmod2max\tweapon\ndmg%\t5\t15\t\t\t\t1\ndur%\t10\t15\t\t\t\t1\ndmg%\t5\t15\tdur%\t10\t15\t1\n");
    write("itemtypes.txt","Code\tStaffMods\naxe\t0\nwand\tnec\n");
    write("weapons.txt","code\tgemapplytype\tnormcode\tlevel\tCharsiMax\tFaraMin\tCharsiMagicMax\tauto prefix\n7ba\t0\tbax\t59\t0\t0\t0\t0\nhax\t0\thax\t3\t1\t0\t1\t0\naxe\t0\taxe\t20\t0\t1\t0\t0\n9ha\t0\thax\t20\t1\t0\t0\t0\nhgh\t0\thgh\t21\t1\t0\t0\t0\nnvs\t0\tnvs\t3\t0\t0\t0\t0\nmgo\t0\tmgo\t3\t0\t0\t1\t0\nwnd\t0\twnd\t2\t1\t0\t0\t0\naut\t0\taut\t2\t1\t0\t0\t1\n");
    write("armor.txt","code\tnormcode\tlevel\tGheedMax\ncap\tcap\t1\t1\n");
    write("misc.txt","code\tnormcode\tlevel\tCharsiMax\ngpv\tgpv\t1\t1\n");write("gems.txt","code\n");
    for(const auto* name:{"uniqueitems.txt","setitems.txt"})write(name,"index\n");
    for(const auto* name:{"magicprefix.txt","magicsuffix.txt","runes.txt"})write(name,"Name\n");
    Scrap::Definitions definitions;std::uint32_t code{};PackItemCode("7ba",code);definitions[code].types={"weap","axe"};
    for(const auto* text:{"hax","axe","9ha","hgh","nvs","mgo","aut","cap","gpv"}){std::uint32_t c{};PackItemCode(text,c);definitions[c].types={"weap","axe"};}
    std::uint32_t wand{};PackItemCode("wnd",wand);definitions[wand].types={"weap","wand"};
    const auto rules=MarketTraits::Read(root,definitions);auto item=Item(1,"7ba",Items::ItemContainer::Inventory);
    item.quality=Items::Quality::Superior;item.stateFlags=Items::ItemStateIdentified|Items::ItemStateEthereal;item.maximumDurability=20;
    std::array<Items::ItemStatValue,3> values{{{17,0,15,0},{18,0,15,0},{75,0,14,0}}};
    Check(rules.bases.at(code).superiorStats.contains(75),"the real quality/property parser tracks function-13 dur% as a Superior roll");
    Check(!rules.Perfect(item,-1,values),"15 ED / 14 durability is not perfect even when the rounded maximum is identical to 15/15");
    values[2].value=15;Check(rules.Perfect(item,-1,values),"15 ED / 15 durability qualifies without inferring perfection from rounded wear");
    values[2].value=0;Check(rules.Perfect(item,-1,values),"an actual ED-only maximum remains perfect");
    M::Entry plain;plain.kind="base";PackItemCode("hax",plain.code);plain.bands={{.5,.015,.12}};
    Check(rules.BasicShop(plain),"plain Hand Axe is identified from ordinary low-level vendor stock");
    for(const auto* text:{"axe","cap"}){auto e=plain;PackItemCode(text,e.code);Check(rules.BasicShop(e),"Act II stock and armor follow the same active-table early-shop rule");}
    for(const auto* text:{"7ba","9ha","hgh","nvs","mgo","wnd","aut","gpv"}){auto e=plain;PackItemCode(text,e.code);Check(!rules.BasicShop(e),"higher tiers/levels, absent or magic-only stock, inherent bonuses and misc items retain their quote policy");}
    for(const auto quality:{3u,4u,5u,6u,7u,8u}){auto e=plain;e.quality=quality;Check(!rules.BasicShop(e),"the rule does not remove Superior, Magic, Set, Rare, Unique or Crafted recommendations");}
    {auto e=plain;e.sockets=2;Check(!rules.BasicShop(e),"socketed runeword bases retain pricing");e.sockets=0;e.ethereal=true;Check(!rules.BasicShop(e),"ethereal bases retain pricing");e.ethereal=false;e.kind="runeword";Check(!rules.BasicShop(e),"completed runewords retain pricing");}
    plain.id="hax";const auto originalBand=M::Price(plain,.5);if(rules.BasicShop(plain))plain.automaticQuote=false;
    Check(M::SuggestedPrice(plain,.5)==0&&M::Price(plain,.5)==originalBand,"basic Sell recommendation is blank while the original Buy valuation band is preserved");
    M::Catalog economy;economy.entries={plain};economy.currencies={{1,"Ral",.0415}};M::State state;M::Listing legacy;legacy.player=true;legacy.entry="hax";legacy.status="active";legacy.fair=originalBand;legacy.saleAt=10;legacy.expires=100;legacy.payment={{1,1}};state.listings={legacy};
    M::AdvanceSales(state,economy,20);Check(state.listings[0].status=="active"&&!state.listings[0].saleAt&&M::PaymentText(economy,state.listings[0].payment)==M::PaymentText(economy,legacy.payment),"old shop-gear listings cannot complete inflated simulated rune sales; manual asks remain intact");
    state.listings[0].status="sold";M::AdvanceSales(state,economy,30);Check(state.listings[0].status=="sold"&&M::PaymentText(economy,state.listings[0].payment)==M::PaymentText(economy,legacy.payment),"already settled sales keep their payment and recovery status");
    const auto temp=std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());Check(std::filesystem::weakly_canonical(root).parent_path()==temp,"synthetic table cleanup stays inside its named temporary fixture");std::filesystem::remove_all(root);
}
inline unsigned stackLimit=300,stackCalls{},stackFault{};
inline GameRules::Result __cdecl NativeStackLimit(const PluginContext*,ItemHandle,unsigned* maximum) noexcept {if(stackFault==1)return GameRules::Result::Unavailable;*maximum=stackLimit;return GameRules::Result::Success;}
inline Items::Result __cdecl StackEdit(const PluginContext*,PlayerHandle,ItemHandle handle,const Items::ItemEdit* edit) noexcept {
    ++stackCalls;Check(edit->fields==static_cast<unsigned>(Items::EditField::Quantity)&&edit->quantity==stackLimit&&!edit->durability&&!edit->stateFlags&&!edit->socketCount,"weapon refill changes only quantity, using the native total maximum");
    if(stackFault==2)return Items::Result::Busy;
    for(auto& item:world)if(item.handle==handle){item.quantity=static_cast<int>(edit->quantity)-(stackFault==3?1:0);return Items::Result::Success;}
    return Items::Result::StaleHandle;
}
inline void WeaponQuantityRegression() {
    using namespace TownVendor;const auto oldItems=R::items;const auto oldRules=R::itemRules;const auto oldGeneration=R::generationRules;const auto oldIndex=R::stockIndex.load();auto oldWorld=world;
    ItemService items{};items.getItemInfo=Get;items.editItem=StackEdit;GameRuleService rules{};rules.getTotalMaxStack=NativeStackLimit;R::items=&items;R::itemRules=&rules;R::stockIndex=11;
    auto item=Item(5,"jav",Items::ItemContainer::CustomPage,11,47);item.maximumDurability=item.durability=2;item.stateFlags=Items::ItemStateIdentified|Items::ItemStateEthereal;
    auto& base=R::generationRules.bases[item.code];base.equipment=base.stackable=true;world={item};auto journal=R::Fingerprint(item);stackCalls=stackFault=0;
    const auto full=R::FullyStocked(1,item,journal);
    Check(full.quantity==300&&journal.quantity==300&&full.itemSeed==item.itemSeed&&full.stateFlags==item.stateFlags&&full.maximumDurability==2,"ethereal throwing weapon is filled to the native modified stack limit with its roll and wear preserved");
    Check(R::FullyStocked(1,full,journal).quantity==300&&stackCalls==1,"full weapon stacks do not cause repeated edits");
    M::Entry entry;entry.code=item.code;M::Listing listing;listing.item=journal;const auto replay=R::Spec(entry,listing);
    Check(replay.quantity==300&&replay.seedMode==Items::SeedMode::Deterministic,"deterministic replay requests the exact saved full quantity before identity verification");
    for(unsigned fault=1;fault<=3;++fault){stackFault=fault;world={item};journal=R::Fingerprint(item);bool refused=false;try{R::FullyStocked(1,item,journal);}catch(...){refused=true;}Check(refused,"unavailable rules, failed refill and partial refill reject before delivery");if(fault==3)Check(journal.quantity==299,"partial refill updates the exact cleanup fingerprint before rejecting");}
    stackFault=0;item.container=Items::ItemContainer::Inventory;world={item};journal=R::Fingerprint(item);const auto calls=stackCalls;bool refused=false;try{R::FullyStocked(1,item,journal);}catch(...){refused=true;}Check(refused&&stackCalls==calls,"player inventory is never refilled through the offer path");
    const auto sid=stringId;const auto st=stringText;stringId=UiStringId;stringText=UiStringText;R::Row row;row.item=full;row.maximumQuantity=300;
    const auto plain=MarketDisplay::Tag('0')+std::string("Javelin\nOne-Hand Damage: 1 to 5\nRequired Level: 1");
    const auto tooltip=R::QuantityTooltip(row,plain);Check(tooltip.find("Quantity: 300 of 300")!=std::string::npos&&tooltip.find("Quantity:")<tooltip.find("Required Level"),"quantity is rendered in the native localized base-attribute section");
    Check(R::QuantityTooltip(row,tooltip)==tooltip,"native quantity counters are replaced without duplication");
    row.item.quantity=47;Check(R::QuantityTooltip(row,plain).find("47 of 300")!=std::string::npos,"Sell previews show the actual partial quantity without modifying it");
    Check(R::DurabilityTooltip(row,tooltip)==tooltip,"throwing weapons show their native quantity counter instead of hidden internal wear");
    stringId=sid;stringText=st;R::items=oldItems;R::itemRules=oldRules;R::generationRules=oldGeneration;R::stockIndex=oldIndex;world=std::move(oldWorld);
}
inline void NewestRowsRegression() {
    std::vector<R::Row> rows(4);rows[0].id=50;rows[0].created=9;rows[1].id=1;rows[1].created=11;rows[2].id=3;rows[2].created=10;rows[3].id=4;rows[3].created=10;
    R::SortNewestFirst(rows);Check(rows[0].id==1&&rows[1].id==4&&rows[2].id==3&&rows[3].id==50,"Buy orders by creation time descending, then newest ID, before pagination");
}

inline void BasicShopQuoteAudit(const std::filesystem::path& package,const std::filesystem::path& recipe) {
    using namespace TownVendor;Scrap::Definitions items;std::string error;Check(Scrap::ReadDefinitions(package,items,error),"read active basic-shop ancestry");
    const auto rules=MarketTraits::Read(package,items);std::vector<unsigned char> member;RecipeFile::Read(recipe,&member);auto economy=M::ParseCatalog(RecipeFile::Inflate(member));
    unsigned excluded{};std::set<std::uint32_t> baseCodes;
    for(auto& e:economy.entries)if(rules.BasicShop(e)){e.automaticQuote=false;++excluded;baseCodes.insert(e.code);Check(M::SuggestedPrice(e,.5)==0,"active basic shop item has no automatic rune recommendation");}
    std::uint32_t handAxe{};PackItemCode("hax",handAxe);Check(baseCodes.contains(handAxe),"active Hand Axe is covered");
    std::cout<<excluded<<" basic low-level shop templates across "<<baseCodes.size()<<" base items have no rune recommendation\n";
}
