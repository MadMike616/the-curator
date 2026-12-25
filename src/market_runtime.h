#pragma once
#include "market_store.h"
#include "market_layouts.h"
#include <shlobj.h>
#include <D2RLPlugin/overlay.h>
#include <deque>
#include <ctime>
#include <mutex>
#include <regex>
#include <utility>
#include <tuple>
#include "market_display.h"
#include "market_superior.h"
#include "market_layered.h"
#include "market_splash.h"
#include "market_search.h"
#include "market_completed.h"
#include "market_completed_native.h"
#include "market_traits.h"
#include "market_eligibility.h"
#include "market_generation.h"
#include "market_jewel_packs.h"

namespace TownVendor::MarketRuntime {
using namespace D2RL;
const InventoryService* inventory{};const ItemService* items{};const PanelService* panels{};
Inventory::PageRegistrationHandle stockPage{},escrowPage{};Panels::RegistrationHandle panel{};
Market::Catalog catalog;Market::Settings settings;Scrap::Definitions definitions;std::filesystem::path modDirectory;std::filesystem::path dataDirectory;std::filesystem::path declaredSavePath;
std::vector<unsigned char> pendingCatalog;
MarketDisplay::Catalog displayItems;
MarketSearch::Index searchIndex;MarketSearch::Categories categories;
MarketCompleted::Definitions completedDefinitions;
MarketTraits::Definitions traits;
MarketEligibility::Definitions eligibility;
MarketGeneration::Definitions generationRules;
std::set<unsigned> layeredStats;
const GameRuleService* itemRules{};
std::set<std::uint32_t> declaredMaterials;
std::set<unsigned> rejectedCompleted;
bool completedSessionFailed{};
std::uint64_t rejectedGeneration{};
std::atomic_bool ready{},opened{},busy{},scheduled{},stockFault{};std::atomic_uint64_t epoch{1};std::atomic_uint npcId{},town{};
std::atomic_int stockIndex{-1},escrowIndex{-1};std::atomic_uint64_t pageGame{};
std::atomic_bool refreshPending{};
enum class Mode {Buy,Sell,Own,History,Watch};
struct TradeFailure:std::runtime_error {std::string key,detail;TradeFailure(std::string value,std::string more={}):std::runtime_error("Market action: "+value),key(std::move(value)),detail(std::move(more)) {}};
struct Row {std::uint64_t id{};Items::ItemInfo item{};std::string name,condition,price,status,icon,tooltip,query;unsigned filter{};char nameColor{};bool action{};Items::ItemPreviewSpec preview{};std::vector<Items::ItemPreviewStat> previewStats;bool previewValid{},randomJewels{};unsigned bundleCount{1},maximumQuantity{};std::int64_t created{};int graphic{-1};std::string tooltipText;};
void SortNewestFirst(std::vector<Row>& rows){std::stable_sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return std::pair{a.created,a.id}>std::pair{b.created,b.id};});}
std::string RowTitle(const Row& row){return (row.bundleCount>1?std::to_string(row.bundleCount)+" \xc3\x97 ":std::string{})+MarketDisplay::Plain(row.name);}
struct View {std::uint64_t game{},session{};Mode mode{};std::vector<Row> rows;unsigned page{},pages{1};std::string status{"Loading"},character,detail;bool hardcore{},failed{};};
struct Job {std::uint64_t game{},session{};PlayerHandle player{};Mode mode{};unsigned page{},quality{};std::string search,action,ask,character;bool hardcore{};Row selected;bool background{};};
std::mutex workMutex,viewMutex;std::deque<Job> jobs;View view;
Mode mode{Mode::Buy};unsigned pageNumber{},qualityFilter{};std::string search;Row selected;bool hasSelection{};
std::string character;bool hardcore{};ULONGLONG nextPoll{};
void EnsureCatalog() {
    if(catalog.entries.empty()){catalog=Market::ParseCatalog(RecipeFile::Inflate(pendingCatalog));pendingCatalog.clear();pendingCatalog.shrink_to_fit();declaredMaterials.clear();
        for(const auto& entry:catalog.entries)if(entry.kind=="material"||entry.kind=="rune")declaredMaterials.insert(entry.code);
        if(catalog.suffixCount!=generationRules.suffixes.size())throw std::runtime_error("Market affix offsets do not match the active mod.");
        MarketJewelPacks::Add(catalog,generationRules);}
    if(catalog.suffixCount!=generationRules.suffixes.size())throw std::runtime_error("Market affix offsets do not match the active mod.");
}

Market::Fingerprint Fingerprint(const Items::ItemInfo& item) {return {item.code,static_cast<unsigned>(item.quality),item.generationSeed,item.itemSeed,(item.quality==Items::Quality::Unique||item.quality==Items::Quality::Set||item.quality==Items::Quality::Inferior)?item.qualityRecordId:-1,static_cast<unsigned>(std::max(item.quantity,1))};}
const char* L(std::string_view suffix) {const auto key="MadMikeMarket"+std::string(suffix);const LocalizationService* service{};std::array<char,2048> value{};
    if(owner&&owner->QueryService(&service)==ServiceQueryResult::Success&&HasLocalizationServiceField(service,LocalizationServiceRequiredSize)&&service->getStringByKey
        &&service->getStringByKey(owner,key.c_str(),value.data(),static_cast<unsigned>(value.size()),nullptr)==Localization::Result::Success){thread_local std::map<std::string,std::string> strings;auto& text=strings[key];text=value.data();return text.c_str();}
    const auto* result=TownVendor::Text(key);return result?result:"";}
