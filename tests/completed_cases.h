#pragma once
namespace CompletedTests {
using namespace D2RL;namespace R=TownVendor::MarketRuntime;namespace C=TownVendor::MarketCompleted;namespace N=TownVendor::MarketCompletedNative;namespace M=TownVendor::Market;
struct Inv {unsigned magic{0x1020304},reserved{};void* owner{};std::vector<unsigned> children;};
struct Unit {TownVendor::Head head{4,0,0};unsigned mode{};Items::ItemInfo info{};bool applied{};unsigned rolled{};Inv inventory;Inv* parent{};unsigned char bank{3};};
std::map<unsigned,std::unique_ptr<Unit>> units;Unit playerUnit;Inv stock;unsigned sequence{20000},insertCalls{},failInsertion{},failDestroy{};std::array<unsigned char,0x200> gameToken{};std::array<char,64> nativeRecipe{};unsigned recipeRecord{},required{};unsigned char testBank{3};bool wrongRoll{},wrongRecord{},virtualStorage{};
Unit* Object(void* pointer) noexcept {return static_cast<Unit*>(pointer);}
Unit* Find(unsigned id) noexcept {const auto at=units.find(id);return at==units.end()?nullptr:at->second.get();}
void* __fastcall NativeFind(void* game,unsigned type,unsigned id) noexcept {if(game!=&gameToken)return nullptr;if(type==0&&id==playerUnit.head.id)return &playerUnit;return type==4?Find(id):nullptr;}
void* __fastcall NativeInventory(void* object,const char*,unsigned) noexcept {return &Object(object)->inventory;}
void* __fastcall NativeParent(void* object) noexcept {return Object(object)->parent;}
void* __fastcall NativeFirst(void* inv) noexcept {const auto& children=static_cast<Inv*>(inv)->children;return children.empty()?nullptr:Find(children.front());}
void* __fastcall NativeNext(void* object) noexcept {auto* item=Object(object);if(!item->parent)return nullptr;const auto& children=item->parent->children;const auto at=std::find(children.begin(),children.end(),item->head.id);return at!=children.end()&&at+1!=children.end()?Find(*(at+1)):nullptr;}
int __fastcall NativeRemove(void* object) noexcept {auto* item=Object(object);if(!item->parent)return 0;std::erase(item->parent->children,item->head.id);item->parent=nullptr;item->info.container=Items::ItemContainer::Unknown;return 1;}
void* __fastcall NativeRecord(void* object) noexcept {static std::array<char,64> invalid{'X'};return Object(object)->inventory.children.size()==required?(wrongRecord?invalid.data():nativeRecipe.data()):nullptr;}
void __fastcall NativeMode(void* rune,unsigned mode) noexcept {Check(mode==6,"only own rune socketed mode is requested");Object(rune)->mode=mode;}
void __fastcall NativePage(void*,unsigned char page) noexcept {Check(page==0xff,"only own rune socketed inventory page is requested");}
bool __fastcall NativeSeason(void* game,short,short) noexcept {return game==&gameToken;}
void __fastcall NativeAllocate(void*) noexcept {}
void __fastcall NativeClear(void* object,unsigned value) noexcept {Check(value==0&&Object(object)->parent!=&stock,"path and body-location reset only after insertion has attached the own rune");}
void __fastcall NativeLink(void* rune,void* base) noexcept {Check(Object(rune)->parent==&Object(base)->inventory,"socket stat linking uses the new base's inventory");}
unsigned char __fastcall NativeBank(void* object) noexcept {return Object(object)->bank;}
void __fastcall NativeEffects(unsigned char bank,void* rune,void* base,unsigned flags) noexcept {Check(bank==testBank&&!flags&&Object(rune)->parent==&Object(base)->inventory,"server socket effects use the actual data-table bank and attached own units");}
int __fastcall NativeApply(void* base,void* filler,unsigned) noexcept {Object(base)->applied=true;Object(base)->rolled=Object(filler)->info.itemSeed%11;return 1;}
int __fastcall NativePlace(void* inv,void* filler,unsigned node) noexcept {
    auto* target=static_cast<Inv*>(inv);auto* base=Object(target->owner);auto* rune=Object(filler);
    Check(node==1&&base&&rune&&(rune->parent==&stock||!rune->parent),"server placement receives an owned rune still safely on its stock page");
    ++insertCalls;if(failInsertion&&insertCalls==failInsertion)return 0;
    NativeRemove(rune);rune->parent=target;rune->info.container=Items::ItemContainer::Unknown;target->children.push_back(rune->head.id);++base->info.socketedItemCount;
    base->info.itemSeed=base->info.itemSeed*1664525u+1013904223u+rune->info.code;return 1;
}
Items::Result __cdecl Get(const PluginContext*,ItemHandle id,Items::ItemInfo* out) noexcept {const auto* item=Find(static_cast<unsigned>(id));if(!item)return Items::Result::StaleHandle;*out=item->info;return Items::Result::Success;}
Items::Result __cdecl Create(const PluginContext*,PlayerHandle,const Items::ItemCreateSpec* spec,ItemHandle* out) noexcept {
    auto item=std::make_unique<Unit>();item->bank=testBank;item->head.classId=spec->code;item->head.id=++sequence;item->inventory.owner=item.get();if(!virtualStorage){item->parent=&stock;stock.children.push_back(sequence);}
    auto& info=item->info;info.structSize=Items::ItemInfoSize;info.handle=info.runtimeId=sequence;info.code=spec->code;info.classId=spec->code;info.quality=spec->quality;info.qualityRecordId=-1;
    info.itemLevel=spec->itemLevel;info.stateFlags=spec->stateFlags;info.socketCount=spec->socketCount;info.quantity=1;info.container=Items::ItemContainer::CustomPage;info.inventoryPage=11;
    info.generationSeed=spec->seedMode==Items::SeedMode::Deterministic?spec->generationSeed:sequence+100;
    info.itemSeed=spec->seedMode==Items::SeedMode::Deterministic?spec->itemSeed:sequence+200;*out=sequence;units.emplace(sequence,std::move(item));return Items::Result::Success;
}
void Erase(unsigned id) {auto* item=Find(id);if(!item)return;const auto children=item->inventory.children;for(auto child:children)Erase(child);if(item->parent)std::erase(item->parent->children,id);units.erase(id);}
Items::Result __cdecl Destroy(const PluginContext*,PlayerHandle,ItemHandle id,Items::SocketedItemPolicy policy) noexcept {
    auto* item=Find(static_cast<unsigned>(id));if(!item)return Items::Result::StaleHandle;
    if(id==failDestroy)return Items::Result::Unavailable;
    if(!item->inventory.children.empty()&&policy==Items::SocketedItemPolicy::RejectIfNotEmpty)return Items::Result::Conflict;Erase(static_cast<unsigned>(id));return Items::Result::Success;
}
Items::Result __cdecl Details(const PluginContext*,ItemHandle id,Items::ItemDetails* out,Items::ItemStatValue* values,unsigned capacity) noexcept {
    const auto* item=Find(static_cast<unsigned>(id));if(!item)return Items::Result::StaleHandle;
    out->flags=item->applied?Items::ItemDetailRuneword:0;out->runewordRecordId=-1;out->statCount=2;
    if(values&&capacity>=2){values[0]={17,0,static_cast<int>(item->info.itemSeed%10+item->rolled)+(wrongRoll?1:0),0};values[1]={21,0,20,0};}return Items::Result::Success;
}
Items::Result __cdecl Edit(const PluginContext* context,ItemHandle id,Items::NativeItemEditCallback callback,void* token) noexcept {auto* item=Find(static_cast<unsigned>(id));if(!item)return Items::Result::StaleHandle;callback(context,item,token);return Items::Result::Success;}
GameRules::Result __cdecl Maximum(const PluginContext*,ItemHandle id,unsigned* out) noexcept {const auto* item=Find(static_cast<unsigned>(id));if(!item)return GameRules::Result::StaleHandle;*out=C::Capacity(R::completedDefinitions.bases.at(item->info.code),item->info.itemLevel);return GameRules::Result::Success;}
void Run(const std::filesystem::path& package) {
    using namespace TownVendor;
    Scrap::Definitions definitions;std::string error;Check(Scrap::ReadDefinitions(package,definitions,error),"completed base audit reads the real current mod definitions");
    const auto oldEligibility=std::move(R::eligibility);R::eligibility=MarketEligibility::Read(package,definitions);
    const auto oldGenerationRules=std::move(R::generationRules);R::generationRules=MarketGeneration::Read(package,definitions);const auto* oldItemRules=R::itemRules;
    const auto complete=C::Read(package,definitions);std::size_t pairs=0;Check(complete.recipes.size()==240&&complete.bases.size()==478,"native completed-stock metadata agrees with the independent 240-recipe/478-base audit");
    for(const auto& [id,recipe]:complete.recipes){(void)id;pairs+=recipe.bases.size();for(auto code:recipe.bases)Check(C::BaseWeight(recipe,complete.bases.at(code))>0,"every eligible ordinary, exceptional and elite base retains positive selection weight");
        for(unsigned seed=0;seed<32;++seed)Check(C::Valid(complete,recipe,C::Select(complete,recipe,seed)),"selected base, item level, quality, sockets and ethereal state satisfy actual mod metadata");}
    Check(pairs==10069,"native eligibility reproduces all 10069 audited base/recipe pairs");
    const auto recipe=std::find_if(complete.recipes.begin(),complete.recipes.end(),[](const auto& row){return row.second.name=="Snowdrop";});Check(recipe!=complete.recipes.end(),"custom boot/staff runeword is included");
    const auto oldDefinitions=R::completedDefinitions;const auto oldEconomy=R::catalog;const auto* oldService=R::items;const auto oldStock=R::stockPage;const auto oldIndex=R::stockIndex.load();
    const auto oldStringId=stringId;const auto oldStringText=stringText;stringId=MarketTests::UiStringId;stringText=MarketTests::UiStringText;
    const auto oldGame=authoritativeGame.load();const auto oldGeneration=authoritativeGeneration.load();const auto oldVerified=N::verified;const auto oldRules=N::rules;
    const auto oldFind=N::find;const auto oldRemove=N::remove;const auto oldPlace=N::place;const auto oldAllocate=N::allocate;const auto oldLink=N::link;const auto oldEffects=N::effects;const auto oldApply=N::apply;const auto oldClear=N::clearPath,oldBody=N::bodyLocation;const auto oldRecords=N::recipeRecords;const auto oldInventory=N::inventory;const auto oldFirst=N::first,oldNext=N::next,oldParent=N::parent,oldRecord=N::record;
    const auto oldUnitBank=unitBank;unitBank=NativeBank;const auto oldMode=N::mode;const auto oldPage=N::page;const auto oldSeason=N::season;N::mode=NativeMode;N::page=NativePage;N::season=NativeSeason;
    ItemService service{};service.createItem=Create;service.getItemInfo=Get;service.getItemDetails=Details;service.destroyItem=Destroy;service.editNativeItem=Edit;
    GameRuleService ruleService{};ruleService.getMaxSockets=Maximum;R::itemRules=&ruleService;R::items=&service;R::stockPage=100;R::stockIndex=11;R::completedDefinitions=complete;
    N::verified=true;N::rules=&ruleService;N::find=NativeFind;N::remove=NativeRemove;N::place=NativePlace;N::allocate=NativeAllocate;N::link=NativeLink;N::effects=NativeEffects;N::apply=NativeApply;N::clearPath=N::bodyLocation=NativeClear;N::recipeRecords.clear();for(const auto& [id,r]:complete.recipes)N::recipeRecords.emplace(r.key,id);N::inventory=NativeInventory;N::first=NativeFirst;N::next=NativeNext;N::parent=NativeParent;N::record=NativeRecord;
    authoritativeGame=&gameToken;authoritativeGeneration=generation.load();gameToken[0x106]=testBank;std::copy(recipe->second.key.begin(),recipe->second.key.end(),nativeRecipe.begin());recipeRecord=recipe->first;required=static_cast<unsigned>(recipe->second.runes.size());
    playerUnit.head={0,0,10000};stock.owner=&playerUnit;
    std::vector<unsigned char> member;RecipeFile::Read(package/"full.curator",&member);R::catalog=M::ParseCatalog(RecipeFile::Inflate(member));
    const auto entry=std::find_if(R::catalog.entries.begin(),R::catalog.entries.end(),[&](const auto& e){return e.kind=="runeword"&&e.runeword==static_cast<int>(recipeRecord);});Check(entry!=R::catalog.entries.end(),"completed stock retains original research entry identity");
    M::State state;state.seed=1234;state.nextId=2;M::Listing listing;listing.id=1;listing.entry=entry->id;listing.created=1;listing.expires=100;
    PackItemCode("vbt",listing.completed.code);listing.completed.level=50;listing.completed.flags=Items::ItemStateIdentified;listing.completed.sockets=required;listing.completed.quality=2;
    std::vector<Items::ItemInfo> world;const auto made=R::PrepareOffer(55,listing,world);Check(made.socketedItemCount==2&&!listing.completed.proof.empty(),"completed preview contains real rune children and a verified native recipe/roll digest");
    Check(listing.fair>0&&listing.fair<1,"cheap Snowdrop uses its rune/base estimate rather than the old four-Ist name-only band");
    Check(R::Match(made)==&*entry,"a real native recipe key identifies completed stock even when the SDK record cache is missing");
    Check(R::IsRuneword(made,nullptr),"Sell and My Listings recognize a native completed runeword even without a matching valuation entry");
    state.listings.push_back(listing);const auto saved=M::Serialize(state);const auto restored=M::ParseState(saved,R::catalog).listings.front();
    Check(restored.completed.proof==listing.completed.proof&&restored.completed.runeSeeds==listing.completed.runeSeeds&&restored.completed.runeSeeds.size()==required&&restored.completed.seed==listing.completed.seed&&restored.completed.code==listing.completed.code,"completed base, pre-socket and rune component seeds, and proof persist without rewriting legacy fingerprints");
    {const auto start=saved.find("completed_runes = ["),end=saved.find(']',start);Check(start!=std::string::npos&&end!=std::string::npos,"completed seed pairs are present in saved offers");
        for(const auto* values:{"1","1,2,3","-1,2,3,4","4294967296,2,3,4","\"1\",2,3,4"}){auto invalid=saved;invalid.replace(start,end-start+1,std::string("completed_runes = [")+values+"]");bool rejected=false;try{M::ParseState(invalid,R::catalog);}catch(...){rejected=true;}Check(rejected,"malformed component seed counts, bounds and types are refused");}
        auto legacy=saved;legacy.erase(start,end-start+2);Check(M::ParseState(legacy,R::catalog).listings.front().completed.runeSeeds.empty(),"an older listing with no component field remains readable for history/migration");}
    ++Find(made.runtimeId)->info.generationSeed;
    Check(N::Cleanup(&service,55,11)&&units.empty(),"temporary completed stock destroys its own root and all rune children even after native RNG state changes");
    world.clear();auto again=restored;const auto rebuilt=R::PrepareOffer(55,again,world);Check(R::Fingerprint(rebuilt)==listing.item&&again.completed.proof==listing.completed.proof,"reconstruction preserves advertised native seeds and exact stat proof");
    Find(rebuilt.runtimeId)->info.container=Items::ItemContainer::Inventory;
    Check(N::Cleanup(&service,55,11)&&units.size()==3&&Find(rebuilt.runtimeId)->inventory.children.size()==2,"successful delivery retains the entire socket tree during temporary cleanup");Erase(rebuilt.runtimeId);
    for(unsigned failure=1;failure<=2;++failure){auto broken=listing;broken.item={};broken.completed.proof.clear();failInsertion=insertCalls+failure;world.clear();bool refused=false;
        try{R::PrepareOffer(55,broken,world);}catch(const R::UnsupportedOffer&){refused=true;}Check(refused&&N::Cleanup(&service,55,11)&&units.empty(),"partial server insertion cleans the socket tree and the rune retained on its stock page");failInsertion=0;}
    for(bool changeRecord:{false,true}){auto changed=restored;wrongRoll=!changeRecord;wrongRecord=changeRecord;world.clear();bool refused=false;
        try{R::PrepareOffer(55,changed,world);}catch(const R::UnsupportedOffer&){refused=true;}Check(refused&&N::Cleanup(&service,55,11)&&units.empty(),"changed native rolls or wrong runeword record refuse reconstruction and retain no unpaid item");wrongRoll=wrongRecord=false;}
    {auto changed=restored;++changed.completed.runeSeeds.back()[1];world.clear();bool seedRejected=false;
        try{R::PrepareOffer(55,changed,world);}catch(const R::UnsupportedOffer&){seedRejected=true;}
        Check(seedRejected&&N::Cleanup(&service,55,11)&&units.empty(),"changing the final rune seed changes native roll proof and refuses reconstruction");}
    {auto legacy=restored;legacy.completed.runeSeeds.clear();world.clear();const auto callsBefore=insertCalls;bool legacyRejected=false;
        try{R::PrepareOffer(55,legacy,world);}catch(const R::UnsupportedOffer&){legacyRejected=true;}
        Check(legacyRejected&&insertCalls==callsBefore&&N::Cleanup(&service,55,11)&&units.empty(),"a legacy verified offer without component seeds cannot silently reroll its advertised stats");
        auto legacyState=state;legacyState.listings={legacy};const auto parsed=M::ParseState(M::Serialize(legacyState),R::catalog);
        Check(parsed.listings.front().completed.runeSeeds.empty(),"legacy completed history remains readable without component seeds");}
    authoritativeGeneration=0;world.clear();auto stale=restored;const auto calls=insertCalls;bool refused=false;try{R::PrepareOffer(55,stale,world);}catch(const R::UnsupportedOffer&){refused=true;}
    Check(refused&&insertCalls==calls&&N::Cleanup(&service,55,11)&&units.empty(),"stale native game context fails before any socket mutation and cleans its uncompleted root");
    authoritativeGeneration=generation.load();world.clear();auto cleanup=restored;const auto cleanupItem=R::PrepareOffer(55,cleanup,world);failDestroy=cleanupItem.runtimeId;
    Check(!N::Cleanup(&service,55,11)&&!N::owned.empty()&&units.size()==3,"failed root destruction retains owned construction provenance for recovery");
    failDestroy=0;Check(N::Cleanup(&service,55,11)&&N::owned.empty()&&units.empty(),"retrying cleanup deletes only the retained generated tree");
    for(unsigned char bank:std::array<unsigned char,2>{2,3}){testBank=bank;gameToken[0x106]=bank;world.clear();auto qualified=restored;const auto madeInBank=R::PrepareOffer(55,qualified,world);
        Check(madeInBank.socketedItemCount==required&&N::Cleanup(&service,55,11)&&units.empty(),"both supported table banks construct and clean completed stock; bank 3 is never treated as an invalid difficulty");}
    testBank=3;gameToken[0x106]=3;
    {Items::ItemCreateSpec s{};s.code=listing.completed.code;s.quality=Items::Quality::Normal;s.itemLevel=50;s.socketCount=required;ItemHandle root{},rune{};Create(owner,55,&s,&root);s.code=recipe->second.runes.front();s.socketCount=0;Create(owner,55,&s,&rune);
        Items::ItemInfo baseInfo{},runeInfo{};Get(owner,root,&baseInfo);Get(owner,rune,&runeInfo);const auto previous=insertCalls;
        for(unsigned char bank:std::array<unsigned char,4>{0,1,4,255}){gameToken[0x106]=bank;N::Insert job{&gameToken,baseInfo,runeInfo,11};N::Attach(owner,Find(static_cast<unsigned>(root)),&job);
            Check(!job.attached&&!job.success&&insertCalls==previous,"unsupported table banks refuse before socket insertion");}
        gameToken[0x106]=3;Find(static_cast<unsigned>(rune))->bank=2;N::Insert mismatch{&gameToken,baseInfo,runeInfo,11};N::Attach(owner,Find(static_cast<unsigned>(root)),&mismatch);
        Check(!mismatch.attached&&!mismatch.success&&insertCalls==previous,"a valid rune bank that differs from the base/game is refused before mutation");Erase(static_cast<unsigned>(root));Erase(static_cast<unsigned>(rune));}
    stock.owner=nullptr;world.clear();auto ownerless=restored;const auto beforeOwnerless=insertCalls;refused=false;
    try{R::PrepareOffer(55,ownerless,world);}catch(const R::UnsupportedOffer&){refused=true;}
    Check(!refused&&insertCalls==beforeOwnerless+required&&N::Cleanup(&service,55,11)&&units.empty(),"an SDK-owned stock page with no native player owner supports completed construction and isolated cleanup");stock.owner=&playerUnit;
    virtualStorage=true;world.clear();auto virtualOffer=restored;const auto virtualMade=R::PrepareOffer(55,virtualOffer,world);
    Check(virtualMade.socketedItemCount==required&&N::Cleanup(&service,55,11)&&units.empty(),"inactive SDK custom-page items without native parents can construct the exact completed tree");virtualStorage=false;
    {Items::ItemCreateSpec s{};s.code=listing.completed.code;s.quality=Items::Quality::Normal;s.itemLevel=50;s.socketCount=required;ItemHandle root{},rune{};Create(owner,55,&s,&root);s.code=recipe->second.runes.front();s.socketCount=0;Create(owner,55,&s,&rune);
        Items::ItemInfo baseInfo{},runeInfo{};Get(owner,root,&baseInfo);Get(owner,rune,&runeInfo);const auto previous=insertCalls;
        for(unsigned scope=0;scope<3;++scope){auto candidate=runeInfo;if(scope==0)candidate.inventoryPage=12;else candidate.container=scope==1?Items::ItemContainer::Inventory:Items::ItemContainer::Equipment;
            N::Insert job{&gameToken,baseInfo,candidate,11};N::Attach(owner,Find(static_cast<unsigned>(root)),&job);
            Check(!job.attached&&!job.success&&insertCalls==previous&&Find(static_cast<unsigned>(rune))->parent==&stock,"shared physical ancestry never authorizes foreign-page, carried or equipped items as stock runes");}
        stock.magic=0;N::Insert invalid{&gameToken,baseInfo,runeInfo,11};N::Attach(owner,Find(static_cast<unsigned>(root)),&invalid);
        Check(!invalid.attached&&!invalid.success&&insertCalls==previous,"an invalid existing native inventory still refuses all mutation");stock.magic=0x1020304;Erase(static_cast<unsigned>(root));Erase(static_cast<unsigned>(rune));}

    Items::ItemCreateSpec foreignSpec{};foreignSpec.code=recipe->second.runes.front();foreignSpec.quality=Items::Quality::Normal;foreignSpec.itemLevel=1;ItemHandle foreign{};Create(owner,55,&foreignSpec,&foreign);Find(static_cast<unsigned>(foreign))->info.inventoryPage=12;
    world.clear();auto isolated=restored;R::PrepareOffer(55,isolated,world);Check(N::Cleanup(&service,55,11)&&units.size()==1&&Find(static_cast<unsigned>(foreign)),"completed preview cleanup preserves an unrelated same-code rune on a foreign page");Erase(static_cast<unsigned>(foreign));
    const auto oldIndexData=R::searchIndex;R::searchIndex=MarketSearch::Build(package,definitions,{});Items::ItemInfo metadata{};metadata.code=listing.completed.code;metadata.quality=Items::Quality::Normal;metadata.socketCount=2;metadata.stateFlags=Items::ItemStateIdentified;
    Check(R::SearchMatches(MarketSearch::Parse("normal 2os boots runeword"),"Snowdrop",metadata,&*entry,""),"unprepared completed offers match their actual base slot, socket count and runeword metadata");R::searchIndex=oldIndexData;
    {const auto oldFailure=R::completedSessionFailed;M::State fallback;auto available=listing;available.status="available";auto playerOffer=available;playerOffer.player=true;auto paid=available;paid.status="purchased";
        auto normal=available;const auto ordinary=std::find_if(R::catalog.entries.begin(),R::catalog.entries.end(),[](const auto& e){return e.kind!="runeword"&&e.offerable;});normal.entry=ordinary->id;
        fallback.listings={available,playerOffer,paid,normal};R::DisableCompletedOffers(fallback);
        Check(fallback.listings[0].status=="expired"&&fallback.listings[1].status=="available"&&fallback.listings[2].status=="purchased"&&fallback.listings[3].status=="available","a recoverable completed backend failure retires only unpaid generated runewords and preserves player, purchased and ordinary offers");
        auto settings=R::settings;settings.listings=8;M::Advance(fallback,R::catalog,settings,M::Now());
        Check(std::count_if(fallback.listings.begin(),fallback.listings.end(),[](const auto& l){return !l.player&&l.status=="available";})==8,"ordinary stock fills the Market after a completed backend failure instead of retrying runewords until the panel is empty");R::completedSessionFailed=oldFailure;}
    R::eligibility=std::move(oldEligibility);R::generationRules=std::move(oldGenerationRules);R::itemRules=oldItemRules;R::completedDefinitions=oldDefinitions;R::catalog=oldEconomy;R::items=oldService;R::stockPage=oldStock;R::stockIndex=oldIndex;authoritativeGame=oldGame;authoritativeGeneration=oldGeneration;N::verified=oldVerified;N::rules=oldRules;
    N::find=oldFind;N::remove=oldRemove;N::place=oldPlace;N::allocate=oldAllocate;N::link=oldLink;N::effects=oldEffects;N::apply=oldApply;N::clearPath=oldClear;N::bodyLocation=oldBody;N::recipeRecords=oldRecords;N::inventory=oldInventory;N::first=oldFirst;N::next=oldNext;N::parent=oldParent;N::record=oldRecord;
    unitBank=oldUnitBank;N::mode=oldMode;N::page=oldPage;N::season=oldSeason;
    stringId=oldStringId;stringText=oldStringText;
}
void Prices(const std::filesystem::path& package,const std::filesystem::path& output) {
    using namespace TownVendor;Scrap::Definitions items;std::string error;if(!Scrap::ReadDefinitions(package,items,error))throw std::runtime_error(error);
    const auto data=C::Read(package,items);std::vector<unsigned char> member;RecipeFile::Read(package/"full.curator",&member);const auto economy=M::ParseCatalog(RecipeFile::Inflate(member));
    std::ofstream out(output);out<<std::setprecision(17)<<"runeword,base_code,tier,quality,ethereal,roll,modeled_ist,rune_input_ist\n";unsigned count=0;
    for(const auto& [id,recipe]:data.recipes){(void)id;double runeCost=0;for(auto code:recipe.runes)runeCost+=M::FindCurrency(economy,code)->value;
        for(auto code:recipe.bases)for(unsigned quality:{2u,3u})for(bool ethereal:{false,true}){if(ethereal&&!data.bases.at(code).ethereal)continue;
            M::CompletedPlan plan{code,quality,99,Items::ItemStateIdentified|(ethereal?Items::ItemStateEthereal:0u),static_cast<unsigned>(recipe.runes.size()),0,0,{}};
            for(double fraction:{.1,.5,.9}){const auto price=C::ComponentPrice(economy,data,recipe,plan,fraction,0);Check(std::isfinite(price)&&price>=.01&&price<1e9,"completed component quote is finite and bounded");
                out<<M::Quote(recipe.name)<<','<<M::Quote(M::CodeText(code))<<','<<data.bases.at(code).tier<<','<<quality<<','<<ethereal<<','<<fraction<<','<<price<<','<<runeCost<<'\n';++count;}}}
    std::cout<<count<<" completed price scenarios audited.\n";
}
}
