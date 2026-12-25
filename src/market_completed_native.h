#pragma once
#include "market_completed_witnesses.h"
namespace TownVendor::MarketCompletedNative {
using namespace D2RL;
using FindFn=void*(__fastcall*)(void*,unsigned,unsigned) noexcept;
using RemoveFn=int(__fastcall*)(void*) noexcept;
using PlaceFn=int(__fastcall*)(void*,void*,unsigned) noexcept;
using UnitFn=void(__fastcall*)(void*) noexcept;
using PairFn=void(__fastcall*)(void*,void*) noexcept;
using EffectsFn=void(__fastcall*)(unsigned char,void*,void*,unsigned) noexcept;
using ApplyFn=int(__fastcall*)(void*,void*,unsigned) noexcept;
using ModeFn=void(__fastcall*)(void*,unsigned) noexcept;
using PageFn=void(__fastcall*)(void*,unsigned char) noexcept;
using SeasonFn=bool(__fastcall*)(void*,short,short) noexcept;
using InventoryFn=void*(__fastcall*)(void*,const char*,unsigned) noexcept;
using PointerFn=void*(__fastcall*)(void*) noexcept;
FindFn find{};RemoveFn remove{};PlaceFn place{};UnitFn allocate{};PairFn link{};EffectsFn effects{};ApplyFn apply{};ModeFn mode{},clearPath{},bodyLocation{};PageFn page{};SeasonFn season{};InventoryFn inventory{};PointerFn first{},next{},parent{},record{};
bool verified{};const GameRuleService* rules{};unsigned singleSkillStat{UINT32_MAX};
std::map<std::string,unsigned> recipeRecords;
struct Owned {Items::ItemInfo base{};std::vector<Items::ItemInfo> runes;std::vector<ItemHandle> attached;};
thread_local std::vector<Owned> owned;
inline bool Initialize(const PluginContext* context,const ItemService* items,const MarketCompleted::Definitions& definitions) {
    singleSkillStat=definitions.singleSkillStat;recipeRecords.clear();for(const auto& [id,recipe]:definitions.recipes)recipeRecords.emplace(recipe.key,id);
    verified=HasItemServiceField(items,static_cast<unsigned>(offsetof(ItemService,editNativeItem)+sizeof(items->editNativeItem)))&&items->editNativeItem
        &&context->QueryService(&rules)==ServiceQueryResult::Success&&HasGameRuleServiceField(rules,GameRuleServiceRequiredSize)&&rules->getMaxSockets;
    for(const auto& guard:Native::CompletedGuards)if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size()))){verified=false;
        std::ostringstream message;message<<"Curator Market: completed stock disabled; native witness at RVA 0x"<<std::hex<<guard.rva<<" did not match.";context->LogWarn(message.str().c_str());}
    if(verified){find=At<FindFn>(0x48fe80);remove=At<RemoveFn>(0x38ba30);place=At<PlaceFn>(0x3856e0);allocate=At<UnitFn>(0x3861c0);link=At<PairFn>(0x2f75f0);effects=At<EffectsFn>(0x475140);apply=At<ApplyFn>(0x3d44c0);
        mode=At<ModeFn>(0x34e5f0);clearPath=At<ModeFn>(0x34ee20);bodyLocation=At<ModeFn>(0x36d730);page=At<PageFn>(0x36de20);season=At<SeasonFn>(0x403fe0);inventory=At<InventoryFn>(0x34a360);
        first=At<PointerFn>(0x388c10);next=At<PointerFn>(0x38aba0);parent=At<PointerFn>(0x38ac50);record=At<PointerFn>(0x372260);}
    return verified;
}
struct Identity {int recordId{-1};};
void __cdecl IdentifyNative(const PluginContext*,void* base,void* token) noexcept {
    auto& result=*static_cast<Identity*>(token);std::array<char,64> key{};Head h{};
    if(!verified||!Read(base,0,h)||h.type!=4||!Read(record(base),0,key)||key.back()!=0)return;
    const auto found=recipeRecords.find(key.data());if(found!=recipeRecords.end())result.recordId=static_cast<int>(found->second);
}
inline int Identify(const ItemService* items,ItemHandle item) noexcept {
    if(!verified||!items->editNativeItem)return -1;Identity result;
    return items->editNativeItem(owner,item,IdentifyNative,&result)==Items::Result::Success?result.recordId:-1;
}
struct CheckChildren {void* game{};unsigned baseId{};const std::vector<Items::ItemInfo>* runes{};bool valid{};};
inline bool Children(void* base,const CheckChildren& job) noexcept {
    Head head{};if(!Read(base,0,head)||head.type!=4||head.id!=job.baseId||find(job.game,4,job.baseId)!=base)return false;
    auto* inv=inventory(base,"Curator completed stock",0);unsigned magic{};void* ownerUnit{};
    if(!Read(inv,0,magic)||magic!=0x1020304u||!Read(inv,8,ownerUnit)||ownerUnit!=base)return false;
    auto* child=first(inv);std::size_t count=0;
    while(child&&count<job.runes->size()) {const auto& expected=job.runes->at(count);unsigned childMode{};
        if(!Read(child,0,head)||head.type!=4||head.id!=expected.runtimeId||head.classId!=expected.classId||find(job.game,4,head.id)!=child||!Read(child,0xc,childMode)||childMode!=6||parent(child)!=inv)return false;
        ++count;child=next(child);
    }return !child&&count==job.runes->size();
}
void __cdecl Verify(const PluginContext*,void* base,void* token) noexcept {auto& job=*static_cast<CheckChildren*>(token);job.valid=Children(base,job)&&record(base)!=nullptr;}
struct Insert {void* game{};Items::ItemInfo base{},rune{};int stockIndex{-1};bool success{},attached{};const char* reason{"Stock page authorization failed."};};
void __cdecl Attach(const PluginContext*,void* base,void* token) noexcept {
    auto& job=*static_cast<Insert*>(token);Head h{};
    // Custom pages are logical SDK containers. An inactive page may have no
    // native parent or a private inventory owner rather than the live player.
    // Authorize these newly created handles by their exact SDK stock page.
    if(job.stockIndex<0||job.base.container!=Items::ItemContainer::CustomPage||job.rune.container!=Items::ItemContainer::CustomPage
        ||job.base.inventoryPage!=job.stockIndex||job.rune.inventoryPage!=job.stockIndex)return;
    job.reason="Generated base identity did not match the authoritative game.";
    if(!Read(base,0,h)||h.type!=4||h.id!=job.base.runtimeId||h.classId!=job.base.classId||find(job.game,4,h.id)!=base)return;
    job.reason="Generated rune identity did not match the authoritative game.";
    auto* filler=find(job.game,4,job.rune.runtimeId);if(!Read(filler,0,h)||h.type!=4||h.id!=job.rune.runtimeId||h.classId!=job.rune.classId)return;
    unsigned magic{};job.reason="Generated stock has an invalid native parent inventory.";
    for(auto* source:{parent(base),parent(filler)})if(source&&(!Read(source,0,magic)||magic!=0x1020304u))return;
    // This byte selects the game's data-table bank, not Normal/Nightmare/Hell.
    // The native copy path passes the item's bank to the same rune helper.
    job.reason="The generated stock's data-table bank does not match the game.";
    unsigned char bank{};if(!Read(job.game,0x106,bank)||!SupportedBank(bank)||!unitBank||unitBank(base)!=bank||unitBank(filler)!=bank)return;
    auto* target=inventory(base,"Curator completed stock",0);
    if(!target){allocate(base);target=inventory(base,"Curator completed stock",0);}
    void* targetOwner{};
    if(!Read(target,0,magic)||magic!=0x1020304u||!Read(target,8,targetOwner)||targetOwner!=base){job.reason="Could not allocate the offer's socket inventory.";return;}
    // The server insertion primitive detaches only after checking its target.
    // The display-copy helper requires client-only item flags and must never
    // receive these server items. No crafting/Chronicle notification is emitted.
    if(!place(target,filler,1)){job.reason="Server socket placement refused the offer-owned rune.";return;}
    job.attached=true;clearPath(filler,0);effects(bank,filler,base,0);link(filler,base);
    mode(filler,6);bodyLocation(filler,0);page(filler,0xff);
    if(record(base)&&!apply(base,filler,0)){job.reason="Runeword properties could not be applied.";return;}
    job.success=parent(filler)==target;job.reason="Socket ownership did not match after insertion.";
}
inline Items::ItemInfo Info(const ItemService* items,ItemHandle handle) {
    Items::ItemInfo info{};info.structSize=Items::ItemInfoSize;
    if(items->getItemInfo(owner,handle,&info)!=Items::Result::Success)throw std::runtime_error("Completed offer item became unavailable.");return info;
}
inline std::string Proof(const ItemService* items,ItemHandle handle,unsigned expectedRecord,unsigned& staffmods) {
    const auto item=Info(items,handle);Items::ItemDetails detail{};detail.structSize=Items::ItemDetailsSize;std::array<Items::ItemStatValue,512> values{};
    const auto status=items->getItemDetails(owner,handle,&detail,values.data(),static_cast<unsigned>(values.size()));
    // The public details cache can omit the record for newly assembled server
    // stock. Verify the actual native recipe against the active table's key.
    if(status!=Items::Result::Success||detail.statCount>values.size()||!(detail.flags&Items::ItemDetailRuneword)||Identify(items,handle)!=static_cast<int>(expectedRecord)||item.socketedItemCount!=item.socketCount)
        throw std::runtime_error("Runeword verification failed (SDK "+std::to_string(static_cast<unsigned>(status))+", expected row "+std::to_string(expectedRecord)+", actual row "+std::to_string(detail.runewordRecordId)+", flags "+std::to_string(detail.flags)+", name "+std::to_string(detail.runewordNameId)+", filled sockets "+std::to_string(item.socketedItemCount)+"/"+std::to_string(item.socketCount)+").");
    std::map<std::pair<unsigned,unsigned>,std::int64_t> stats;staffmods=0;
    for(unsigned i=0;i<detail.statCount;++i){const auto& v=values[i];stats[{v.statId,v.layer}]+=v.value;if(v.statId==singleSkillStat&&v.value>0)++staffmods;}
    std::ostringstream stream;stream<<item.code<<','<<static_cast<unsigned>(item.quality)<<','<<item.itemLevel<<','<<item.stateFlags<<','<<item.socketCount<<','<<expectedRecord<<'\n';
    for(const auto& [key,value]:stats)stream<<key.first<<','<<key.second<<','<<value<<'\n';
    const auto text=stream.str();const auto digest=RecipeFile::Hash(std::span(reinterpret_cast<const unsigned char*>(text.data()),text.size()));
    std::string result;for(auto byte:digest){result+="0123456789abcdef"[byte>>4];result+="0123456789abcdef"[byte&15];}return result;
}
inline unsigned Build(const ItemService* items,PlayerHandle player,const MarketCompleted::Recipe& recipe,Market::CompletedPlan& plan,Owned& group,
                      Inventory::PageRegistrationHandle stockPage,int stockIndex) {
    if(!verified||authoritativeGeneration.load()!=generation.load())throw std::runtime_error("The authoritative Market game has not been validated yet.");
    auto* game=authoritativeGame.load();if(!game)throw std::runtime_error("The authoritative Market game is unavailable.");
    if(!recipe.offlineAllowed||!season(game,recipe.firstSeason,recipe.lastSeason))throw std::runtime_error("The current game does not permit this runeword recipe.");
    if(!plan.proof.empty()&&plan.runeSeeds.size()!=recipe.runes.size())throw std::runtime_error("This legacy runeword offer has no reproducible component seeds.");
    auto base=Info(items,group.base.handle);unsigned maximum{};
    if(base.container!=Items::ItemContainer::CustomPage||base.inventoryPage!=stockIndex||base.socketedItemCount||base.socketCount!=plan.sockets
        ||rules->getMaxSockets(owner,base.handle,&maximum)!=GameRules::Result::Success||maximum<plan.sockets)throw std::runtime_error("The generated base does not support this runeword's sockets.");
    if(plan.proof.empty()){plan.generation=base.generationSeed;plan.seed=base.itemSeed;}
    // Capture only inherent single-skill entries before runeword skills exist.
    Items::ItemDetails before{};before.structSize=Items::ItemDetailsSize;std::array<Items::ItemStatValue,512> initial{};unsigned inherent=0;
    if(items->getItemDetails(owner,base.handle,&before,initial.data(),static_cast<unsigned>(initial.size()))!=Items::Result::Success||before.statCount>initial.size())throw std::runtime_error("Could not capture the generated base modifiers.");
    for(unsigned i=0;i<before.statCount;++i)if(initial[i].statId==singleSkillStat&&initial[i].value>0)++inherent;inherent=std::min(inherent,3u);
    if(!plan.proof.empty()&&plan.staffmods!=inherent)throw std::runtime_error("Generated base staffmods changed during reconstruction.");plan.staffmods=inherent;
    std::vector<std::array<std::uint32_t,2>> componentSeeds;
    for(std::size_t runeIndex=0;runeIndex<recipe.runes.size();++runeIndex){const auto code=recipe.runes[runeIndex];Items::ItemCreateSpec s{};s.structSize=Items::ItemCreateSpecSize;s.code=code;s.quality=Items::Quality::Normal;s.qualityRecordId=Items::RandomQualityRecord;
        if(!plan.proof.empty()){s.seedMode=Items::SeedMode::Deterministic;s.generationSeed=plan.runeSeeds[runeIndex][0];s.itemSeed=plan.runeSeeds[runeIndex][1];}
        s.itemLevel=1;s.quantity=Items::DefaultValue;s.durability=Items::DefaultValue;s.stateFlags=Items::ItemStateIdentified;
        s.destination={.structSize=Items::ItemDestinationSize,.container=Items::ItemContainer::CustomPage,.placement=Items::Placement::Automatic,.customPageHandle=stockPage};ItemHandle handle{};
        if(items->createItem(owner,player,&s,&handle)!=Items::Result::Success||!handle)throw std::runtime_error("Could not create an offer-owned runeword component.");
        auto rune=Info(items,handle);group.runes.push_back(rune);
        if(rune.code!=code||rune.quality!=Items::Quality::Normal||rune.container!=Items::ItemContainer::CustomPage||rune.inventoryPage!=stockIndex||rune.socketedItemCount)throw std::runtime_error("Runeword component identity did not match.");
        const std::array<std::uint32_t,2> seed{rune.generationSeed,rune.itemSeed};
        if(!plan.proof.empty()&&seed!=plan.runeSeeds[runeIndex])throw std::runtime_error("Runeword component seeds changed during reconstruction.");componentSeeds.push_back(seed);
        // Refresh authorization immediately before the synchronous callback;
        // native socket ancestry is not a substitute for SDK page ownership.
        base=Info(items,base.handle);rune=Info(items,rune.handle);Insert job{game,base,rune,stockIndex};
        const auto inserted=items->editNativeItem(owner,base.handle,Attach,&job);if(job.attached)group.attached.push_back(rune.handle);
        if(inserted!=Items::Result::Success||!job.success)throw std::runtime_error(std::string(job.reason)+" (SDK "+std::to_string(static_cast<unsigned>(inserted))+").");
    }
    CheckChildren check{game,base.runtimeId,&group.runes};
    if(items->editNativeItem(owner,base.handle,Verify,&check)!=Items::Result::Success||!check.valid)throw std::runtime_error("Completed offer socket contents did not match the recipe.");
    unsigned staffmods{};const auto proof=Proof(items,base.handle,recipe.record,staffmods);
    if(!plan.proof.empty()&&proof!=plan.proof)throw std::runtime_error("Completed offer rolls changed during reconstruction; purchase refused.");
    plan.proof=proof;plan.runeSeeds=std::move(componentSeeds);return plan.staffmods;
}
inline bool Cleanup(const ItemService* items,PlayerHandle player,int stockIndex,const Market::State* state=nullptr) noexcept {
    bool good=true;
    std::vector<Owned> retained;
    for(const auto& group:owned){Items::ItemInfo root{};root.structSize=Items::ItemInfoSize;const auto status=items->getItemInfo(owner,group.base.handle,&root);
        // A successful delivery retains the complete socket tree. A stale root
        // may already have been reclaimed during paging; inspect orphaned own
        // components only after root destruction, never after delivery.
        if(status==Items::Result::Success&&(root.container!=Items::ItemContainer::CustomPage||root.inventoryPage!=stockIndex)){if(root.container!=Items::ItemContainer::Inventory){good=false;retained.push_back(group);}continue;}
        const auto protectedItem=[&](const Items::ItemInfo& item){return state&&Market::ProtectedTemporary(*state,{item.code,static_cast<unsigned>(item.quality),item.generationSeed,item.itemSeed,-1,static_cast<unsigned>(std::max(item.quantity,1))});};
        if(protectedItem(status==Items::Result::Success?root:group.base)||std::any_of(group.runes.begin(),group.runes.end(),protectedItem)){good=false;retained.push_back(group);continue;}
        if(status==Items::Result::Success){if(root.code!=group.base.code||root.runtimeId!=group.base.runtimeId||root.classId!=group.base.classId||items->destroyItem(owner,player,root.handle,Items::SocketedItemPolicy::DestroyContents)!=Items::Result::Success){good=false;retained.push_back(group);continue;}}
        else if(status!=Items::Result::StaleHandle){good=false;retained.push_back(group);continue;}
        bool orphanFailure=false;
        for(const auto& original:group.runes){
            // DestroyContents already reclaimed attached descendants. Their
            // old SDK handles need not resolve after their parent is gone.
            if(std::find(group.attached.begin(),group.attached.end(),original.handle)!=group.attached.end())continue;
            Items::ItemInfo rune{};rune.structSize=Items::ItemInfoSize;const auto read=items->getItemInfo(owner,original.handle,&rune);
            if(read==Items::Result::StaleHandle)continue;
            if(read!=Items::Result::Success||rune.code!=original.code||rune.generationSeed!=original.generationSeed
                ||!((rune.container==Items::ItemContainer::CustomPage&&rune.inventoryPage==stockIndex)||rune.container==Items::ItemContainer::Unknown)
                ||items->destroyItem(owner,player,rune.handle,Items::SocketedItemPolicy::RejectIfNotEmpty)!=Items::Result::Success){good=false;orphanFailure=true;}
        }
        if(orphanFailure)retained.push_back(group);
    }owned=std::move(retained);return good;
}
}