std::string RandomJewelLabel() {
    const LocalizationService* localization{};std::array<char,512> text{};
    if(owner->QueryService(&localization)==ServiceQueryResult::Success&&HasLocalizationServiceField(localization,LocalizationServiceRequiredSize)
        &&localization->getStringByKey&&localization->getStringByKey(owner,"MadMikeMarketRandomJewels",text.data(),static_cast<unsigned>(text.size()),nullptr)==Localization::Result::Success)return text.data();
    return "Random Jewels";
}
void Error(const std::exception& error) {owner->LogWarn(("Curator Market: "+std::string(error.what())).c_str());}
std::filesystem::path StatePath(bool hc) {return dataDirectory/L"market-state"/(hc?L"hardcore.market":L"softcore.market");}
std::span<const unsigned char> Resource(unsigned id) {
    HMODULE module{};if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&Resource),&module))return {};
    const auto r=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));if(!r)return {};
    const auto size=SizeofResource(module,r);const auto* bytes=static_cast<const unsigned char*>(LockResource(LoadResource(module,r)));return bytes?std::span(bytes,size):std::span<const unsigned char>{};
}
bool HeaderMode(std::span<const unsigned char> bytes,std::string_view name,bool& hc) {
    if(bytes.size()<8||name.empty())return false;
    std::uint32_t magic{},version{};std::memcpy(&magic,bytes.data(),4);std::memcpy(&version,bytes.data()+4,4);
    if(magic!=0xaa55aa55u)return false;
    const bool extended=version==0x44520005u||version==0x44520006u;
    if(!extended&&(version<92||version>105))return false;
    const bool modern=extended||version>=104;
    const std::size_t offset=modern?0x12b:version>=98?0x10b:0x14,capacity=modern?96:version>=98?60:16,flags=modern?0x14:0x24;
    if(name.size()>=capacity||bytes.size()<offset+capacity||bytes.size()<=flags
        ||std::memcmp(bytes.data()+offset,name.data(),name.size())||bytes[offset+name.size()]!=0)return false;
    hc=(bytes[flags]&4)!=0;return true;
}
bool SavedMode(const std::filesystem::path& base,const std::filesystem::path& relative,const std::filesystem::path& active,const std::filesystem::path& filename,std::string_view name,bool& hc) {
    // D2R installations can resolve a declared savepath below either Saved Games
    // or its mods child. Inspect only this mod's exact current-character files.
    const auto suffix=relative.empty()?active:relative;
    const std::array candidates{base/L"mods"/suffix/filename,base/suffix/filename};
    bool found=false,verifiedHardcore=false;
    for(unsigned i=0;i<candidates.size();++i) {
        if(i&&candidates[i].lexically_normal()==candidates[0].lexically_normal())continue;
        std::ifstream input(candidates[i],std::ios::binary);std::array<unsigned char,0x18b> header{};input.read(reinterpret_cast<char*>(header.data()),header.size());
        bool candidateMode=false;if(!HeaderMode(std::span(header).first(static_cast<std::size_t>(input.gcount())),name,candidateMode))continue;
        if(found&&candidateMode!=verifiedHardcore)return false;found=true;verifiedHardcore=candidateMode;
    }
    if(found)hc=verifiedHardcore;return found;
}
bool Identity(std::string& name,bool& hc) {
    // The local-player function and unit layout already have retained witnesses.
    // Read only the bounded PlayerData name, then verify the exact active-mod save header.
    void* data{};std::array<char,16> raw{};auto* unit=LocalUnit();Head head{};
    if(!Read(unit,0,head)||head.type!=0||!Read(unit,0x10,data)||!Read(data,0,raw)||!raw[0]||std::find(raw.begin(),raw.end(),'\0')==raw.end())return false;
    name=raw.data();if(name.size()>16||name.find_first_of("\\/:*?\"<>|")!=std::string::npos||name=="."||name=="..")return false;
    for(unsigned char c:name)if(c<32)return false;
    const auto wide=std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(name.data()),name.size()));
    PWSTR known{};if(SHGetKnownFolderPath(FOLDERID_SavedGames,0,nullptr,&known)!=S_OK)return false;
    const auto base=std::filesystem::path(known)/L"Diablo II Resurrected";CoTaskMemFree(known);
    return SavedMode(base,declaredSavePath,modDirectory.filename(),wide.wstring()+L".d2s",name,hc); // Never guess Softcore or inspect another mod's character.
}
bool InRange() {
    WorldPoint player{},npc{};return gameActive.load()&&offline&&offline()&&town.load()&&ScrapRuntime::currentTown.load()==town.load()
        &&UnitPoint(LocalUnit(),player)&&IsMerchant(clientUnit(npcId.load(),1))&&UnitPoint(clientUnit(npcId.load(),1),npc)
        &&std::abs(player.x-npc.x)<=12&&std::abs(player.y-npc.y)<=12;
}
bool IsOpen() {
    Panels::PanelInfo info{};info.structSize=Panels::PanelInfoSize;return ready.load()&&opened.load()&&panels->getPanelInfo(owner,panel,&info)==Panels::Result::Success&&info.presentationState==Panels::PresentationState::Open;
}
std::vector<Items::ItemInfo> ReadItems(PlayerHandle player,unsigned mask) {
    std::vector<Items::ItemInfo> result;result.reserve(4096);
    const Inventory::ItemFilter filter{.structSize=Inventory::ItemFilterSize,.containerMask=mask};
    if(inventory->forEachInventoryItem(owner,player,&filter,ScrapRuntime::Collect,&result)!=Inventory::Result::Success)throw std::runtime_error("Could not read the authoritative inventory.");return result;
}
int ProbePage(PlayerHandle player,Inventory::PageRegistrationHandle page) {
    Items::ItemCreateSpec spec{};spec.structSize=Items::ItemCreateSpecSize;PackItemCode("key",spec.code);spec.quality=Items::Quality::Normal;spec.qualityRecordId=Items::RandomQualityRecord;
    spec.itemLevel=1;spec.quantity=1;spec.durability=Items::DefaultValue;spec.stateFlags=Items::ItemStateIdentified;
    spec.destination={.structSize=Items::ItemDestinationSize,.container=Items::ItemContainer::CustomPage,.placement=Items::Placement::Automatic,.customPageHandle=page};
    ItemHandle handle{};if(items->createItem(owner,player,&spec,&handle)!=Items::Result::Success||!handle)throw std::runtime_error("Could not verify the owned Market page.");
    Items::ItemInfo info{};info.structSize=Items::ItemInfoSize;
    const bool valid=items->getItemInfo(owner,handle,&info)==Items::Result::Success&&info.code==spec.code&&info.container==Items::ItemContainer::CustomPage&&info.inventoryPage>=6&&info.inventoryPage<=252;
    if(items->destroyItem(owner,player,handle,Items::SocketedItemPolicy::RejectIfNotEmpty)!=Items::Result::Success||!valid)throw std::runtime_error("Market page verification failed; no trade was authorized.");return info.inventoryPage;
}
const Items::ItemInfo* Find(const std::vector<Items::ItemInfo>& world,const Market::Fingerprint& f,int index) {
    const Items::ItemInfo* result=nullptr;
    for(const auto& item:world)if(item.container==Items::ItemContainer::CustomPage&&item.inventoryPage==index&&Fingerprint(item)==f){if(result)throw std::runtime_error("Ambiguous escrow identity; the original items were retained.");result=&item;}return result;
}
#include "market_projection.h"
const Items::ItemInfo* SaleInput(const std::vector<Items::ItemInfo>& world,const Market::Listing& listing) {
    if(const auto* escrow=Find(world,listing.item,escrowIndex))return escrow;
    if(!listing.player||!listing.item.generation||(listing.status!="sold"&&listing.status!="claiming"))return nullptr;
    const Items::ItemInfo* retained=nullptr;
    for(const auto& item:world)if(item.container==Items::ItemContainer::Inventory&&Fingerprint(item)==listing.item){if(retained)throw std::runtime_error("Ambiguous returned sale item; no payment was created.");retained=&item;}
    return retained;
}
void EnsurePages(PlayerHandle actor,std::uint64_t game) {
    if(pageGame==game)return;
    if(!ScrapRuntime::nextClientPlace.load())throw std::runtime_error("Market needs its validated client page routing before using saved escrow.");
    stockIndex=ProbePage(actor,stockPage);escrowIndex=ProbePage(actor,escrowPage);
    if(stockIndex==escrowIndex||stockIndex==ScrapRuntime::observedPage.load()||escrowIndex==ScrapRuntime::observedPage.load())throw std::runtime_error("Market page ownership could not be separated.");pageGame=game;
}
Items::ItemCreateSpec Spec(const Market::Entry& e,const Market::Listing& l) {
    Items::ItemCreateSpec s{};s.structSize=Items::ItemCreateSpecSize;s.code=e.code;s.quality=static_cast<Items::Quality>(e.quality);s.qualityRecordId=e.record<0?Items::RandomQualityRecord:static_cast<unsigned>(e.record);
    if(e.quality==7)s.flags=Items::ItemCreateFlagBit(Items::ItemCreateFlag::AllowDuplicateUnique);
    s.itemLevel=e.level;s.quantity=Items::DefaultValue;s.durability=Items::DefaultValue;
    if(const auto b=generationRules.bases.find(e.code);b!=generationRules.bases.end()&&b->second.stackable
        &&(l.item.code||l.bundleUnit||generationRules.Commodity(e)))s.quantity=l.item.code?l.item.quantity:1;
    // Let D2R establish a valid seed pair on first preparation. Later visits use
    // the actual retained native identity, never two unrelated catalog RNG values.
    if(l.item.code){s.seedMode=Items::SeedMode::Deterministic;s.generationSeed=l.item.generation;s.itemSeed=l.item.seed;}
    s.stateFlags=Items::ItemStateIdentified|(e.ethereal?Items::ItemStateEthereal:0u);s.socketCount=e.sockets;
    for(unsigned i=0;i<e.prefixes.size();++i)s.prefixIds[i]=e.prefixes[i];for(unsigned i=0;i<e.suffixes.size();++i)s.suffixIds[i]=e.suffixes[i];
    if(e.kind=="runeword") {const auto& p=l.completed;s.code=p.code;s.quality=static_cast<Items::Quality>(p.quality);s.itemLevel=p.level;s.stateFlags=p.flags;s.socketCount=p.sockets;
        s.seedMode=p.proof.empty()?Items::SeedMode::Random:Items::SeedMode::Deterministic;s.generationSeed=p.proof.empty()?0:p.generation;s.itemSeed=p.proof.empty()?0:p.seed;}
    s.destination={.structSize=Items::ItemDestinationSize,.container=Items::ItemContainer::CustomPage,.placement=Items::Placement::Automatic,.customPageHandle=stockPage};return s;
}
double RollFraction(const Market::Entry& e,ItemHandle item) {
    std::array<Items::ItemStatValue,512> values{};Items::ItemDetails details{};details.structSize=Items::ItemDetailsSize;
    if(items->getItemDetails(owner,item,&details,values.data(),static_cast<unsigned>(values.size()))!=Items::Result::Success||details.statCount>values.size())return .5;
    double total=0;unsigned count=0;
    for(const auto& criterion:e.criteria)if(criterion.high>criterion.low){double value=0;bool found=false;for(unsigned i=0;i<details.statCount;++i)if(values[i].statId==criterion.stat&&values[i].layer==0){value+=values[i].value;found=true;}
        if(found){value/=static_cast<double>(1ull<<criterion.shift);total+=std::clamp((value-criterion.low)/(criterion.high-criterion.low),0.0,1.0);++count;}}
    return count?total/count:.5;
}
std::string Condition(const Items::ItemInfo& item,bool runeword=false,bool perfect=false) {
    const char* qualities[]{"","Inferior","Normal","Superior","Magic","Set","Rare","Unique","Crafted"};
    std::string text=L(qualities[std::min(static_cast<unsigned>(item.quality),8u)]);
    if(runeword)text+=", "+std::string(L("Runeword"));
    if(perfect)text+=" / "+std::string(L("Perfect"));
    if(item.stateFlags&Items::ItemStateEthereal)text+=" / "+std::string(L("Ethereal"));if(item.socketCount)text+=" / "+std::to_string(item.socketCount)+" "+L("Sockets");return text;
}
bool IsRuneword(const Items::ItemInfo& item,const Market::Entry* entry) {
    if(MarketEligibility::Definitions::NeedsIdentification(static_cast<unsigned>(item.quality))&&!(item.stateFlags&Items::ItemStateIdentified))return false;
    if(entry&&entry->kind=="runeword")return true;if(!item.handle)return false;
    Items::ItemDetails detail{};detail.structSize=Items::ItemDetailsSize;
    return items->getItemDetails(owner,item.handle,&detail,nullptr,0)==Items::Result::Success&&(detail.flags&Items::ItemDetailRuneword)!=0;
}
bool SearchMatches(const MarketSearch::Query& query,std::string_view name,const Items::ItemInfo& item,const Market::Entry* entry,std::string_view condition,bool actualRuneword=false,unsigned bundleCount=1) {
    const auto display=displayItems.find(item.code);
    const bool nativeOrCompleted=item.handle||(entry&&entry->kind=="runeword");
    std::string searchableCondition(condition);if(bundleCount>1)searchableCondition+=" pack packs bundle bundles "+std::to_string(bundleCount);
    const MarketSearch::Candidate candidate{item.code,static_cast<unsigned>(item.quality),nativeOrCompleted?item.socketCount:entry?entry->sockets:0u,
        nativeOrCompleted?(item.stateFlags&Items::ItemStateEthereal)!=0:entry&&entry->ethereal,actualRuneword||(entry&&entry->kind=="runeword"),name,display==displayItems.end()?std::string_view{}:display->second.name,searchableCondition};
    return MarketSearch::Matches(searchIndex,query,candidate);
}
bool Sunder(const Items::ItemInfo& item,bool unreadableIsExcluded=true) {
    if(!traits.charms.contains(item.code))return false;if(traits.Sunder(item))return true;
    std::array<Items::ItemStatValue,512> values{};Items::ItemDetails detail{};detail.structSize=Items::ItemDetailsSize;
    if(items->getItemDetails(owner,item.handle,&detail,values.data(),static_cast<unsigned>(values.size()))!=Items::Result::Success||detail.statCount>values.size())return unreadableIsExcluded;
    return traits.Sunder(item,std::span(values).first(detail.statCount));
}
bool Eligible(const Items::ItemInfo& item,bool buy=false) {
    return eligibility.Allowed(item,declaredMaterials,buy)&&!Sunder(item);
}
bool Unidentified(const Items::ItemInfo& item) {
    return MarketEligibility::Definitions::NeedsIdentification(static_cast<unsigned>(item.quality))&&!(item.stateFlags&Items::ItemStateIdentified);
}
bool Perfect(const Items::ItemInfo& item,bool runeword=false) {
    if(!item.handle||Unidentified(item))return false;
    std::array<Items::ItemStatValue,512> values{};Items::ItemDetails detail{};detail.structSize=Items::ItemDetailsSize;
    bool perfect=false;
    if(items->getItemDetails(owner,item.handle,&detail,values.data(),static_cast<unsigned>(values.size()))==Items::Result::Success&&detail.statCount<=values.size()){
        const auto recipe=runeword?MarketCompletedNative::Identify(items,item.handle):-1;
        if(!runeword||recipe>=0)perfect=traits.Perfect(item,recipe,std::span(values).first(detail.statCount));
    }return perfect;
}
std::string ActualCondition(const Items::ItemInfo& item,const Market::Entry* entry=nullptr) {
    if(Unidentified(item))return Condition(item);
    const bool runeword=IsRuneword(item,entry);return Condition(item,runeword,Perfect(item,runeword));
}
void WithdrawIneligibleSales(Market::State& state,const std::vector<Items::ItemInfo>& world) {
    // Stop prohibited pending sales before Advance. Never strand or destroy the
    // original escrow; already sold/claiming history keeps its recovery path.
    for(auto& listing:state.listings)if(listing.player&&(listing.status=="active"||listing.status=="listing")) {
        Items::ItemInfo metadata{};metadata.code=listing.item.code;metadata.quality=static_cast<Items::Quality>(listing.item.quality);metadata.qualityRecordId=listing.item.record;
        const auto* original=Find(world,listing.item,escrowIndex);
        const bool unknown=listing.itemFlags==UINT32_MAX;if(original)listing.itemFlags=original->stateFlags;
        metadata.stateFlags=listing.itemFlags==UINT32_MAX?Items::ItemStateIdentified:listing.itemFlags;
        if(!eligibility.Allowed(metadata,declaredMaterials)||traits.Sunder(metadata)||(original&&Sunder(*original,false))){listing.status="expired";listing.saleAt=0;listing.fair=0;continue;}
        if(MarketEligibility::Definitions::NeedsIdentification(listing.item.quality)&&listing.itemFlags==UINT32_MAX){listing.saleAt=0;continue;}
        if(unknown&&original&&listing.status=="active"&&!listing.saleAt&&listing.fair>0){
            // A legacy listing paused while another character was loaded can
            // resume once its actual identified escrow is verified. Keep its
            // original creation/expiry and exact payment, never extend its life.
            auto scheduledSale=listing;std::mt19937_64 random(state.seed^listing.id);
            Market::ScheduleSale(scheduledSale,catalog,settings,std::max(Market::Now(),state.lastTime),random);
            if(scheduledSale.saleAt&&scheduledSale.saleAt<=listing.expires)listing.saleAt=scheduledSale.saleAt;
        }
    }
}
const Market::Entry* Match(const Items::ItemInfo& item) {
    if(Unidentified(item))return nullptr;
    Items::ItemDetails details{};details.structSize=Items::ItemDetailsSize;
    if(items->getItemDetails(owner,item.handle,&details,nullptr,0)==Items::Result::Success&&(details.flags&Items::ItemDetailRuneword)){
        const auto id=MarketCompletedNative::Identify(items,item.handle);
        for(const auto& entry:catalog.entries)if(entry.kind=="runeword"&&entry.runeword==id)return &entry;
        return nullptr;
    }
    const Market::Entry* best=nullptr;unsigned specificity=0;
    for(const auto& entry:catalog.entries)if(!entry.bundleOnly&&entry.kind!="runeword"&&entry.code==item.code&&entry.quality==static_cast<unsigned>(item.quality)) {
        if(entry.record>=0&&entry.record!=item.qualityRecordId)continue;
        if(entry.kind=="base"&&(entry.sockets!=item.socketCount||entry.ethereal!=((item.stateFlags&Items::ItemStateEthereal)!=0)))continue;
        bool matches=true;for(unsigned i=0;i<entry.prefixes.size();++i)if(std::find(std::begin(item.prefixIds),std::end(item.prefixIds),entry.prefixes[i])==std::end(item.prefixIds))matches=false;
        for(unsigned i=0;i<entry.suffixes.size();++i)if(std::find(std::begin(item.suffixIds),std::end(item.suffixIds),entry.suffixes[i])==std::end(item.suffixIds))matches=false;
        if(matches){const auto score=static_cast<unsigned>(entry.prefixes.size()+entry.suffixes.size());if(!best||score>specificity){best=&entry;specificity=score;}if(entry.record>=0)return &entry;}
    }
    return best;
}
struct UnsupportedOffer:std::runtime_error {using std::runtime_error::runtime_error;bool completedBackend{};};
std::vector<Market::Payment> OfferPayment(double value,std::mt19937_64& random,std::uint32_t code,unsigned maxItems=60) {
    try {return Market::MakePayment(catalog,value,random,code,maxItems);}
    catch(const Market::PaymentUnavailable& error){throw UnsupportedOffer(error.what());}
}
void DisableCompletedOffers(Market::State& state) {
    completedSessionFailed=true;
    for(auto& entry:catalog.entries)if(entry.kind=="runeword")entry.offerable=false;
    for(auto& offer:state.listings)if(!offer.player&&offer.status=="available")if(const auto* entry=Market::FindEntry(catalog,offer.entry);entry&&entry->kind=="runeword")offer.status="expired";
    state.nextRefresh=0;
}
void AssignCompleted(Market::State& state) {
    for(auto& listing:state.listings)if(!listing.player&&listing.status=="available")if(const auto* entry=Market::FindEntry(catalog,listing.entry);entry&&entry->kind=="runeword") {
        const auto recipe=completedDefinitions.recipes.find(static_cast<unsigned>(entry->runeword));
        if(recipe==completedDefinitions.recipes.end())throw std::runtime_error("Completed offer recipe definitions changed.");
        if(!listing.completed.code)listing.completed=MarketCompleted::Select(completedDefinitions,recipe->second,state.seed^listing.id^(static_cast<std::uint64_t>(listing.generation)<<32)^listing.seed);
        if(!MarketCompleted::Valid(completedDefinitions,recipe->second,listing.completed))throw std::runtime_error("Saved completed offer base is no longer eligible.");
    }
}
double FairValue(const Market::Entry* entry,const Items::ItemInfo& item,bool automatic=true,const Market::CompletedPlan* known=nullptr) {
    if(Unidentified(item)||(automatic&&!Eligible(item)))return 0;
    if(!entry||(automatic&&!entry->automaticQuote))return 0;
    if(entry->kind!="runeword")return Market::Price(*entry,RollFraction(*entry,item.handle));
    const auto recipe=completedDefinitions.recipes.find(static_cast<unsigned>(entry->runeword));if(recipe==completedDefinitions.recipes.end())return 0;
    const Market::CompletedPlan plan{item.code,static_cast<unsigned>(item.quality),item.itemLevel,item.stateFlags,item.socketCount,0,0,{}};
    if(!MarketCompleted::Valid(completedDefinitions,recipe->second,plan))return 0;
    unsigned staffmods{};try{MarketCompletedNative::Proof(items,item.handle,recipe->first,staffmods);}catch(...){return 0;}
    return MarketCompleted::ComponentPrice(catalog,completedDefinitions,recipe->second,plan,RollFraction(*entry,item.handle),known?known->staffmods:0u);
}
bool GeneratedLegal(const Items::ItemInfo& item,const Items::ItemCreateSpec& spec,const Market::Entry& entry) {
    unsigned limit=0;
    if(item.socketCount&&(!itemRules||!itemRules->getMaxSockets||itemRules->getMaxSockets(owner,item.handle,&limit)!=GameRules::Result::Success))return false;
    if(!generationRules.Actual(item,spec,entry,limit)||!MarketJewelPacks::ExactAffixes(entry,item))return false;
    if(!generationRules.ChargeLimits(item).empty()){
        std::array<Items::ItemStatValue,512> values{};Items::ItemDetails detail{};detail.structSize=Items::ItemDetailsSize;
        if(items->getItemDetails(owner,item.handle,&detail,values.data(),static_cast<unsigned>(values.size()))!=Items::Result::Success||detail.statCount>values.size()
            ||!generationRules.ChargeLayers(item,std::span(values).first(detail.statCount)))return false;
    }return true;
}
bool JunkRolls(const Market::Entry& entry,const Items::ItemInfo& item) {
    if(!entry.junkJewel||entry.junkRollBounds.empty())return true;
    std::array<Items::ItemStatValue,512> values{};Items::ItemDetails detail{};detail.structSize=Items::ItemDetailsSize;
    return items->getItemDetails(owner,item.handle,&detail,values.data(),static_cast<unsigned>(values.size()))==Items::Result::Success
        &&detail.statCount<=values.size()&&MarketJewelPacks::WorthlessRolls(entry,std::span(values).first(detail.statCount));
}
void RejectCreated(PlayerHandle player,ItemHandle handle,Market::Listing& listing,const Items::ItemInfo* item=nullptr) {
    if(items->destroyItem(owner,player,handle,Items::SocketedItemPolicy::RejectIfNotEmpty)!=Items::Result::Success){
        if(item)listing.item=Fingerprint(*item);stockFault=true;throw std::runtime_error("Rejected Market stock could not be reclaimed; Market is blocked.");
    }
}
Items::ItemInfo FullyRepaired(PlayerHandle player,const Items::ItemInfo& before) {
    if(before.maximumDurability<=0)return before;
    if(before.durability<0||before.durability>before.maximumDurability)throw std::runtime_error("Invalid Market offer durability; no trade was authorized.");
    if(before.durability==before.maximumDurability)return before;
    if(before.container!=Items::ItemContainer::CustomPage||before.inventoryPage!=stockIndex||!before.handle)
        throw std::runtime_error("Market can repair only its own temporary offer stock.");
    Items::ItemEdit edit{};edit.structSize=Items::ItemEditSize;edit.fields=static_cast<unsigned>(Items::EditField::Durability);edit.durability=static_cast<unsigned>(before.maximumDurability);
    if(!items->editItem||items->editItem(owner,player,before.handle,&edit)!=Items::Result::Success)
        throw std::runtime_error("Could not fully repair the Market offer; no trade was authorized.");
    Items::ItemInfo after{};after.structSize=Items::ItemInfoSize;
    if(items->getItemInfo(owner,before.handle,&after)!=Items::Result::Success||after.handle!=before.handle
        ||after.runtimeId!=before.runtimeId||after.classId!=before.classId||Fingerprint(after)!=Fingerprint(before)
        ||after.container!=before.container||after.inventoryPage!=before.inventoryPage||after.stateFlags!=before.stateFlags
        ||after.socketCount!=before.socketCount||after.maximumDurability!=before.maximumDurability||after.durability!=after.maximumDurability)
        throw std::runtime_error("Repaired Market offer verification failed; no trade was authorized.");
    return after;
}
unsigned WeaponStackLimit(const Items::ItemInfo& item) {
    const auto base=generationRules.bases.find(item.code);
    if(base==generationRules.bases.end()||!base->second.equipment||!base->second.stackable)return 0;
    unsigned limit{};
    if(!item.handle||!itemRules||!itemRules->getTotalMaxStack||itemRules->getTotalMaxStack(owner,item.handle,&limit)!=GameRules::Result::Success||!limit||limit>INT32_MAX)
        throw std::runtime_error("The weapon's native stack limit could not be verified.");
    return limit;
}
Items::ItemInfo FullyStocked(PlayerHandle player,const Items::ItemInfo& before,Market::Fingerprint& journal) {
    auto item=FullyRepaired(player,before);const auto maximum=WeaponStackLimit(item);
    if(!maximum||item.quantity==static_cast<int>(maximum))return item;
    if(item.quantity<1||item.quantity>static_cast<int>(maximum)||item.container!=Items::ItemContainer::CustomPage||item.inventoryPage!=stockIndex)
        throw std::runtime_error("Only valid owned weapon stock can be filled.");
    Items::ItemEdit edit{};edit.structSize=Items::ItemEditSize;edit.fields=static_cast<unsigned>(Items::EditField::Quantity);edit.quantity=maximum;
    const auto result=items->editItem?items->editItem(owner,player,item.handle,&edit):Items::Result::Unsupported;
    if(result==Items::Result::Success){journal=Fingerprint(item);journal.quantity=maximum;}
    Items::ItemInfo after{};after.structSize=Items::ItemInfoSize;
    const bool read=items->getItemInfo(owner,item.handle,&after)==Items::Result::Success;
    auto identity=read?Fingerprint(after):Market::Fingerprint{};identity.quantity=Fingerprint(item).quantity;
    const bool same=read&&after.handle==item.handle&&after.runtimeId==item.runtimeId&&after.classId==item.classId&&identity==Fingerprint(item)
        &&after.container==item.container&&after.inventoryPage==item.inventoryPage&&after.stateFlags==item.stateFlags&&after.socketCount==item.socketCount
        &&after.durability==item.durability&&after.maximumDurability==item.maximumDurability;
    // Keep an exact cleanup identity even if the SDK reports a partial quantity edit.
    if(same&&after.quantity>0)journal=Fingerprint(after);
    if(result!=Items::Result::Success||!same||after.quantity!=static_cast<int>(maximum))throw std::runtime_error("The full weapon quantity could not be verified; no trade was authorized.");
    return after;
}
Items::ItemInfo PrepareUnit(PlayerHandle player,Market::Listing& listing,std::vector<Items::ItemInfo>& world) {
    if(listing.player||listing.status!="available")throw std::runtime_error("Only available generated offers can be prepared.");
    const auto* entry=Market::FindEntry(catalog,listing.entry);if(!entry)throw std::runtime_error("Missing offer definition.");
    if(!eligibility.Offer(*entry,declaredMaterials)||!generationRules.Offer(*entry))throw UnsupportedOffer("Market withdrew an ineligible item definition.");
    if(listing.item.code)if(const auto* found=Find(world,listing.item,stockIndex)){
        if(!Eligible(*found,true))throw std::runtime_error("The retained offer is no longer eligible for purchase.");
        if(entry->kind!="runeword"&&(!GeneratedLegal(*found,Spec(*entry,listing),*entry)||!JunkRolls(*entry,*found)))throw UnsupportedOffer("The retained item no longer satisfies generation rules.");
        const auto repaired=FullyStocked(player,*found,listing.item);
        for(auto& stored:world)if(stored.handle==repaired.handle){stored=repaired;break;}
        listing.condition=ActualCondition(repaired,entry);return repaired;
    }
    if(entry->kind=="runeword") {const auto recipe=completedDefinitions.recipes.find(static_cast<unsigned>(entry->runeword));
        if(!MarketCompletedNative::verified||recipe==completedDefinitions.recipes.end()||!MarketCompleted::Valid(completedDefinitions,recipe->second,listing.completed))throw UnsupportedOffer("Completed runeword construction is unavailable for "+listing.entry+".");}
    for(unsigned attempt=0;;++attempt) {
    const auto spec=Spec(*entry,listing);ItemHandle handle{};
    const auto created=items->createItem(owner,player,&spec,&handle);
    if(created==Items::Result::Unsupported)throw UnsupportedOffer("Market withdrew unsupported offer "+listing.entry+" (code "+Market::CodeText(spec.code)+"); its valuation definition was retained.");
    if(created!=Items::Result::Success||!handle)throw std::runtime_error("Could not prepare offer "+listing.entry+" (code "+Market::CodeText(spec.code)+", SDK result "+std::to_string(static_cast<unsigned>(created))+").");
    Items::ItemInfo item{};item.structSize=Items::ItemInfoSize;
    if(items->getItemInfo(owner,handle,&item)!=Items::Result::Success||item.container!=Items::ItemContainer::CustomPage||item.inventoryPage!=stockIndex
        ||item.code!=spec.code||item.quality!=spec.quality||(entry->record>=0&&item.qualityRecordId!=entry->record)
        ||(entry->kind!="runeword"&&listing.item.code&&Fingerprint(item)!=listing.item)) {
        RejectCreated(player,handle,listing,item.handle?&item:nullptr);
        throw std::runtime_error("Prepared offer identity did not match; the offer is unavailable.");
    }
    if(!Eligible(item,true)||!GeneratedLegal(item,spec,*entry)) {
        RejectCreated(player,handle,listing,&item);
        throw UnsupportedOffer("Market withdrew an item that failed native generation validation; its valuation definition was retained.");
    }
    if(entry->junkJewel&&!JunkRolls(*entry,item)) {
        RejectCreated(player,handle,listing,&item);
        if(!listing.item.code&&attempt<127)continue;
        throw UnsupportedOffer("A random jewel could not satisfy the worthless-roll limits.");
    }
    if(entry->kind=="runeword") {
        MarketCompletedNative::owned.push_back({item,{},{}});
        try {const auto& recipe=completedDefinitions.recipes.at(static_cast<unsigned>(entry->runeword));
            MarketCompletedNative::Build(items,player,recipe,listing.completed,MarketCompletedNative::owned.back(),stockPage,stockIndex);
            item=MarketCompletedNative::Info(items,handle);
            if(listing.item.code&&Fingerprint(item)!=listing.item)throw std::runtime_error("Completed offer seed identity changed.");
        }catch(const std::exception& error){UnsupportedOffer failure("Completed offer "+listing.entry+" was withdrawn: "+error.what());failure.completedBackend=true;throw failure;}
    }
    // Record the exact identity first so TemporaryStock can reclaim it even if
    // a repair or its verification fails before the offer is displayed.
    listing.item=Fingerprint(item);item=FullyStocked(player,item,listing.item);
    listing.itemFlags=item.stateFlags;listing.condition=ActualCondition(item,entry);
    if(listing.payment.empty()) {const auto* priced=Match(item);if(!priced)priced=entry;listing.fair=FairValue(priced,item,false,&listing.completed);if(listing.fair<=0)throw std::runtime_error("Completed offer valuation could not be verified.");std::mt19937_64 random(listing.id^listing.seed);if(!listing.bundleUnit)listing.payment=OfferPayment(listing.fair*listing.seller,random,item.code);}
    world.push_back(item);return item;
    }
}
Items::ItemInfo PrepareOffer(PlayerHandle player,Market::Listing& listing,std::vector<Items::ItemInfo>& world) {
    if(listing.status!="available")throw std::runtime_error("This offer needs purchase recovery; no items were recreated.");
    if(listing.bundleCount==1)return PrepareUnit(player,listing,world);
    const auto* entry=Market::FindEntry(catalog,listing.entry);
    if(!entry||(!Market::RandomJewels(listing)&&!generationRules.Commodity(*entry))||listing.bundleCount>Market::MaxBundleCount||listing.bundleCount<2||listing.bundleItems.size()!=listing.bundleCount-1)throw UnsupportedOffer("Invalid item bundle.");
    Items::ItemInfo first{};double lotFair=0;std::vector<Market::Fingerprint> seen;
    for(unsigned i=0;i<listing.bundleCount;++i){const auto* member=MarketJewelPacks::Member(catalog,listing,i);
        if(!member||!member->offerable||!generationRules.Offer(*member))throw UnsupportedOffer("Unqualified bundle member.");
        auto unit=listing;unit.entry=member->id;unit.bundleCount=1;unit.bundleItems.clear();unit.bundleEntries.clear();unit.bundleUnit=true;unit.item=i?listing.bundleItems[i-1]:listing.item;
        Items::ItemInfo actual{};try{actual=PrepareUnit(player,unit,world);}catch(...){if(i)listing.bundleItems[i-1]=unit.item;else listing.item=unit.item;throw;}
        if(i)listing.bundleItems[i-1]=unit.item;else{listing.item=unit.item;listing.itemFlags=unit.itemFlags;listing.condition=unit.condition;first=actual;}
        lotFair+=FairValue(member,actual,false);
        if(unit.item.quantity!=1||std::find(seen.begin(),seen.end(),unit.item)!=seen.end())throw UnsupportedOffer("Bundle units did not have distinct, exact one-item identities.");seen.push_back(unit.item);
    }
    if(listing.payment.empty()){listing.fair=lotFair;std::mt19937_64 random(listing.id^listing.seed);listing.payment=OfferPayment(listing.fair*listing.seller,random,first.code,std::min(60u,64u-listing.bundleCount));}
    unsigned operations=listing.bundleCount;for(const auto& p:listing.payment)operations+=p.quantity;
    if(operations>64)throw UnsupportedOffer("Bundle payment exceeds one atomic trade.");
    return first;
}
struct GraphicRead {const Items::ItemInfo& expected;int index{-1};};
void __cdecl CaptureGraphic(const PluginContext*,void* unit,void* token) noexcept {
    auto& result=*static_cast<GraphicRead*>(token);Head head{};void* data{};unsigned char index{};
    if(Read(unit,0,head)&&head.type==4&&head.id==result.expected.runtimeId&&head.classId==result.expected.classId
        &&Read(unit,0x10,data)&&Read(data,0x5e,index)&&index<6)result.index=index;
}
int Graphic(const Items::ItemInfo& item) noexcept {
    if(!item.handle||!items||!items->editNativeItem)return -1;GraphicRead read{item};
    return items->editNativeItem(owner,item.handle,CaptureGraphic,&read)==Items::Result::Success?read.index:-1;
}
void CapturePreview(Row& row) {
    if(!row.item.handle||Unidentified(row.item))return;
    row.maximumQuantity=WeaponStackLimit(row.item);
    std::array<Items::ItemStatValue,512> values{};Items::ItemDetails details{};details.structSize=Items::ItemDetailsSize;
    if(items->getItemDetails(owner,row.item.handle,&details,values.data(),static_cast<unsigned>(values.size()))!=Items::Result::Success||details.statCount>values.size())return;
    const auto& item=row.item;auto& p=row.preview;p.structSize=Items::ItemPreviewSpecSize;p.code=item.code;p.quality=item.quality;
    p.qualityRecordId=item.quality==Items::Quality::Unique||item.quality==Items::Quality::Set?static_cast<unsigned>(item.qualityRecordId):Items::RandomQualityRecord;
    const auto runeword=(details.flags&Items::ItemDetailRuneword)?MarketCompletedNative::Identify(items,item.handle):-1;
    p.runewordRecordId=runeword>=0?static_cast<unsigned>(runeword):Items::RandomQualityRecord;
    p.itemLevel=std::clamp(item.itemLevel,1u,99u);p.stateFlags=item.stateFlags;p.socketCount=item.socketCount;
    if(item.quality==Items::Quality::Magic||item.quality==Items::Quality::Rare||item.quality==Items::Quality::Crafted)
        for(unsigned i=0;i<3;++i){p.prefixIds[i]=item.prefixIds[i]>catalog.suffixCount?item.prefixIds[i]-catalog.suffixCount:0;p.suffixIds[i]=item.suffixIds[i];}
    std::map<std::pair<unsigned,unsigned>,std::int64_t> totals;
    for(unsigned i=0;i<details.statCount;++i)totals[{values[i].statId,values[i].layer}]+=values[i].value;
    if(totals.size()>Items::MaxItemPreviewStats)return;
    for(const auto& [key,value]:totals){if(value<INT32_MIN||value>INT32_MAX)return;row.previewStats.push_back({key.first,key.second,static_cast<int>(value)});}
    row.previewValid=item.quality!=Items::Quality::Inferior;
}
#include "market_snapshots.h"
bool ClearTemporaryStock(PlayerHandle player,const Market::State& state) noexcept {
    try {
        if(!MarketCompletedNative::Cleanup(items,player,stockIndex,&state)){
            stockFault=true;owner->LogError("Curator Market: unresolved runeword stock retained; cleanup and record compaction stopped.");return false;
        }
        for(const auto& item:ReadItems(player,Items::ContainerBit(Items::ItemContainer::CustomPage))) {
            if(item.inventoryPage!=stockIndex)continue;const auto identity=Fingerprint(item);
            const bool generated=!Market::ProtectedTemporary(state,identity)&&std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& listing){
                return !listing.player&&listing.owner.empty()&&(listing.status=="available"||listing.status=="expired")&&Market::Owns(listing,identity);
            });
            if(generated&&items->destroyItem(owner,player,item.handle,Items::SocketedItemPolicy::RejectIfNotEmpty)!=Items::Result::Success)stockFault=true;
        }
    }catch(...){stockFault=true;}
    if(stockFault)owner->LogError("Curator Market: temporary stock cleanup failed; Market is blocked to prevent retaining generated offers in the character save.");
    return !stockFault.load();
}
struct TemporaryStock {
    PlayerHandle player;Market::State& state;bool done{};
    bool Clear() noexcept {if(done)return !stockFault.load();done=true;return ClearTemporaryStock(player,state);}
    ~TemporaryStock(){Clear();}
};
bool Move(PlayerHandle player,const Items::ItemInfo& item,Items::ItemContainer destination,Inventory::PageRegistrationHandle page=0) {
    if(destination==Items::ItemContainer::CustomPage&&page==escrowPage){if(!TrackEscrow(item,true))return false;}
    else UntrackEscrow(item.runtimeId);
    Items::ExistingItemOperation op{};op.structSize=Items::ExistingItemOperationSize;op.kind=Items::ExistingItemOperationKind::Move;op.item=item.handle;
    op.move.destination={.structSize=Items::ItemDestinationSize,.container=destination,.placement=Items::Placement::Automatic,.customPageHandle=page};
    const Items::ExistingItemTransaction transaction{.structSize=Items::ExistingItemTransactionSize,.player=player,.operationCount=1,.operations=&op};
    Items::ExistingItemTransactionResult result{};result.structSize=Items::ExistingItemTransactionResultSize;
    const bool success=items->executeExistingItemTransaction(owner,&transaction,&result)==Items::Result::Success&&result.committedOperationCount==1;
    if(!success)UntrackEscrow(item.runtimeId);return success;
}
void Buy(PlayerHandle player,Market::Listing& listing,std::vector<Items::ItemInfo>& world,const std::string& who,Market::State& state,const std::filesystem::path& path) {
    if(listing.player||listing.status!="available")throw TradeFailure("OfferExpired");
    const auto* entry=Market::FindEntry(catalog,listing.entry);
    if(!entry||!generationRules.Offer(*entry)||(listing.bundleCount>1&&!Market::RandomJewels(listing)&&!generationRules.Commodity(*entry)))throw std::runtime_error("The offered item no longer satisfies generation rules.");
    const auto parts=Market::Parts(listing);if(parts.size()!=listing.bundleCount)throw std::runtime_error("Incomplete bundle.");std::vector<Items::ItemInfo> stock;
    for(unsigned index=0;index<parts.size();++index){const auto& fingerprint=parts[index];const auto* member=MarketJewelPacks::Member(catalog,listing,index);
        if(!member||!member->offerable||!generationRules.Offer(*member))throw std::runtime_error("The offered member no longer satisfies generation rules.");
        const auto* offered=Find(world,fingerprint,stockIndex);if(!offered||!Eligible(*offered,true))throw std::runtime_error("Reopen Market to prepare the complete offered lot.");
        auto unit=listing;unit.entry=member->id;unit.item=fingerprint;unit.bundleUnit=listing.bundleCount>1;
        if((listing.bundleCount>1&&fingerprint.quantity!=1)||(member->kind!="runeword"&&(!GeneratedLegal(*offered,Spec(*member,unit),*member)||!JunkRolls(*member,*offered))))throw std::runtime_error("An offered unit failed generation validation.");
        if(std::any_of(stock.begin(),stock.end(),[&](const auto& previous){return previous.handle==offered->handle;}))throw std::runtime_error("Duplicate bundle identity.");stock.push_back(*offered);}
    std::vector<Items::ExistingItemOperation> operations;std::vector<Items::ItemInfo> paid;std::vector<Market::Payment> missing;
    for(const auto& requirement:listing.payment) {
        unsigned remaining=requirement.quantity;
        for(const auto& item:world)if(remaining&&item.container==Items::ItemContainer::Inventory&&item.code==requirement.code&&item.quality==Items::Quality::Normal&&!item.socketedItemCount) {
            const auto quantity=static_cast<unsigned>(std::max(item.quantity,1));const auto amount=std::min(remaining,quantity);
            Items::ExistingItemOperation op{};op.structSize=Items::ExistingItemOperationSize;op.item=item.handle;
            if(amount<quantity){op.kind=Items::ExistingItemOperationKind::Debit;op.debit.quantity=amount;}
            else {op.kind=Items::ExistingItemOperationKind::Move;op.move.destination={.structSize=Items::ItemDestinationSize,.container=Items::ItemContainer::CustomPage,.placement=Items::Placement::Automatic,.customPageHandle=stockPage};paid.push_back(item);}
            operations.push_back(op);remaining-=amount;
        }
        if(remaining)missing.push_back({requirement.code,remaining});
    }
    if(!missing.empty())throw TradeFailure("MissingPayment",Market::PaymentText(catalog,missing));
    const auto paymentOperations=operations.size();
    for(const auto& unit:stock){Items::ExistingItemOperation delivery{};delivery.structSize=Items::ExistingItemOperationSize;delivery.kind=Items::ExistingItemOperationKind::Move;delivery.item=unit.handle;
        delivery.move.destination={.structSize=Items::ItemDestinationSize,.container=Items::ItemContainer::Inventory,.placement=Items::Placement::Automatic};operations.push_back(delivery);}
    if(operations.size()>64||listing.payment.empty())throw std::runtime_error("The payment cannot fit in one atomic trade.");
    listing.owner=who;listing.status="reserved";Market::Save(path,state); // Journal before any inventory mutation.
    const Items::ExistingItemTransaction transaction{.structSize=Items::ExistingItemTransactionSize,.player=player,.operationCount=static_cast<unsigned>(operations.size()),.operations=operations.data()};
    Items::ExistingItemTransactionResult result{};result.structSize=Items::ExistingItemTransactionResultSize;
    const auto outcome=items->executeExistingItemTransaction(owner,&transaction,&result);
    if(outcome!=Items::Result::Success||result.committedOperationCount!=operations.size()) {
        auto current=ReadItems(player,Items::ContainerBit(Items::ItemContainer::CustomPage));
        if(std::all_of(parts.begin(),parts.end(),[&](const auto& f){return Find(current,f,stockIndex)!=nullptr;})){listing.status="available";listing.owner.clear();Market::Save(path,state);}
        throw TradeFailure(listing.status=="reserved"?"RecoveryPending":result.failureIndex!=Items::NoFailedOperation&&result.failureIndex>=paymentOperations?"PlacementFailed":"TradeChanged");
    }
    listing.status="purchased";Market::RecordListing(state,listing,"Bought",Market::Now());Market::Save(path,state);
    // Payment items were moved atomically with delivery. Delete only these exact paid units, never another page.
    for(const auto& payment:paid) {Items::ItemInfo info{};info.structSize=Items::ItemInfoSize;if(items->getItemInfo(owner,payment.handle,&info)==Items::Result::Success&&info.inventoryPage==stockIndex&&Fingerprint(info)==Fingerprint(payment))
        items->destroyItem(owner,player,info.handle,Items::SocketedItemPolicy::RejectIfNotEmpty);}
}
void CaptureListingArt(const Market::State&,Market::Listing&,const std::vector<Items::ItemInfo>&);
void Claim(PlayerHandle player,Market::Listing& listing,std::vector<Items::ItemInfo>& world,Market::State& state,const std::filesystem::path& path) {
    const auto* original=SaleInput(world,listing);if(!original)throw std::runtime_error("The saved escrow item was not found. The listing is retained for recovery.");
    if(listing.status=="active"||listing.status=="expired"||listing.status=="listing") {
        if(!Move(player,*original,Items::ItemContainer::Inventory))throw TradeFailure("PlacementFailed");listing.status="cancelled";Market::RecordListing(state,listing,"Returned",Market::Now());Market::Save(path,state);return;
    }
    if(listing.status!="sold"&&listing.status!="claiming")throw std::runtime_error("This listing has no payment to collect.");
    std::array<Items::ItemCreateSpec,64> outputs{};std::array<ItemHandle,64> handles{};unsigned count=0;
    std::mt19937_64 random(listing.id^listing.item.seed^0x43555241544f52ull);
    for(const auto& p:listing.payment)for(unsigned i=0;i<p.quantity;++i) {auto& spec=outputs[count++];spec.structSize=Items::ItemCreateSpecSize;spec.code=p.code;spec.quality=Items::Quality::Normal;spec.qualityRecordId=Items::RandomQualityRecord;
        spec.itemLevel=1;spec.quantity=Items::DefaultValue;spec.durability=Items::DefaultValue;spec.stateFlags=Items::ItemStateIdentified;spec.seedMode=Items::SeedMode::Deterministic;spec.generationSeed=static_cast<unsigned>(random());spec.itemSeed=static_cast<unsigned>(random());
        spec.destination={.structSize=Items::ItemDestinationSize,.container=Items::ItemContainer::Inventory,.placement=Items::Placement::Automatic};}
    CaptureListingArt(state,listing,world);listing.status="claiming";Market::Save(path,state);
    const Items::TransactionInput input{original->handle,static_cast<unsigned>(std::max(original->quantity,1)),Items::SocketedItemPolicy::DestroyContents};
    const Items::Transaction transaction{.structSize=Items::TransactionSize,.player=player,.inputCount=1,.outputCount=count,.inputs=&input,.outputs=outputs.data(),.outputItems=handles.data(),.outputCapacity=64};
    Items::TransactionResult result{};result.structSize=Items::TransactionResultSize;
    if(items->executeTransaction(owner,&transaction,&result)!=Items::Result::Success||result.outputCount!=count)throw TradeFailure("CollectFailed");
    listing.status="claimed";Market::RecordListing(state,listing,"Sold",Market::Now());Market::Save(path,state);
}
void Reconcile(PlayerHandle,Market::State& state,std::vector<Items::ItemInfo>& world,const std::string& who,const std::filesystem::path&) {
    for(auto& listing:state.listings)if(listing.owner==who) {
        if(listing.player&&(listing.status=="active"||listing.status=="sold"||listing.status=="expired")&&!Find(world,listing.item,escrowIndex))
            for(const auto& retained:world)if(retained.container==Items::ItemContainer::Inventory&&Fingerprint(retained)==listing.item){if(listing.status!="sold"||!listing.item.generation)listing.status="cancelled";break;}
        // Reload can change the starting seed, including on unclaimed sold
        // items. Prove a unique initialization identity, or an unambiguous
        // fungible normal commodity whose initialization seed is zero.
        // This only rebinds owned escrow or retires a returned listing: no item
        // is moved, consumed or paid from this recovery path.
        const auto* recoveryEntry=Market::FindEntry(catalog,listing.entry);
        const bool commodity=listing.item.quality==2&&recoveryEntry&&recoveryEntry->code==listing.item.code&&generationRules.Commodity(*recoveryEntry);
        if(listing.player&&(listing.status=="active"||listing.status=="sold"||listing.status=="expired"||listing.status=="listing"||(listing.status=="claiming"&&listing.item.generation))&&!Find(world,listing.item,escrowIndex)&&(listing.item.generation||commodity)){
            const auto sameType=[&](const Market::Fingerprint& f){return f.code==listing.item.code&&f.quality==listing.item.quality&&f.record==listing.item.record&&f.quantity==listing.item.quantity;};
            const auto stable=[&](const Market::Fingerprint& f){return sameType(f)&&(f.generation==listing.item.generation||(commodity&&listing.status!="claiming"&&!f.generation));};
            const Items::ItemInfo* candidate=nullptr;unsigned count=0;
            for(const auto& item:world)if(stable(Fingerprint(item))){candidate=&item;++count;}
            const bool competing=std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& other){return &other!=&listing&&other.player&&(!commodity||other.owner==who)&&other.status!="cancelled"&&other.status!="claimed"&&(commodity?sameType(other.item):stable(other.item));});
            if(count==1&&!competing){
                const bool fungible=commodity&&(!listing.item.generation||!candidate->generationSeed);
                if(fungible&&(candidate->socketCount||candidate->socketedItemCount||(candidate->stateFlags&Items::ItemStateEthereal)
                    ||std::any_of(std::begin(candidate->prefixIds),std::end(candidate->prefixIds),[](auto id){return id!=0;})
                    ||std::any_of(std::begin(candidate->suffixIds),std::end(candidate->suffixIds),[](auto id){return id!=0;})))continue;
                if(candidate->container==Items::ItemContainer::Inventory){listing.item=Fingerprint(*candidate);if(fungible||(listing.status!="sold"&&listing.status!="claiming"))listing.status="cancelled";}
                else if(candidate->container==Items::ItemContainer::CustomPage&&candidate->inventoryPage==escrowIndex)listing.item=Fingerprint(*candidate);
            }
        }
        if(listing.player&&listing.status=="claiming") {
            if(SaleInput(world,listing))listing.status="sold";
            else {
                std::mt19937_64 random(listing.id^listing.item.seed^0x43555241544f52ull);bool paid=true;
                for(const auto& p:listing.payment)for(unsigned i=0;i<p.quantity;++i) {
                    const Market::Fingerprint expected{p.code,static_cast<unsigned>(Items::Quality::Normal),static_cast<unsigned>(random()),static_cast<unsigned>(random()),-1,1};
                    if(std::none_of(world.begin(),world.end(),[&](const auto& item){return item.container==Items::ItemContainer::Inventory&&Fingerprint(item)==expected;}))paid=false;
                }
                if(paid&&!listing.payment.empty()){listing.status="claimed";Market::RecordListing(state,listing,"Sold",Market::Now());}
            }
        }
        if(!listing.player&&(listing.status=="reserved"||listing.status=="purchased")) {
            const auto parts=Market::Parts(listing);
            if(std::all_of(parts.begin(),parts.end(),[&](const auto& f){return Find(world,f,stockIndex)!=nullptr;})) {
                // Recovery must never execute a new paid trade without a click.
                if(listing.status=="reserved"){listing.status="available";listing.owner.clear();}
            } else if(listing.status=="reserved") {
                if(std::all_of(parts.begin(),parts.end(),[&](const auto& f){return std::any_of(world.begin(),world.end(),[&](const auto& item){return Fingerprint(item)==f&&item.container==Items::ItemContainer::Inventory;});})){listing.status="purchased";Market::RecordListing(state,listing,"Bought",Market::Now());}
            }
        }
        if(listing.player&&listing.status=="listing") {
            if(Find(world,listing.item,escrowIndex)) {std::mt19937_64 random(state.seed^listing.id);Market::ScheduleSale(listing,catalog,settings,std::max(Market::Now(),state.lastTime),random);}
            else for(const auto& item:world)if(Fingerprint(item)==listing.item&&item.container==Items::ItemContainer::Inventory){listing.status="cancelled";break;}
        }
        // A claim without its input is deliberately held for review: don't recreate a possibly committed payout.
    }
}
#include "market_community_runtime.h"
#include "market_history.h"
#include "market_compaction_runtime.h"
void __cdecl Render(const PluginContext*,void*) noexcept;
void Publish(View updated);
void PublishFailure(const Job& job,const std::string& key="Failed",const std::string& detail={}) {
    View output;{std::lock_guard lock(viewMutex);if(view.game==job.game&&view.session==job.session&&view.mode==job.mode)output=view;}
    output.game=job.game;output.session=job.session;output.mode=job.mode;output.status=key;output.detail=detail;output.failed=true;Publish(std::move(output));
}
void Publish(View updated) {
    {std::lock_guard lock(viewMutex);view=std::move(updated);}threads->runOnUiThread(owner,Render,nullptr);
}
void QualifyCatalog() {
    if(rejectedGeneration!=generation.load()){rejectedCompleted.clear();completedSessionFailed=false;rejectedGeneration=generation.load();}
    EnsureCatalog();
    for(auto& entry:catalog.entries)if(entry.kind=="runeword"&&entry.runeword>=0){const auto id=static_cast<unsigned>(entry.runeword);const auto r=completedDefinitions.recipes.find(id);
        entry.offerable=!completedSessionFailed&&MarketCompletedNative::verified&&authoritativeGeneration.load()==generation.load()&&authoritativeGame.load()&&!rejectedCompleted.contains(id)
            &&r!=completedDefinitions.recipes.end()&&r->second.offlineAllowed&&MarketCompletedNative::season(authoritativeGame.load(),r->second.firstSeason,r->second.lastSeason)
            &&entry.id=="runeword:"+r->second.key&&std::all_of(r->second.runes.begin(),r->second.runes.end(),[](auto code){return Market::FindCurrency(catalog,code)!=nullptr;});}
    double largestCurrency=0;for(const auto& currency:catalog.currencies)largestCurrency=std::max(largestCurrency,currency.value);
    for(auto& entry:catalog.entries) {
        Items::ItemInfo metadata{};metadata.code=entry.code;metadata.quality=static_cast<Items::Quality>(entry.quality);metadata.qualityRecordId=entry.record;
        if(traits.Sunder(metadata)||!eligibility.Offer(entry,declaredMaterials)||!generationRules.Offer(entry))entry.offerable=false;
        // Cheap early-shop gear has no defensible rune barter recommendation.
        // Keep the original bands for generated Buy offers and preserve manual asks.
        if(traits.BasicShop(entry))entry.automaticQuote=false;
        double high=0;for(const auto& b:entry.bands)high=std::max(high,b.high);
        entry.bundleEligible=entry.offerable&&generationRules.Commodity(entry)&&high*24<=largestCurrency*40;
        const auto base=generationRules.bases.find(entry.code);entry.gem=entry.bundleEligible&&base!=generationRules.bases.end()&&base->second.types.contains("gem");
        entry.perfectGem=entry.gem&&base->second.types.contains("gem4");
    }
}
void RequalifyOffers(Market::State& state) {
    for(auto& listing:state.listings)if(!listing.player&&listing.status=="available") {
        const auto* entry=Market::FindEntry(catalog,listing.entry);if(entry)listing.name=entry->name;
        const bool invalidMember=std::any_of(listing.bundleEntries.begin(),listing.bundleEntries.end(),[&](const auto& id){const auto* member=Market::FindEntry(catalog,id);return !member||!member->offerable;});
        if(!entry||!entry->offerable||invalidMember||(entry->kind=="runeword"&&!listing.completed.proof.empty()&&listing.completed.runeSeeds.empty())||(listing.item.code&&entry->kind!="runeword"&&listing.item.quality!=entry->quality)||(listing.item.code&&(entry->quality==5||entry->quality==7)&&listing.item.record!=entry->record)){listing.status="expired";state.nextRefresh=0;}
    }
    MarketGeneration::Requalify(state,catalog);Market::RepairSelfPayments(state,catalog);
    if(state.offerPolicy<Market::CurrentOfferPolicy){
        // Refresh generated, unpaid offers once for the new gem/quality mix.
        // Player listings, purchases and uncertain transaction journals are retained.
        for(auto& listing:state.listings)if(!listing.player&&listing.status=="available")listing.status="expired";
        state.offerPolicy=Market::CurrentOfferPolicy;state.nextRefresh=0;
    }
}
#include "market_notifications.h"
void Process(const Job& job) {
    QualifyCatalog();
    Market::StoreLock lock(modDirectory);const auto path=StatePath(job.hardcore);auto state=Market::Load(path,catalog);const auto before=Market::Serialize(state);Market::NormalizeHistory(state);
    auto world=ReadItems(job.player,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage));
    EnsurePages(job.player,job.game);
    TemporaryStock temporary{job.player,state};
    Reconcile(job.player,state,world,job.character,path);
    RecoverRequests(state,world,job.character);Market::RetireRequests(state);
    WithdrawIneligibleSales(state,world);
    if(state.offerPolicy<1){
        for(auto& listing:state.listings)if(!listing.player&&listing.status=="available"&&!listing.payment.empty()){
            std::mt19937_64 random(state.seed^listing.id);listing.payment=Market::MakePayment(catalog,Market::Value(catalog,listing.payment),random);
        }state.offerPolicy=1;state.nextRefresh=0;
    }
    const bool completedReady=std::any_of(catalog.entries.begin(),catalog.entries.end(),[](const auto& entry){return entry.offerable&&entry.kind=="runeword";});
    // Requalify once after saving the rune component seeds used for rolls.
    // Later purchases refill only on the persisted normal cadence.
    if(completedReady&&state.offerPolicy<5){state.offerPolicy=5;state.nextRefresh=0;}
    RequalifyOffers(state);Market::ExpireOffers(state,Market::Now());
    CompactMarketState(job.player,state,job.character,world);
    Market::Advance(state,catalog,settings,Market::Now());const auto now=state.lastTime;CaptureHistoryArt(state,world,job.character);
    std::string status=completedSessionFailed?"CompletedUnavailable":"Ready";
    if(job.action=="buy") {
        auto found=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id==job.selected.id;});
        if(found==state.listings.end()||found->status!="available")throw TradeFailure("OfferExpired");
        if(Market::PaymentText(catalog,found->payment)!=job.selected.price)throw TradeFailure("TradeChanged");
        const auto offered=PrepareOffer(job.player,*found,world);
        if(MarketDisplay::JewelSprite(job.selected.icon,offered.code)&&job.selected.graphic>=0
            &&Graphic(offered)!=job.selected.graphic)throw std::runtime_error("This jewel's graphic changed; reopen its listing before purchasing.");
        Buy(job.player,*found,world,job.character,state,path);status="Purchased";state.nextRefresh=std::min(state.nextRefresh,now+settings.refresh);
    } else if(job.action=="list") {
        unsigned count=0;for(const auto& listing:state.listings)if(listing.player&&listing.owner==job.character&&listing.status!="claimed"&&listing.status!="cancelled")++count;
        if(count>=8)throw std::runtime_error("Collect or cancel an existing listing first; each character can escrow eight items.");
        const auto candidate=std::find_if(world.begin(),world.end(),[&](const auto& i){return i.container==Items::ItemContainer::Inventory&&Fingerprint(i)==Fingerprint(job.selected.item);});
        if(candidate==world.end()||!Eligible(*candidate))throw std::runtime_error("The selected eligible inventory item changed.");
        if(state.listings.size()>=Market::MaxListingRecords)throw TradeFailure("StorageFull");
        Market::Listing listing;listing.id=state.nextId++;listing.player=true;listing.owner=job.character;listing.name=job.selected.name;listing.condition=ActualCondition(*candidate);listing.item=Fingerprint(*candidate);listing.itemFlags=candidate->stateFlags;listing.status="listing";listing.created=now;listing.expires=now+settings.saleLife;
        listing.payment=Market::ParsePayment(catalog,job.ask);const auto* entry=Match(*candidate);listing.entry=entry?entry->id:"";listing.fair=FairValue(entry,*candidate);
        state.listings.push_back(listing);if(Market::Serialize(state).size()>Market::MaxStateBytes)throw TradeFailure("StorageFull");
        Market::Save(path,state);const auto item=*candidate;
        if(!Move(job.player,item,Items::ItemContainer::CustomPage,escrowPage))throw std::runtime_error("The item could not be placed in its saved escrow page.");
        world=ReadItems(job.player,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage));
        Reconcile(job.player,state,world,job.character,path);
        if(!Find(world,state.listings.back().item,escrowIndex)){Market::Save(path,state);throw std::runtime_error("The posted item could not be verified in Market escrow. No buyer was scheduled; reopen Market to check its retained listing.");}
        std::mt19937_64 random(state.seed^listing.id);Market::ScheduleSale(state.listings.back(),catalog,settings,now,random);Market::Save(path,state);status="Listed";
    } else if(job.action=="claim") {
        auto found=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id==job.selected.id&&l.player&&l.owner==job.character;});
        if(found==state.listings.end())throw std::runtime_error("The listing is not owned by this character.");const auto sold=found->status=="sold"||found->status=="claiming";
        if(found->status=="cancelled")status="Returned";
        else if(found->status=="claimed")status="Collected";
        else {Claim(job.player,*found,world,state,path);status=sold?"Collected":"Returned";}
    } else if(job.action=="savewatch"){SaveWatch(state,job);status="SearchSaved";}
    else if(job.action=="removewatch") {const auto beforeCount=state.watches.size();std::erase_if(state.watches,[&](const auto& w){return w.owner==job.character&&w.id==job.selected.id;});
        if(state.watches.size()==beforeCount)throw TradeFailure("SearchUnavailable");status="SearchRemoved";}
    world=ReadItems(job.player,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage));
    CaptureHistoryArt(state,world,job.character);
    for(unsigned attempt=0;;++attempt) {
    AssignCompleted(state);
    View output;output.game=job.game;output.session=job.session;output.mode=job.mode;output.status=job.mode==Mode::Buy&&status=="Ready"&&Market::StockLimited(state,settings)?"StorageFull":status;output.character=job.character;output.hardcore=job.hardcore;
    if(job.background){std::lock_guard viewLock(viewMutex);if(view.game==job.game&&view.session==job.session&&view.mode==job.mode&&view.failed){output.status=view.status;output.detail=view.detail;output.failed=true;}}
    const auto query=MarketSearch::Parse(job.search);
    const auto matches=[&](std::string_view name,const Items::ItemInfo& item,const Market::Entry* entry,std::string_view condition,unsigned bundleCount=1){const bool runeword=IsRuneword(item,entry);return MarketSearch::MatchesFilter(categories,static_cast<MarketSearch::Filter>(job.quality),item.code,static_cast<unsigned>(item.quality),runeword)&&SearchMatches(query,name,item,entry,condition,runeword,bundleCount);};
    if(job.mode==Mode::Sell) {
        for(const auto& item:world)if(item.container==Items::ItemContainer::Inventory&&Eligible(item)) {
            const auto* entry=Match(item);const auto display=displayItems.find(item.code);
            auto name=entry?entry->name:display!=displayItems.end()?display->second.name:Market::CodeText(item.code);const auto condition=ActualCondition(item,entry);if(!matches(name,item,entry,condition))continue;
            Row row;row.item=item;row.name=MarketDisplay::Plain(name);row.condition=condition;row.action=true;row.status="List";row.icon=entry&&!entry->icon.empty()?entry->icon:display!=displayItems.end()?display->second.icon:"";
            const auto fair=FairValue(entry,item);std::mt19937_64 random(item.itemSeed);if(fair>0)try{row.price=Market::PaymentText(catalog,Market::MakePayment(catalog,fair,random,item.code));}catch(const Market::PaymentUnavailable&){}output.rows.push_back(std::move(row));
        }
    } else if(job.mode==Mode::History) {
        for(auto at=state.history.rbegin();at!=state.history.rend();++at)if(at->owner==job.character){auto row=HistoryRow(*at);
            const auto* origin=HistoryOrigin(state,*at);const auto* entry=origin?Market::FindEntry(catalog,origin->entry):nullptr;
            if(matches(row.name,row.item,entry,at->condition,row.bundleCount))output.rows.push_back(std::move(row));}
    } else if(job.mode==Mode::Watch) {
        static constexpr const char* filters[]{"All","Inferior","Normal","Superior","Magic","Set","Rare","Unique","Crafted","Runeword","Runes","Miscellaneous"};
        for(const auto& w:state.watches)if(w.owner==job.character){Row row;row.id=w.id;row.query=w.query;row.filter=w.quality;row.name=w.query.empty()?L(filters[w.quality]):w.query;row.condition=L(filters[w.quality]);row.status="Watching";row.action=true;
            row.tooltip=row.name+"\n"+row.condition+"\n"+L("WatchHint");output.rows.push_back(std::move(row));}
    } else for(auto& listing:state.listings) {
        if(job.mode==Mode::Buy&&(listing.player||listing.status!="available"))continue;
        if(job.mode==Mode::Own&&(!listing.player||listing.owner!=job.character||listing.status=="claimed"||listing.status=="cancelled"))continue;
        const auto* entry=Market::FindEntry(catalog,listing.entry);Items::ItemInfo metadata{};metadata.code=listing.item.code?listing.item.code:entry?entry->code:0;metadata.quality=static_cast<Items::Quality>(listing.item.code?listing.item.quality:entry?entry->quality:2);
        if(listing.itemFlags!=UINT32_MAX)metadata.stateFlags=listing.itemFlags;
        if(listing.completed.code){metadata.code=listing.completed.code;metadata.quality=static_cast<Items::Quality>(listing.completed.quality);metadata.socketCount=listing.completed.sockets;metadata.stateFlags=listing.completed.flags;}
        if(job.mode==Mode::Own)if(const auto* item=SaleInput(world,listing))metadata=*item;
        const bool hidden=job.mode==Mode::Own&&Unidentified(metadata);
        const auto condition=Market::RandomJewels(listing)?std::string(L("Magic"))+" / "+L("Rare"):hidden?Condition(metadata):metadata.handle?ActualCondition(metadata,entry):entry&&entry->kind=="runeword"?Condition(metadata,true):listing.condition;
        const auto lotName=Market::RandomJewels(listing)?RandomJewelLabel():listing.name;auto filterItem=metadata;
        if(Market::RandomJewels(listing)&&(job.quality==static_cast<unsigned>(MarketSearch::Filter::Magic)||job.quality==static_cast<unsigned>(MarketSearch::Filter::Rare)))filterItem.quality=static_cast<Items::Quality>(job.quality);
        if(!matches(hidden?std::string(L("Unidentified")):lotName,filterItem,entry,condition,listing.bundleCount))continue;
        Row row;row.id=listing.id;row.created=listing.created;row.name=lotName;row.bundleCount=listing.bundleCount;row.randomJewels=Market::RandomJewels(listing);row.condition=condition;row.status=listing.status;row.item=metadata;const auto artwork=displayItems.find(metadata.code);row.icon=entry&&!entry->icon.empty()?entry->icon:artwork!=displayItems.end()?artwork->second.icon:"";
        if(hidden)row.name=L("Unidentified");
        row.price=listing.payment.empty()?"":Market::PaymentText(catalog,listing.payment);row.action=job.mode==Mode::Buy||listing.status=="active"||listing.status=="expired"||listing.status=="sold"||listing.status=="claiming";
        output.rows.push_back(std::move(row));
    }
    if(job.mode==Mode::Buy)SortNewestFirst(output.rows);
    output.pages=std::max(1u,(static_cast<unsigned>(output.rows.size())+7)/8);output.page=std::min(job.page,output.pages-1);
    const auto first=std::min(output.rows.size(),static_cast<std::size_t>(output.page)*8),last=std::min(first+8,output.rows.size());
    // Reclaim only a known generated offer, never an untracked payment or any escrow item.
    for(const auto& item:world)if(item.container==Items::ItemContainer::CustomPage&&item.inventoryPage==stockIndex) {
        bool keep=false;for(auto i=first;i<last;++i)if(job.mode==Mode::Buy){const auto& row=output.rows[i];for(const auto& l:state.listings)if(!l.player&&l.id==row.id&&Market::Owns(l,Fingerprint(item))){keep=true;break;}}
        const auto identity=Fingerprint(item);
        const bool known=!Market::ProtectedTemporary(state,identity)&&std::any_of(state.listings.begin(),state.listings.end(),[&](const auto& l){return !l.player&&l.owner.empty()&&(l.status=="available"||l.status=="expired")&&Market::Owns(l,identity);});
        if(!keep&&known)items->destroyItem(owner,job.player,item.handle,Items::SocketedItemPolicy::RejectIfNotEmpty);
    }
    // Replacement can change a filtered page's bounds. Do not retain a handle
    // to a preview reclaimed on an earlier pass through this preparation loop.
    world=ReadItems(job.player,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage));
    bool replace=false;
    for(auto i=first;i<last;++i) {
        auto& row=output.rows[i];if(job.mode==Mode::Buy) {
            auto listing=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id==row.id;});
            if(RestoreSnapshot(*listing,row))continue;
            try {row.item=PrepareOffer(job.player,*listing,world);row.condition=Market::RandomJewels(*listing)?std::string(L("Magic"))+" / "+L("Rare"):listing->condition;row.price=Market::PaymentText(catalog,listing->payment);}
            catch(const UnsupportedOffer& error){Error(error);if(const auto* entry=Market::FindEntry(catalog,listing->entry);entry&&entry->kind=="runeword")rejectedCompleted.insert(static_cast<unsigned>(entry->runeword));
                if(!MarketCompletedNative::Cleanup(items,job.player,stockIndex,&state)){stockFault=true;throw std::runtime_error("Completed offer cleanup failed; Market is blocked.");}
                if(error.completedBackend){DisableCompletedOffers(state);status=output.status="CompletedUnavailable";}
                world=ReadItems(job.player,Items::ContainerBit(Items::ItemContainer::Inventory)|Items::ContainerBit(Items::ItemContainer::CustomPage));const auto id=listing->entry;Market::RetireUnsupported(state,catalog,id);replace=true;break;}
        }else if(job.mode==Mode::Own) {const auto listing=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id==row.id;});if(const auto* item=SaleInput(world,*listing))row.item=*item;}
        if(row.item.handle&&MarketDisplay::JewelSprite(row.icon,row.item.code))row.graphic=Graphic(row.item);
        if(row.tooltip.empty()&&!row.randomJewels&&!Unidentified(row.item))CapturePreview(row);
        if(job.mode==Mode::Buy){const auto listing=std::find_if(state.listings.begin(),state.listings.end(),[&](const auto& l){return l.id==row.id;});if(listing!=state.listings.end())SaveSnapshot(*listing,row);}
    }
    if(replace){if(attempt>=63)throw std::runtime_error("Too many unsupported Market templates; no incomplete stock was displayed.");Market::Advance(state,catalog,settings,now);continue;}
    // Persist the clock on cadence/other changes, avoiding a write for every UI poll.
    ObserveWatches(state,job.character);
    if(output.rows.empty()&&output.status=="Ready")output.status=job.mode==Mode::History?"NoHistory":job.mode==Mode::Watch?"NoSaved":"Ready";
    if(!temporary.Clear())throw std::runtime_error("Temporary Market stock could not be removed.");
    CompactMarketState(job.player,state,job.character,world,true);
    auto compare=state;compare.lastTime=Market::ParseState(before,catalog).lastTime;
    if(Market::Serialize(compare)!=before||!std::filesystem::exists(path))Market::Save(path,state);
    QueueEscrowMirror(world);QueueSaleNotices(state,job.character,job.hardcore);QueueWatchNotices(state,job.character);StartSales();Publish(std::move(output));break;
    }
}
void __cdecl Work(const PluginContext*,void*) noexcept {
    std::deque<Job> work;{std::lock_guard lock(workMutex);work.swap(jobs);scheduled.store(false);}
    for(const auto& job:work) {
        if(job.game!=generation.load()||job.session!=epoch.load()||!installed.load()||!opened.load()||!gameActive.load()||!offline||!offline()||!InRange()){busy.store(false);continue;}
        try {Process(job);}catch(const TradeFailure& error){Error(error);PublishFailure(job,error.key,error.detail);}catch(const std::exception& error){Error(error);PublishFailure(job);}catch(...){owner->LogError("Curator Market: unexpected action failure; retained ledger/escrow must be checked before retrying.");PublishFailure(job);}
        busy.store(false);
    }
}
bool Queue(std::string action={},std::string ask={},bool background=false) {
    if(stockFault.load()||!IsOpen()||!InRange())return false;
    if(busy.exchange(true)){if(action.empty())refreshPending=true;return false;}
    refreshPending=false;
    const auto fail=[](const char* reason){busy.store(false);owner->LogWarn(reason);View output;output.game=generation.load();output.session=epoch.load();output.mode=mode;output.status="Failed";Publish(std::move(output));return false;};
    PlayerHandle player{};if(inventory->getLocalPlayer(owner,&player)!=Inventory::Result::Success||!player)return fail("Curator Market: the local player could not be resolved; reopen Market after entering town.");
    // NotFound is the SDK's documented empty-cursor result, not a transfer error.
    ItemHandle held{};const auto cursor=inventory->getCursorItem(owner,player,&held);
    if(cursor!=Inventory::Result::Success&&cursor!=Inventory::Result::NotFound)return fail("Curator Market: the cursor could not be checked; no trade was queued.");
    if(held){busy.store(false);View output;output.game=generation.load();output.session=epoch.load();output.mode=mode;output.status="Cursor";Publish(std::move(output));return false;}
    Job job{generation.load(),epoch.load(),player,mode,pageNumber,qualityFilter,search,std::move(action),std::move(ask),character,hardcore,selected};
    job.background=background;
    {std::lock_guard lock(workMutex);if(jobs.size()>=4){busy.store(false);return false;}jobs.push_back(std::move(job));}
    if(!scheduled.exchange(true)&&threads->runOnGameThread(owner,Work,nullptr)!=Threads::Result::Success){std::lock_guard lock(workMutex);jobs.clear();scheduled.store(false);return fail("Curator Market: the game-thread request could not be scheduled; no trade was executed.");}return true;
}
Widgets::WidgetHandle Widget(std::string_view name) {
    Widgets::WidgetHandle root{},result{};if(widgets->findPanel(owner,"madmike-town-vendor/Market",&root)!=Widgets::Result::Success)return 0;
    widgets->findWidget(owner,root,std::string(name).c_str(),&result);widgets->releaseHandle(owner,root);return result;
}
template<class Fn> void With(std::string_view name,Fn&& fn){const auto handle=Widget(name);if(handle){fn(handle);widgets->releaseHandle(owner,handle);}}
void SetText(std::string_view name,const std::string& text){With(name,[&](auto handle){widgets->setText(owner,handle,text.c_str());});}
void Enabled(std::string_view name,bool enabled){With(name,[&](auto handle){widgets->setWidgetEnabled(owner,handle,enabled);});}
#include "market_input.h"
#include "market_tooltips.h"
void PriceFields() {
    SetText("selection",hasSelection?RowTitle(selected):"");SetText("ask_label",L(mode==Mode::Sell?"Ask":"Payment"));
    With("ask",[&](auto handle){widgets->setWidgetEnabled(owner,handle,mode==Mode::Sell);widgets->setWidgetVisible(owner,handle,mode==Mode::Sell);});
    With("payment",[&](auto handle){widgets->setWidgetVisible(owner,handle,mode!=Mode::Sell);});
    SetText("payment",hasSelection?selected.price:"");
    const auto* action=mode==Mode::Buy?"Buy":mode==Mode::Sell?"List":mode==Mode::Watch?"UseSearch":mode==Mode::History?"History":hasSelection&&(selected.status=="sold"||selected.status=="claiming")?"Collect":"Cancel";
    SetText("action_label",L(action));With("action",[&](auto handle){widgets->setTooltipText(owner,handle,L(action));});
    const bool secondary=mode==Mode::Buy||mode==Mode::Watch;
    With("secondary",[&](auto handle){widgets->setWidgetVisible(owner,handle,secondary);widgets->setWidgetEnabled(owner,handle,!busy.load()&&(mode==Mode::Buy||hasSelection));widgets->setTooltipText(owner,handle,L(mode==Mode::Watch?"RemoveSearch":"SaveSearch"));});
    With("secondary_label",[&](auto handle){widgets->setWidgetVisible(owner,handle,secondary);});SetText("secondary_label",L(mode==Mode::Watch?"RemoveSearch":"SaveSearch"));
    Enabled("action",hasSelection&&selected.action&&!busy.load());
}
#include "market_hover.h"
void ClearSelection() {hasSelection=false;{std::lock_guard lock(viewMutex);view.failed=false;}With("ask",[&](auto h){widgets->clearInputText(owner,h);});PriceFields();}
bool tooltipRanges{};
bool ReadRangeHeld() noexcept {
    DWORD process{};const auto window=GetForegroundWindow();
    return window&&GetWindowThreadProcessId(window,&process)&&process==GetCurrentProcessId()&&(GetKeyState(VK_CONTROL)&0x8000)!=0;
}
bool (*rangeHeld)() noexcept=ReadRangeHeld;
#include "market_comparison.h"
void __cdecl Render(const PluginContext*,void*) noexcept {
    try {View current;{std::lock_guard lock(viewMutex);current=view;}if(current.game!=generation.load()||current.session!=epoch.load()||!IsOpen())return;
        if(current.mode!=mode)return;
        tooltipRanges=rangeHeld();
        if(hasSelection){const auto currentRow=std::find_if(current.rows.begin(),current.rows.end(),[&](const auto& row){return mode==Mode::Sell?Fingerprint(row.item)==Fingerprint(selected.item):row.id==selected.id;});if(currentRow==current.rows.end())hasSelection=false;else selected=*currentRow;}
        pageNumber=current.page;SetText("page",std::string(L("Page"))+" "+std::to_string(current.page+1)+" / "+std::to_string(current.pages));SetText("mode",L(hardcore?"Hardcore":"Softcore"));SetText("status",StatusText(current.status,current.detail));
        With("status",[&](auto handle){const auto text=StatusText(current.status,current.detail);widgets->setTooltipText(owner,handle,text.c_str());});
        Enabled("previous",current.page>0);Enabled("next",current.page+1<current.pages);
        for(const auto& tab:std::array<std::pair<const char*,Mode>,5>{{{"buy",Mode::Buy},{"sell",Mode::Sell},{"own",Mode::Own},{"history",Mode::History},{"watch",Mode::Watch}}}){
            With(std::string(tab.first)+"_active",[&](auto handle){widgets->setWidgetVisible(owner,handle,tab.second==current.mode);});
            SetText(std::string(tab.first)+"_label",L(tab.second==Mode::Buy?"Buy":tab.second==Mode::Sell?"Sell":tab.second==Mode::Own?"MyListings":tab.second==Mode::History?"History":"SavedSearches"));}
        for(unsigned i=0;i<8;++i) {
            const auto at=static_cast<std::size_t>(current.page)*8+i;const auto suffix=std::to_string(i);const bool has=at<current.rows.size();
            for(const auto* status:{"sold","expired"})With("edge"+suffix+"_"+status,[&](auto handle){widgets->setWidgetVisible(owner,handle,has&&current.mode==Mode::Own&&(current.rows[at].status==status||(std::string_view(status)=="sold"&&current.rows[at].status=="claiming")));});
            Enabled("row"+suffix,has);SetText("condition"+suffix,"");SetText("price"+suffix,"");SetText("state"+suffix,"");
            for(const auto* color:{"","_magic","_rare","_set","_unique","_crafted","_gray","_red"})With("name"+suffix+color,[&](auto handle){widgets->setWidgetVisible(owner,handle,false);});
            With("icon"+suffix,[&](auto handle){widgets->setWidgetVisible(owner,handle,false);});
            With("selected"+suffix,[&](auto handle){widgets->setWidgetVisible(owner,handle,has&&hasSelection&&(mode==Mode::Sell?Fingerprint(current.rows[at].item)==Fingerprint(selected.item):current.rows[at].id==selected.id));});
            With("row"+suffix,[&](auto handle){widgets->setTooltipText(owner,handle,"");});if(!has)continue;
            auto& row=current.rows[at];std::string formatted;
            if(row.randomJewels)formatted=MarketDisplay::Tag('0')+RandomJewelLabel();
            else if(!row.tooltip.empty())formatted=MarketDisplay::Tag(row.nameColor?row.nameColor:'0')+row.tooltip;
            else {
            if(Unidentified(row.item))formatted=MarketDisplay::Tag('0')+L("Unidentified");
            else if(row.previewValid&&row.item.quality==Items::Quality::Superior)formatted=SuperiorTooltip(row,tooltipRanges,i);
            else if(row.previewValid)formatted=OrdinaryTooltip(row,tooltipRanges,i);
            if(tooltipRanges&&row.previewValid&&!formatted.empty())formatted=SplashTooltip(row,std::move(formatted),i);
            if(!tooltipRanges&&row.previewValid&&!formatted.empty())formatted=ExactDamageTooltip(row,std::move(formatted),i);
            if(row.previewValid&&!formatted.empty())formatted=LayeredTooltip(row,std::move(formatted),i);
            // Buy rows retain snapshots, never live handles. A reused native unit ID
            // must not resolve an old stock handle to a different inventory item.
            if(formatted.empty()&&current.mode!=Mode::Buy&&row.item.handle){Items::ItemInfo live{};live.structSize=Items::ItemInfoSize;
                if(items->getItemInfo(owner,row.item.handle,&live)==Items::Result::Success&&Fingerprint(live)==Fingerprint(row.item)){
                    std::array<char,16384> tooltip{};if(items->getItemTooltip(owner,row.item.handle,tooltip.data(),static_cast<unsigned>(tooltip.size()),nullptr)==Items::Result::Success)formatted=MarketDisplay::Tooltip(tooltip.data());}}
            }
            char nativeColor=row.nameColor?row.nameColor:formatted.empty()?'\0':MarketDisplay::NameColor(formatted);
            if(const auto kind=categories.find(row.item.code);kind!=categories.end()&&kind->second.rune)nativeColor='8';
            if(!formatted.empty()&&row.tooltip.empty()){const auto nativeName=MarketDisplay::Name(formatted);if(!nativeName.empty())row.name=nativeName;}
            const char* color=nativeColor=='1'?"_red":nativeColor=='2'?"_set":nativeColor=='3'?"_magic":nativeColor=='4'?"_unique":nativeColor=='5'?"_gray":nativeColor=='8'?"_crafted":nativeColor=='9'?"_rare":nativeColor=='0'?"":row.item.quality==Items::Quality::Unique?"_unique":row.item.quality==Items::Quality::Set?"_set":row.item.quality==Items::Quality::Magic?"_magic":row.item.quality==Items::Quality::Rare?"_rare":"";
            SetText("name"+suffix+color,RowTitle(row));With("name"+suffix+color,[&](auto handle){widgets->setWidgetVisible(owner,handle,true);});SetText("condition"+suffix,row.condition);SetText("price"+suffix,row.price);SetText("state"+suffix,L(row.status));
            if(!row.icon.empty())With("icon"+suffix,[&](auto handle){const Widgets::Rect box{MarketAssets::IconX,MarketAssets::IconY+static_cast<int>(i)*MarketAssets::RowStep,MarketAssets::IconWidth,MarketAssets::IconHeight};const auto icon=MarketDisplay::Icon(row.icon,row.item.code,row.graphic);if(!icon.empty()&&widgets->setImageSprite(owner,handle,icon.c_str(),&box)==Widgets::Result::Success)widgets->setWidgetVisible(owner,handle,true);});
            formatted=QuantityTooltip(row,std::move(formatted));
            if(row.previewValid)formatted=DurabilityTooltip(row,std::move(formatted));
            if(!formatted.empty())With("row"+suffix,[&](auto handle){widgets->setTooltipText(owner,handle,formatted.c_str());});
            {std::lock_guard lock(viewMutex);if(view.game==current.game&&view.session==current.session&&view.mode==current.mode&&at<view.rows.size()&&view.rows[at].id==row.id){view.rows[at].name=row.name;view.rows[at].tooltipText=formatted;
                if(hasSelection&&(mode==Mode::Sell?Fingerprint(row.item)==Fingerprint(selected.item):row.id==selected.id))selected.name=row.name;}}

        }
        PriceFields();HoverHelp::Update(true);EquipmentCompare::SuppressCurrent();
    }catch(...){owner->LogWarn("Curator Market: its UI could not refresh; reopen the panel.");}
}
void ShowLoadingView() {
    View initial;initial.game=generation.load();initial.session=epoch.load();initial.mode=mode;
    {std::lock_guard lock(viewMutex);view=std::move(initial);}
    // Reset cached native widgets in this UI callback, before the first paint
    // can race the game-thread catalog/offer generation and its later refresh.
    Render(owner,nullptr);
}
void Close() {
    EquipmentCompare::Reset();TextInput::Invalidate();ScrapRuntime::Cursor::stopInput();
    if(panels&&panel)panels->closePanel(owner,panel);opened.store(false);marketInteractionNpc.store(0);epoch.fetch_add(1);busy.store(false);hasSelection=false;
}
void __cdecl Monitor(const PluginContext*,void* token) noexcept {
    if(reinterpret_cast<std::uintptr_t>(token)!=epoch.load())return;
    try {if(!IsOpen()||!InRange()){Close();return;}TextInput::Tick();HoverHelp::Update();if(rangeHeld()!=tooltipRanges)Render(owner,nullptr);if((refreshPending.load()&&!busy.load())||GetTickCount64()>=nextPoll){nextPoll=GetTickCount64()+5000;Queue({}, {},true);}
        threads->runOnUiThread(owner,Monitor,token);
    }catch(...){Close();}
}
std::string focusTarget;
void __cdecl FocusQueued(const PluginContext*,void* token) noexcept {
    if(reinterpret_cast<std::uintptr_t>(token)!=epoch.load()||!IsOpen())return;
    if(focusTarget=="ask"&&mode!=Mode::Sell)return;
    With(focusTarget,[&](auto handle){widgets->setWidgetVisible(owner,handle,true);widgets->setWidgetEnabled(owner,handle,true);
        if(widgets->focusWidget(owner,handle)!=Widgets::Result::Success)owner->LogWarn("Curator Market: native text input could not receive focus.");});
}
void RequestFocus(const char* target){focusTarget=target;threads->runOnUiThread(owner,FocusQueued,reinterpret_cast<void*>(static_cast<std::uintptr_t>(epoch.load())));}
void __cdecl OpenQueued(const PluginContext*,void* token) noexcept {
    try {
        if(reinterpret_cast<std::uintptr_t>(token)!=epoch.load()||!ready.load()||!gameActive.load()||!InRange())return;
        if(!Identity(character,hardcore)){owner->LogWarn("Curator Market: could not validate the current character's name and Softcore/Hardcore save header; Market remains closed.");return;}
        if(panels->openPanel(owner,panel)!=Panels::Result::Success){owner->LogWarn("Curator Market: its panel could not open.");return;}
        opened.store(true);marketInteractionNpc.store(npcId.load());mode=Mode::Buy;pageNumber=qualityFilter=0;search.clear();hasSelection=false;nextPoll=GetTickCount64()+5000;
        for(auto& [code,item]:displayItems){(void)code;const auto* localized=TownVendor::Text(item.key);item.name=MarketDisplay::Plain(localized?localized:item.key);}
        With("search",[&](auto handle){
            widgets->clearInputText(owner,handle);
            widgets->setWidgetEventMessage(owner,handle,Widgets::EventKind::InputChanged,"MadMikeCuratorMarket","Search");
            widgets->setWidgetEventMessage(owner,handle,Widgets::EventKind::InputReturn,"MadMikeCuratorMarket","Search");
            widgets->setWidgetEnabled(owner,handle,true);
        });With("quality",[&](auto handle){
            if(widgets->setDropdownSelection(owner,handle,0)!=Widgets::Result::Success||widgets->setWidgetEventMessage(owner,handle,Widgets::EventKind::DropdownChanged,"MadMikeCuratorMarket","Quality")!=Widgets::Result::Success)
                throw std::runtime_error("The native quality dropdown could not be configured.");
        });ClearSelection();ShowLoadingView();TextInput::Invalidate();Queue();RequestFocus("search");threads->runOnUiThread(owner,Monitor,token);
    }catch(const std::exception& error){Error(error);Close();}
}
bool __fastcall Open() noexcept {
    if(stockFault.load()||!ready.load()||!*At<unsigned*>(0x2a48760))return true;
    const auto id=*At<unsigned*>(0x2a4875c);auto* npc=clientUnit(id,1);if(!IsMerchant(npc)||!TownVendor::Enabled(unitBank(npc))||!ScrapRuntime::currentTown.load())return true;
    cancelAction();npcId.store(id);town.store(ScrapRuntime::currentTown.load());const auto session=epoch.fetch_add(1)+1;opened.store(false);busy.store(false);
    threads->runOnUiThread(owner,OpenQueued,reinterpret_cast<void*>(static_cast<std::uintptr_t>(session)));return true;
}
SharedEvents::UiMessageAction __cdecl Message(const PluginContext*,const SharedEvents::UiMessageEvent* event,void*) noexcept {
    using Action=SharedEvents::UiMessageAction;
    constexpr std::string_view prefix="MadMikeCuratorMarket/";
    if(!event||event->structSize<SharedEvents::UiMessageEventRequiredSize||!event->target||!event->command)return Action::Continue;
    const bool input=std::string_view(event->target)=="MadMikeCuratorMarket"&&std::string_view(event->command)=="Search";
    const bool dropdown=std::string_view(event->target)=="MadMikeCuratorMarket"&&std::string_view(event->command)=="Quality";
    if(!input&&!dropdown&&(!event->text||std::string_view(event->target)!="PanelManager"||std::string_view(event->command)!="OpenPanel"||!std::string_view(event->text).starts_with(prefix)))return Action::Continue;
    if(!IsOpen())return Action::Consume;
    try {const std::string command=input?"Search":dropdown?"Quality":std::string(event->text).substr(prefix.size());
        if(command=="Buy"||command=="Sell"||command=="Own"||command=="History"||command=="Watch") {TextInput::Invalidate();mode=command=="Buy"?Mode::Buy:command=="Sell"?Mode::Sell:command=="Own"?Mode::Own:command=="History"?Mode::History:Mode::Watch;pageNumber=0;ClearSelection();Queue();}
        else if(command=="FocusSearch"||command=="FocusAsk") {if(command=="FocusSearch"||mode==Mode::Sell)RequestFocus(command=="FocusSearch"?"search":"ask");}
        else if(command=="Search") {With("search",[&](auto h){std::array<char,512> value{};if(widgets->getInputText(owner,h,value.data(),static_cast<unsigned>(value.size()),nullptr)==Widgets::Result::Success)search=value.data();});pageNumber=0;ClearSelection();Queue();}
        else if(command=="Quality") {unsigned index=UINT32_MAX;
            With("quality",[&](auto h){widgets->getDropdownSelection(owner,h,&index);});
            if(index<static_cast<unsigned>(MarketSearch::Filter::Count)){qualityFilter=index;pageNumber=0;ClearSelection();Queue();}}
        else if(command=="Previous"||command=="Next") {if(command=="Previous"){if(pageNumber)--pageNumber;}else ++pageNumber;ClearSelection();Queue();}
        else if(command.starts_with("Row/")) {const auto index=static_cast<unsigned>(std::stoul(command.substr(4)));View current;{std::lock_guard lock(viewMutex);current=view;}if(current.game!=generation.load()||current.session!=epoch.load()||current.mode!=mode)return Action::Consume;const auto at=static_cast<std::size_t>(current.page)*8+index;
            if(index<8&&at<current.rows.size()){selected=current.rows[at];hasSelection=true;SetText("selection",selected.name);With("ask",[&](auto h){widgets->setInputText(owner,h,selected.price.c_str());});Render(owner,nullptr);}}
        else if(command=="Secondary"&&!busy.load()) {if(mode==Mode::Buy){if(Queue("savewatch"))SetText("status",L("Working"));}
            else if(mode==Mode::Watch&&hasSelection){if(Queue("removewatch"))SetText("status",L("Working"));}}
        else if(command=="Action"&&hasSelection&&selected.action&&!busy.load()) {
            if(mode==Mode::Watch){const auto saved=selected;TextInput::Invalidate();mode=Mode::Buy;search=saved.query;qualityFilter=saved.filter;pageNumber=0;ClearSelection();
                With("search",[&](auto h){widgets->setInputText(owner,h,search.c_str());});With("quality",[&](auto h){widgets->setDropdownSelection(owner,h,qualityFilter);});Queue();return Action::Consume;}
            if(mode==Mode::History)return Action::Consume;
            std::string asking;With("ask",[&](auto h){std::array<char,1024> value{};if(widgets->getInputText(owner,h,value.data(),static_cast<unsigned>(value.size()),nullptr)==Widgets::Result::Success)asking=value.data();});
            if(mode==Mode::Sell)try{Market::ParsePayment(catalog,asking);}catch(const std::exception& error){Error(error);SetText("status",L("InvalidPrice"));return Action::Consume;}
            if(Queue(mode==Mode::Buy?"buy":mode==Mode::Sell?"list":"claim",asking)){Enabled("action",false);SetText("status",L("Working"));}}
    }catch(const std::exception& error){Error(error);SetText("status",L("Failed"));}
    return Action::Consume;
}
void Reset() noexcept {
    ResetEscrowMirror();
    ResetSales();
    TextInput::Invalidate();
    refreshPending=false;
    opened.store(false);marketInteractionNpc.store(0);epoch.fetch_add(1);busy.store(false);stockFault.store(false);pageGame=0;stockIndex=escrowIndex=-1;hasSelection=false;
    {std::lock_guard lock(workMutex);jobs.clear();scheduled.store(false);}
}
bool Initialize(const PluginContext* context,const std::filesystem::path& package,std::string_view configuration,std::vector<unsigned char> market,std::string& error) {
    try {
        const auto support=SupportDirectory(context);if(support.empty())throw std::runtime_error("The loader did not provide the mod's support directory.");
        modDirectory=support.parent_path();dataDirectory=DataDirectory(context);
        {std::ifstream file(package/L"modinfo.json",std::ios::binary);const std::string info(std::istreambuf_iterator<char>(file),{});std::smatch match;
        if(info.size()<65536&&std::regex_search(info,match,std::regex(R"MARKET("savepath"\s*:\s*"([^"\\]*)")MARKET"))) {
            const auto value=match[1].str();auto relative=std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(value.data()),value.size()));
            if(relative.is_absolute())throw std::runtime_error("Market needs a relative mod save path.");for(const auto& part:relative)if(part==L"..")throw std::runtime_error("Market save path leaves Saved Games.");declaredSavePath=relative;
        }}
        if(market.empty())throw std::runtime_error("The selected .curator file has no Market definitions.");
        settings=Market::ParseSettings(configuration);if(!settings.enabled)return false;pendingCatalog=std::move(market);catalog={};
        if(!Scrap::ReadDefinitions(package,definitions,error))return false;
        displayItems=MarketDisplay::Read(package);
        searchIndex=MarketSearch::Build(package,definitions,displayItems);
        categories=MarketSearch::BuildCategories(package,definitions);
        completedDefinitions=MarketCompleted::Read(package,definitions);
        superiorRanges=MarketDisplay::ReadSuperiorRanges(package);
        splashRanges=MarketDisplay::ReadSplashRanges(package);
        layeredStats=MarketDisplay::ReadLayeredStats(package);
        traits=MarketTraits::Read(package,definitions);
        eligibility=MarketEligibility::Read(package,definitions);
        generationRules=MarketGeneration::Read(package,definitions);
        for(const auto& guard:Native::ScrapGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size())))throw std::runtime_error("Market client inventory page routing witnesses do not match this host.");
        ScrapRuntime::marketPlacement.store(RouteEscrow);
        if(context->QueryService(&inventory)!=ServiceQueryResult::Success||!HasInventoryServiceField(inventory,InventoryServiceRequiredSize)||!inventory->getLocalPlayer||!inventory->registerPlayerPage||!inventory->configurePlayerPage||!inventory->getPlayerPageConfigurationInfo||!inventory->forEachInventoryItem||!inventory->getCursorItem
            ||context->QueryService(&items)!=ServiceQueryResult::Success||!HasItemServiceField(items,ItemServicePreviewTooltipFieldEnd)||!items->editNativeItem||!items->editItem||!items->createItem||!items->destroyItem||!items->getItemInfo||!items->getItemDetails||!items->getItemTooltip||!items->getItemPreviewTooltip||!items->executeTransaction||!items->executeExistingItemTransaction
            ||context->QueryService(&panels)!=ServiceQueryResult::Success||!HasPanelServiceField(panels,PanelServiceRequiredSize)||!panels->registerPanel||!panels->openPanel||!panels->closePanel||!panels->getPanelInfo
            ||!HasWidgetServiceField(widgets,WidgetServiceGetWidgetScreenRectFieldEnd)||!widgets->getWidgetScreenRect||!widgets->getWidgetState||!HasWidgetServiceField(widgets,WidgetServiceSetWidgetEventMessageFieldEnd)||!widgets->getInputText||!widgets->setInputText||!widgets->clearInputText||!widgets->focusWidget||!widgets->setWidgetEventMessage||!widgets->getDropdownSelection||!widgets->setDropdownSelection||!widgets->setTooltipText||!widgets->setImageSprite||!widgets->releaseHandle)throw std::runtime_error("Market requires inventory, escrow, item details, tooltips and native panel/input/dropdown services.");
        if(context->QueryService(&itemRules)!=ServiceQueryResult::Success||!HasGameRuleServiceField(itemRules,GameRuleServiceRequiredSize)||!itemRules->getMaxSockets||!itemRules->getTotalMaxStack)throw std::runtime_error("Market requires current item socket and stack rules.");
        if(context->QueryService(&saleChat)!=ServiceQueryResult::Success||!HasChatCommandServiceField(saleChat,ChatCommandServicePostLocalLineFieldEnd)||!saleChat->postLocalLine||!threads->runOnGameThread){saleChat=nullptr;context->LogWarn("Curator Market: local sale notifications are unavailable; My Listings remains available.");}
        if(!MarketCompletedNative::Initialize(context,items,completedDefinitions))context->LogWarn("Curator Market: completed stock is unavailable because its native construction witnesses or required services could not be validated.");
        const ResourceService* resources{};const SharedEventService* events{};
        if(context->QueryService(&resources)!=ServiceQueryResult::Success||!resources->registerResource||context->QueryService(&events)!=ServiceQueryResult::Success||!events->registerUiMessageListener)throw std::runtime_error("Market UI resource/message services are unavailable.");
        const auto strings=Resource(1115);
        const Resources::ResourceRegistration translations{.structSize=Resources::ResourceRegistrationSize,.path="data/local/lng/strings/d2rloader/madmike-town-vendor/market.json",.bytes=strings.data(),.byteCount=strings.size()};
        Resources::RegistrationHandle translationHandle{};
        if(strings.empty()||resources->registerResource(context,&translations,&translationHandle)!=Resources::Result::Success)throw std::runtime_error("Market translations could not be registered.");
        for(const auto* path:{"data/global/ui/layouts/madmike-town-vendor/Markethd.json","data/global/ui/layouts/controller/madmike-town-vendor/Markethd.json"}) {
            const Resources::ResourceRegistration request{.structSize=Resources::ResourceRegistrationSize,.path=path,.bytes=MarketAssets::Hd,.byteCount=sizeof(MarketAssets::Hd)-1};Resources::RegistrationHandle handle{};
            if(resources->registerResource(context,&request,&handle)!=Resources::Result::Success)throw std::runtime_error("Market layout registration failed.");
        }
        for(const auto& pair:std::array<std::pair<const char*,Inventory::PageRegistrationHandle*>,2>{{{"market-stock",&stockPage},{"market-escrow",&escrowPage}}}) {
            const Inventory::PlayerPageRegistration r{.structSize=Inventory::PlayerPageRegistrationSize,.logicalId=pair.first};
            const Inventory::PlayerPageConfiguration d{.structSize=Inventory::PlayerPageConfigurationSize,.width=16,.height=16};Inventory::PlayerPageConfigurationInfo info{};info.structSize=Inventory::PlayerPageConfigurationInfoSize;
            if(inventory->registerPlayerPage(context,&r,pair.second)!=Inventory::Result::Success||inventory->configurePlayerPage(context,*pair.second,&d)!=Inventory::Result::Success||inventory->getPlayerPageConfigurationInfo(context,*pair.second,&info)!=Inventory::Result::Success||!(info.flags&Inventory::PlayerPageConfigurationInfoFlagSaveLoadProtected))throw std::runtime_error("Market needs two independent extended-save pages; no foreign page was reused.");
        }
        const Panels::PanelRegistration r{.structSize=Panels::PanelRegistrationSize,.flags=Panels::PanelFlags::CloseOnEscape|Panels::PanelFlags::GameplayLeftSlot|Panels::PanelFlags::TextEntry,.localId="Market"};
        if(panels->registerPanel(context,&r,&panel)!=Panels::Result::Success)throw std::runtime_error("Market panel registration failed.");
        const SharedEvents::UiMessageListener listener{.structSize=SharedEvents::UiMessageListenerSize,.callback=Message};SharedEvents::ListenerHandle handle{};
        TextInput::validated=true;for(const auto& guard:Native::MarketInputGuards)
            if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size())))TextInput::validated=false;
        HoverHelp::Initialize(context);
        EquipmentCompare::Initialize(context,package,definitions);
        ScrapRuntime::Cursor::marketTextMessage=TextInput::Message;
        if(!TextInput::validated)context->LogWarn("Curator Market: character input is disabled because its native input helper does not match this host.");
        if(!TextInput::RegisterKeys(context))throw std::runtime_error("Market needs the loader's keyboard listener service for native text entry.");
        if(events->registerUiMessageListener(context,&listener,&handle)!=SharedEvents::Result::Success)throw std::runtime_error("Market input registration failed.");ready.store(true);return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
}
