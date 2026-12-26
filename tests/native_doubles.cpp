#include "../src/plugin.cpp"
#include "../third_party/nlohmann/json.hpp"
namespace TownVendor {inline constexpr std::array<std::uint32_t,3> StockCodes{0x20313072,0x20323072,0x20333072};}
#include <iostream>
#include <cstdlib>
#include <thread>
#include <algorithm>
#include <chrono>
namespace ScrapTests {void __fastcall NativeBind(void*,void*) noexcept;void __fastcall NativeClientPlace(unsigned short,unsigned short,unsigned char,void*,void*) noexcept;void __fastcall ForeignActivate(void*,TownVendor::ScrapRuntime::Cell) noexcept;void* __fastcall ForeignCell(void*,const TownVendor::ScrapRuntime::Cell*) noexcept;void __fastcall NativeHand(TownVendor::ScrapRuntime::Cell) noexcept;}

namespace {
unsigned checks{},delegatedServices{},delegatedMenus{},delegatedStock{},generated{},createdMenus{},warnings{};
unsigned descriptorCalls{};
unsigned char* descriptorMap{};
void* descriptorNodes{};
bool single=true;
unsigned idleCalls{},thinkCalls{},interactions{},permanentCalls{};
bool permanentResult{};
unsigned priceCalls{};
int __fastcall NativePrice(void*,void*,unsigned,void*,int,int) noexcept {++priceCalls;return 99328;}
int purchaseResult{},purchaseDelegations{};
int __fastcall PurchaseAllowed(void*) noexcept {++purchaseDelegations;return purchaseResult;}
bool __fastcall Permanent(unsigned char,unsigned char,int,void*) noexcept {++permanentCalls;return permanentResult;}
std::string configText="[town-vendor]\nenabled = true\n[iht]\nexclude = false\n";
struct TestUnit:TownVendor::Head {unsigned mode{1};std::array<unsigned char,40> padding{};void* path{};};
TestUnit merchant{{1,1075,501}},gheed{{1,147,502}},player{{0,6,503}};
struct GeneratedUnit {TownVendor::Head head;unsigned mode{0};void* data{};std::array<unsigned char,0x60> itemData{};};
std::deque<GeneratedUnit> generatedUnits;
std::array<unsigned char,16> merchantPath{},playerPath{};
unsigned __fastcall Slot() noexcept {return 0;}
void* __fastcall Local(unsigned) noexcept {return &player;}
void Points(unsigned short px,unsigned short py,unsigned short nx=100,unsigned short ny=100) {
    merchant.path=merchantPath.data();player.path=playerPath.data();
    std::memcpy(merchantPath.data()+2,&nx,2);std::memcpy(merchantPath.data()+6,&ny,2);
    std::memcpy(playerPath.data()+2,&px,2);std::memcpy(playerPath.data()+6,&py,2);
}
void Check(bool,const char*);
unsigned stockSessionCalls{};void __fastcall StockSession(void*,void*,void*,unsigned char) noexcept {++stockSessionCalls;}
unsigned walkCalls{},walkSetupCalls{},aiSchedules{},aiDeletes{};
void __fastcall ScheduleAi(void*,void* unit,int type,unsigned frame,int a,int b,int c) noexcept {Check(unit==&merchant&&type==2&&frame==112&&!a&&!b&&!c,"walking keeps native AI timers scheduled without changing animation mode");++aiSchedules;}
void __fastcall DeleteAi(void*,void* unit,int type,int flags) noexcept {Check(unit==&merchant&&type==2&&flags==0,"AI scheduling replaces only this NPC think event");++aiDeletes;}bool walkBlocked{},walkPrepared{};TownVendor::WorldPoint walkTarget{};
void __fastcall SetupWalk(void* unit,int path,int velocity,unsigned char distance) noexcept {
    Check(unit==&merchant&&path==7&&velocity==-20&&distance==0,"wandering uses native path setup with a minus 20 percent velocity modifier");++walkSetupCalls;walkPrepared=true;
}
int __fastcall Walk(void*,void*,int x,int y) noexcept {
    ++walkCalls;walkTarget={x,y};Check(walkPrepared,"every walk attempt is preceded by native path setup");walkPrepared=false;
    if(walkBlocked||std::max(std::abs(x-100),std::abs(y-100))<=3)return 0;
    merchant.mode=2;return 1;
}
TownVendor::ServiceRecord donor=TownVendor::MakeService(147,true);
std::array<unsigned char,0x78> record{};
std::vector<std::uint32_t> codes;
std::vector<std::string> labels;
std::vector<TownVendor::ActionFn> actions;
D2RL::Threads::Callback queued{};
unsigned staged{},commits{},cancels{},failAt{};
std::vector<std::uint64_t> inlineRvas;
std::vector<unsigned char> monsterTable(1080*0x1fc);
std::array<unsigned char,0x1c0> itemRow{};
std::array<unsigned char,0xe8> ringRow{};
unsigned char nativePage=0xff;
unsigned gridDelegations{},classDelegations{},relaysStaged{};
bool missingToken=false,badLayout=false;
void Check(bool ok,const char* name){++checks;if(!ok){std::cerr<<"FAILED: "<<name<<'\n';std::exit(1);}}
void __fastcall Think(void*,void*,void*) noexcept {++thinkCalls;}
std::uintptr_t __fastcall Interact(void*,int id) noexcept {Check(id==-1,"AI checks actual NPC interaction count");return interactions;}
void __fastcall Idle(void*,void* unit,int frames) noexcept {Check(unit==&merchant&&frames==12,"Curator idle keeps normal neutral animation and schedules another tick");merchant.mode=1;++idleCalls;}
void __cdecl Log(const D2RL::PluginContext*,const char*) noexcept {}
void __cdecl Warn(const D2RL::PluginContext*,const char*) noexcept {++warnings;}
bool __cdecl Config(const D2RL::PluginContext*,char* output,std::uint32_t size,std::uint32_t*) noexcept {
    if(size<=configText.size())return false;
    std::memcpy(output,configText.c_str(),configText.size()+1);return true;
}
bool __fastcall Offline() noexcept {return single;}
bool __fastcall Action() noexcept {return true;}
const TownVendor::ServiceRecord* __fastcall Service(unsigned char,int) noexcept {++delegatedServices;return &donor;}
void __fastcall Build(unsigned char) noexcept {++delegatedMenus;}
void __fastcall Fill(void*,void*,void*) noexcept {++delegatedStock;}
void __fastcall Descriptors(unsigned char,void*) noexcept {
    ++descriptorCalls;
    if(descriptorMap)std::memcpy(descriptorMap+0x58,&descriptorNodes,sizeof(descriptorNodes));
}
void* __fastcall Unit(unsigned id,unsigned type) noexcept {
    if(type!=1)return nullptr;
    return id==merchant.id?&merchant:id==gheed.id?&gheed:nullptr;
}
unsigned char __fastcall Bank(void*) noexcept {return 2;}
void* __fastcall Record(void*,void*,int* index) noexcept {*index=0;return record.data();}
int __fastcall Stat(void*,int,int) noexcept {return 30;}
unsigned char __fastcall Page(void*) noexcept {return nativePage;}
int __fastcall Class(void* unit,const char*,unsigned) noexcept {++classDelegations;return static_cast<int>(static_cast<TownVendor::Head*>(unit)->classId);}
int __fastcall Grid(void*,void*,int,int*,int*,unsigned char) noexcept {++gridDelegations;return 1;}
void* __fastcall Generate(void* npc,std::uint32_t code,void*,int fourth,int quality,int itemLevel,int playerLevel) noexcept {
    Check(npc==&merchant&&fourth==0&&quality==2&&itemLevel==1&&playerLevel==1,"native stock ABI");
    const auto found=std::find(TownVendor::StockCodes.begin(),TownVendor::StockCodes.end(),code);
    Check(found!=TownVendor::StockCodes.end(),"stock item is one of the three tokens");
    const auto index=static_cast<unsigned>(found-TownVendor::StockCodes.begin());
    TownVendor::Head item{4,100+index,600+index};
    if(TownVendor::StorePage(&item)==0xff)return nullptr; // Native generator rejects this page.
    Check(TownVendor::StorePage(&item)==TownVendor::CategoryPage(index,3),"configured stock goes to its named category page");
    codes.push_back(code);++generated;
    auto& unit=generatedUnits.emplace_back();unit.head={4,100+index,600+generated};unit.data=unit.itemData.data();return &unit;
}
void __fastcall Position(int* position) noexcept {position[0]=100;position[1]=200;}
void* __fastcall Create(int x,int y,TownVendor::ActionFn first,TownVendor::ActionFn second,int style,int flags) noexcept {
    Check(x==100&&y==200&&first==Action&&second==Action&&style==0&&flags==1,"native menu ABI");
    ++createdMenus;return &player;
}
void* __fastcall Entry(void*,const char* text,int,int,TownVendor::ActionFn action,int) noexcept {
    labels.emplace_back(text);actions.push_back(action);return &player;
}
std::uint16_t __fastcall StringId(const D2RL::Reimplementations::StringView* view,std::uint16_t) noexcept {
    const std::string_view key(view->data,view->size);
    return key==TownVendor::NpcNameKey?65000:key=="NPCMenuTrade"?3396:key=="MadMikeVendorModStock"?65003:key=="MadMikeVendorTestingStock"?65004:key=="MadMikeVendorScrap"?65005:key=="MadMikeMarket"?65010:4142;
}
const char* __fastcall StringText(std::uint16_t id) noexcept {return id==65000?"Test Merchant":id==3396?"trade":id==65003?"Mod stock":id==65004?"Testing stock":id==65005?"Salvage":id==65010?"Market":"cancel";}
D2RL::Threads::Result __cdecl Queue(const D2RL::PluginContext*,D2RL::Threads::Callback callback,void*) noexcept {
    queued=callback;return D2RL::Threads::Result::Success;
}
using MR=D2RL::Mutations::Result;
MR Step() noexcept {return ++staged==failAt?MR::Conflict:MR::Success;}
MR __cdecl Begin(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle* t) noexcept {*t=10;return MR::Success;}
MR __cdecl Inline(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle,const D2RL::Mutations::InlineHookRequest* r,D2RL::Mutations::OperationHandle* o) noexcept {
    Check(r->target&&r->expected&&r->expectedSize>=5,"guarded inline operation");
    inlineRvas.push_back(r->rva);*o=inlineRvas.size();return Step();
}
MR __cdecl Patch(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle,const D2RL::Mutations::BytePatchRequest* r,D2RL::Mutations::OperationHandle* o) noexcept {
    Check((r->rva==TownVendor::Native::GridVtableRva+26*8||r->rva==TownVendor::Native::GridVtableRva+28*8||r->rva==TownVendor::Native::GridVtableRva+32*8)
        &&r->expectedSize==8&&r->size==8&&r->expected&&r->bytes,"only reviewed grid take/put/activation slots are replaced atomically");
    *o=staged+1;return Step();
}
MR __cdecl Relay(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle,const D2RL::Mutations::RelayRequest* r,D2RL::Mutations::OperationHandle* o,std::uint64_t* rva) noexcept {
    const std::array<void*,7> targets{reinterpret_cast<void*>(TownVendor::FillStock),reinterpret_cast<void*>(TownVendor::StorePage),reinterpret_cast<void*>(TownVendor::PanelNpcClass),reinterpret_cast<void*>(TownVendor::OverflowGrid),reinterpret_cast<void*>(TownVendor::ScrapRuntime::Cursor::Frames),reinterpret_cast<void*>(TownVendor::ScrapRuntime::Cursor::Draw),reinterpret_cast<void*>(TownVendor::TownVendorPurchaseBridge)};
    const auto found=std::find(targets.begin(),targets.end(),r->target);
    Check(found!=targets.end(),"shop and cursor relay ownership");*o=4+relaysStaged++;*rva=0x3e32000+0x100*static_cast<unsigned>(found-targets.begin());return Step();
}
MR __cdecl Rel32(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle,const D2RL::Mutations::Rel32PatchRequest* r,D2RL::Mutations::OperationHandle* o) noexcept {
    const bool stock=r->rva==0x540960&&r->targetRva==0x3e32000;
    const bool page=r->rva==0x5411bf&&r->targetRva==0x3e32100;
    const bool alias=(r->rva==0x241271||r->rva==0x2414f2)&&r->targetRva==0x3e32200;
    const bool overflow=r->rva==0x54128f&&r->targetRva==0x3e32300;
    const bool cursor=(r->rva==0x14ea80&&r->targetRva==0x3e32400)||(r->rva==0x14ec7a&&r->targetRva==0x3e32500);
    const bool purchase=r->rva==0x53d976&&r->targetRva==0x3e32600;
    Check((stock||page||alias||overflow||cursor||purchase)&&r->size==5&&r->expectedSize==5,"guarded shop/cursor/purchase call operation");*o=staged+1;return Step();
}
MR __cdecl Commit(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle,D2RL::Mutations::CommitResult* r) noexcept {
    ++commits;r->result=MR::Success;return MR::Success;
}
MR __cdecl Cancel(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle) noexcept {++cancels;return MR::Success;}
MR __cdecl Original(const D2RL::PluginContext*,D2RL::Mutations::TransactionHandle,D2RL::Mutations::OperationHandle op,void** p) noexcept {
    const auto rva=inlineRvas.at(static_cast<std::size_t>(op-1));
    *p=rva==0x36f0c0?reinterpret_cast<void*>(NativePrice):rva==0x3971a0?reinterpret_cast<void*>(Service):rva==0x1147a0?reinterpret_cast<void*>(Build):rva==0x3de0e0?reinterpret_cast<void*>(Descriptors):rva==0x2aab40?reinterpret_cast<void*>(ScrapTests::NativeBind):rva==0x1c87e0?reinterpret_cast<void*>(ScrapTests::NativeClientPlace):rva==0x2c49f0?reinterpret_cast<void*>(ScrapTests::ForeignCell):rva==0x14e990?reinterpret_cast<void*>(ScrapTests::NativeHand):rva==0x502f60?reinterpret_cast<void*>(StockSession):rva==0x38c7d0?reinterpret_cast<void*>(Permanent):rva==0x5c1e80?reinterpret_cast<void*>(Think):nullptr;return MR::Success;
}
D2RL::DataTables::Result __cdecl GetTable(const D2RL::PluginContext*,D2RL::DataTables::Bank,D2RL::DataTables::TableId,D2RL::DataTables::TableView* view) noexcept {
    view->rows=monsterTable.data();view->rowSize=badLayout?0x200:0x1fc;view->rowCount=1080;view->revision=7;
    return D2RL::DataTables::Result::Success;
}
D2RL::DataTables::Result __cdecl FindCode(const D2RL::PluginContext*,D2RL::DataTables::Bank,D2RL::DataTables::TableId table,unsigned code,D2RL::DataTables::RowView* view) noexcept {
    if(table==D2RL::DataTables::TableId::ItemTypes&&code==0x676e6972) {
        view->row=ringRow.data();view->rowSize=0xe8;view->revision=7;return D2RL::DataTables::Result::Success;
    }
    if(missingToken&&code==TownVendor::StockCodes[1])return D2RL::DataTables::Result::NotFound;
    view->row=itemRow.data();view->rowSize=0x1c0;view->revision=7;
    for(unsigned i=0;i<TownVendor::StockCodes.size();++i)if(TownVendor::StockCodes[i]==code)view->rowIndex=100+i;
    return D2RL::DataTables::Result::Success;
}
}

#include "native_trade_action.h"
#include "config_cases.h"
#include "native_shop_ui.h"
#include "shop_sales_cases.h"
#include "native_purchase_cases.h"
#include "market_graphic_cases.h"
#include "scrap_cases.h"
#include "recipe_file_cases.h"
#include "lottery_cases.h"
#include "market_cases.h"
#include "completed_cases.h"
#include "paths_cases.h"
#include "market_portable.h"
#include "transmog_menu_cases.h"

#include "stock_switch_cases.h"
int main(int argc,char** argv) {
    try {
    using namespace TownVendor;
    D2RL::PluginApi api{};api.apiSize=D2RL::PluginApiSize;
    api.logInfo=Log;api.logWarn=Warn;api.logError=Warn;api.readConfig=Config;
    D2RL::PluginContext context{};context.contextSize=D2RL::PluginContextSize;context.abiVersion=D2RL_PLUGIN_ABI_VERSION;context.api=&api;
    owner=&context;
    PortableMarketTests::Run();
    MarketTests::LoadingViewCases();
    MarketTests::BundleRenderCases();
    MarketTests::DamageCases();
    MarketTests::LayeredCases();
    MarketTests::CommunityCases();
    MarketTests::HistoryCases();
    MarketTests::SettlementCases();
    MarketTests::HoverTests::Run();
    MarketTests::SnapshotRegression();
    MarketTests::RepairRegression();
    MarketTests::SuperiorParserRegression();
    MarketTests::WeaponQuantityRegression();
    MarketTests::NewestRowsRegression();
    MarketTests::CompactionCases();
    MarketTests::ComparisonCases();
    if(argc==6&&std::string_view(argv[1])=="--compaction-audit"){MarketTests::CompactionAudit(std::filesystem::path(argv[2]),std::filesystem::path(argv[3]),std::filesystem::path(argv[4]),std::filesystem::path(argv[5]));return 0;}
    if(argc==3&&std::string_view(argv[1])=="--completed"){CompletedTests::Run(std::filesystem::path(argv[2]));std::cout<<checks<<" completed-stock checks passed.\n";return 0;}
    if(argc==4&&std::string_view(argv[1])=="--completed-price-audit"){CompletedTests::Prices(std::filesystem::path(argv[2]),std::filesystem::path(argv[3]));return 0;}
    if(argc==4&&std::string_view(argv[1])=="--basic-shop-prices"){MarketTests::BasicShopQuoteAudit(std::filesystem::path(argv[2]),std::filesystem::path(argv[3]));return 0;}
    if(argc==4&&std::string_view(argv[1])=="--jewel-pool"){MarketBulkTests::Audit(std::filesystem::path(argv[2]),std::filesystem::path(argv[3]));return 0;}
    if(argc>1){RecipeFileTests::Run(std::filesystem::path(argv[1]));LotteryTests::Run(std::filesystem::path(argv[1]));MarketTests::Run(std::filesystem::path(argv[1]));CompletedTests::Run(std::filesystem::path(argv[1]));PathTests::Run(std::filesystem::path(argv[1]));}
    NativeTradeTest::Run();
    ConfigTests::Run();
    StockSettings readSettings;std::string configError;
    Check(ReadSettings(owner,readSettings,configError)&&readSettings.enabled,"read enabled and IHT false");
    configText="[town-vendor]\nenabled = false\n[iht]\nexclude = true\n";
    Check(ReadSettings(owner,readSettings,configError)&&!readSettings.enabled,"read disabled and IHT true");
    configText="[town-vendor]\nenabled = 12\n";
    Check(!ReadSettings(owner,readSettings,configError),"refuse invalid boolean");
    stockSettings.entries={{StockCodes[0],1,0},{StockCodes[1],1,1},{StockCodes[2],1,2}};
    if(argc>1) {
        Catalog actual;
        Check(ReadCatalog(std::filesystem::path(argv[1]),actual),"read staged real catalog");
        Check(actual.npcClass==1075&&actual.monsterRows==1080&&actual.npcClasses==std::array<int,5>{1075,1076,1077,1078,1079}
            &&actual.markerClasses==std::array<int,5>{266,251,401,408,521},"resolve five independent town identities without counting the Expansion separator");
    }
    catalog.npcClass=1075;catalog.npcClasses={1075,1076,1077,1078,1079};catalog.monsterRows=1080;catalog.markerClasses={266,251,401,408,521};
    for(unsigned i=0;i<catalog.npcClasses.size();++i){traders[i]=MakeService(catalog.npcClasses[i],true);inactives[i]=MakeService(catalog.npcClasses[i],false);}
    const auto* raw=reinterpret_cast<unsigned char*>(&trader);
    Check(trader.npcClass==1075&&raw[8]==1&&raw[7]==0&&raw[9]==0&&raw[0xb]==0,"Trade-only services");
    int cache=0;std::memcpy(&cache,raw+0x18,4);
    Check(cache==-1,"independent stock does not borrow vendor columns");
    offline=Offline;originalService.store(Service);originalBuild.store(Build);originalFill=Fill;
    installed.store(true);configured.store(true);bankReady[2].store(true);
    Check(ResolveService(2,147)==&donor&&delegatedServices==1,"delegate Gheed service unchanged");
    Check(ResolveService(2,1075)==&trader&&delegatedServices==1,"own trader record");
    for(unsigned i=1;i<5;++i)Check(ResolveService(2,catalog.npcClasses[i])==&traders[i]&&traders[i].npcClass==catalog.npcClasses[i],"every town has a separate merchant service identity");
    Check(ResolveService(1,1075)==&inactive,"Classic is unavailable");
    single=false;Check(ResolveService(2,1075)==&inactive,"TCP/IP prototype is unavailable");single=true;
    configured.store(false);Check(ResolveService(2,1075)==&inactive,"disabled service is unavailable");configured.store(true);
    std::vector<unsigned char> image(0x2a89000);
    imageBase=reinterpret_cast<std::uintptr_t>(image.data());
    originalNpcThink.store(Think);interactionCount=Interact;idleNpc=Idle;unitBank=Bank;
    ThinkNpc(nullptr,&merchant,nullptr);Check(idleCalls==1&&thinkCalls==0,"idle Curator does not run proximity-facing AI");
    *At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=merchant.id;*At<void**>(0x2a487b0)=reinterpret_cast<void*>(1);ThinkNpc(nullptr,&merchant,nullptr);Check(idleCalls==1&&thinkCalls==1,"interacting Curator retains native facing and dialogue AI");
    *At<unsigned*>(0x2a48760)=0;*At<void**>(0x2a487b0)=nullptr;ThinkNpc(nullptr,&gheed,nullptr);Check(thinkCalls==2,"other NPCs retain native proximity behavior");
    single=false;ThinkNpc(nullptr,&merchant,nullptr);Check(thinkCalls==3,"unsupported game mode delegates native AI unchanged");single=true;
    *At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=gheed.id;
    const auto idleBefore=idleCalls;interactions=99;ThinkNpc(nullptr,&merchant,nullptr);
    Check(idleCalls==idleBefore+1,"proximity AI entries and another NPC conversation cannot make Curator face the player");
    *At<unsigned*>(0x2a48760)=0;interactions=0;
    localSlot=Slot;localUnit=Local;Points(103,100);walkNpc=Walk;setupWalk=SetupWalk;scheduleAi=ScheduleAi;deleteAi=DeleteAi;std::array<unsigned char,0x180> aiGame{};const unsigned aiFrame=100;std::memcpy(aiGame.data()+0x170,&aiFrame,4);
    for(unsigned n=0;n<5;++n)ThinkNpc(aiGame.data(),&merchant,nullptr);
    Check(walkCalls==1&&walkTarget.x==95&&walkTarget.y==100,"idle wandering uses a collision-checked native path beyond the native close-enough radius while staying within five units of its spawn anchor");
    const auto stopped=idleCalls;ThinkNpc(aiGame.data(),&merchant,nullptr);
    Check(walkCalls==1&&idleCalls==stopped,"an active walk is not reset to neutral on subsequent AI ticks");
    const auto beforeStall=idleCalls;
    for(unsigned n=0;n<7;++n)ThinkNpc(aiGame.data(),&merchant,nullptr);
    Check(idleCalls==beforeStall+1&&aiSchedules==aiDeletes,"a stationary walking mode is recovered instead of freezing NPC AI indefinitely");
    merchant.mode=1;walkBlocked=true;
    for(unsigned n=0;n<5;++n)ThinkNpc(aiGame.data(),&merchant,nullptr);
    Check(walkCalls==5&&idleCalls>stopped,"blocked wander candidates fall back to idle without moving or teleporting");
    scrapInteractionNpc.store(merchant.id);const auto held=walkCalls;
    for(unsigned n=0;n<8;++n)ThinkNpc(aiGame.data(),&merchant,nullptr);
    Check(walkCalls==held,"the Curator stays still while his Scrap service is in use");
    scrapInteractionNpc.store(0);walkBlocked=false;Points(103,100);

    std::array<unsigned char,0xa0> room{};
    std::array<unsigned char,0x200> level{};
    std::array<unsigned char,0x10> preset{};
    std::array<unsigned char,0x68> map{};
    std::array<unsigned char,0x30> node{},objectNode{},donorNode{};
    auto* levelPointer=level.data();auto* nodePointer=node.data();auto* objectPointer=objectNode.data();
    auto* presetPointer=preset.data();auto* mapPointer=map.data();auto* donorPointer=donorNode.data();
    std::memcpy(room.data()+0x90,&levelPointer,8);std::memcpy(room.data()+0x40,&presetPointer,8);
    std::memcpy(preset.data()+8,&mapPointer,8);
    // The captured materializer publishes to map+0x58. Room+0x98 stays empty
    // until the later native distributor (0x3DE420) moves these same nodes.
    descriptorMap=map.data();descriptorNodes=nodePointer;
    const unsigned town=1,monsterType=1,objectType=2,marker=266;
    std::memcpy(level.data()+0x1f8,&town,4);std::memcpy(node.data()+0x20,&monsterType,4);
    std::memcpy(node.data()+4,&marker,4);std::memcpy(node.data()+0x10,&objectPointer,8);
    std::memcpy(objectNode.data()+4,&marker,4);std::memcpy(objectNode.data()+0x20,&objectType,4);
    std::memcpy(objectNode.data()+0x10,&donorPointer,8);
    std::memcpy(donorNode.data(),&gheed,sizeof(Head));std::memcpy(donorNode.data()+0x20,&monsterType,4);
    originalDescriptors.store(Descriptors);PrepareDescriptors(2,room.data());
    unsigned converted{},untouched{};std::memcpy(&converted,node.data()+4,4);std::memcpy(&untouched,objectNode.data()+4,4);
    Check(descriptorCalls==1&&converted==1075&&untouched==266,"map marker converts after native materialization while room list is empty");
    Check(*reinterpret_cast<void**>(room.data()+0x98)==nullptr,"conversion does not depend on room list or add a new node");
    std::memcpy(&untouched,donorNode.data()+4,4);Check(untouched==gheed.classId,"existing Gheed descriptor stays unchanged");
    PrepareDescriptors(2,room.data());
    std::memcpy(&converted,node.data()+4,4);Check(converted==1075,"repeated materialization preserves the converted merchant");
    for(unsigned act=1;act<TownLevels.size();++act) {
        const auto levelId=TownLevels[act];const auto actMarker=static_cast<unsigned>(catalog.markerClasses[act]);
        std::memcpy(level.data()+0x1f8,&levelId,4);std::memcpy(node.data()+4,&actMarker,4);
        PrepareDescriptors(2,room.data());std::memcpy(&converted,node.data()+4,4);
        Check(converted==static_cast<unsigned>(catalog.npcClasses[act]),"each remaining town converts its reserved marker to its separate NPC identity");
        std::memcpy(node.data()+4,&marker,4);PrepareDescriptors(2,room.data());std::memcpy(&converted,node.data()+4,4);
        Check(converted==266,"a different act's marker is never converted in this town");
    }
    const unsigned wilderness=2;std::memcpy(level.data()+0x1f8,&wilderness,4);std::memcpy(node.data()+4,&marker,4);
    PrepareDescriptors(2,room.data());std::memcpy(&converted,node.data()+4,4);
    Check(descriptorCalls==11&&converted==266,"placement does not change other levels");
    std::memcpy(level.data()+0x1f8,&town,4);bankReady[2].store(false);
    PrepareDescriptors(2,room.data());std::memcpy(&converted,node.data()+4,4);
    Check(converted==266,"unvalidated bank never changes map nodes");bankReady[2].store(true);
    mapPointer=nullptr;std::memcpy(preset.data()+8,&mapPointer,8);
    PrepareDescriptors(2,room.data());std::memcpy(&converted,node.data()+4,4);
    Check(converted==266,"missing preset map fails closed");
    clientUnit=Unit;unitBank=Bank;menuPosition=Position;createMenu=Create;addEntry=Entry;
    stringId=StringId;stringText=StringText;tradeAction=Action;cancelAction=Action;
    const D2RL::ThreadService scheduler{D2RL::ThreadServiceSize,D2RL::ThreadService::AbiVersion,Queue,nullptr};threads=&scheduler;
    *At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=gheed.id;
    BuildMenu(2);Check(delegatedMenus==1&&!queued,"other NPC uses original menu");
    *At<unsigned*>(0x2a4875c)=merchant.id;
    BuildMenu(2);Check(queued&&createdMenus==0,"custom menu waits for SDK UI queue");
    queued(owner,nullptr);
    Check(createdMenus==1&&labels==std::vector<std::string>{"Test Merchant","trade","cancel"},"own Trade and Cancel menu");
    Check(actions.size()==3&&!actions[0]&&actions[1]==tradeAction&&actions[2]==cancelAction,"native action callbacks retained");
    *At<void**>(0x2a487b0)=nullptr;
    queued=nullptr;BuildMenu(2);*At<unsigned*>(0x2a4875c)=gheed.id;queued(owner,nullptr);
    Check(createdMenus==1,"stale NPC menu request is discarded");
    labels.clear();actions.clear();*At<unsigned*>(0x2a4875c)=merchant.id;
    ScrapRuntime::ready.store(true);MarketRuntime::ready.store(true);BuildMenu(2);queued(owner,nullptr);
    Check(labels==std::vector<std::string>{"Test Merchant","trade","Salvage","Market","cancel"},"Trade, Salvage and Market coexist as separate native conversation options");
    Check(actions.size()==5&&actions[2]==ScrapRuntime::Open&&actions[3]==MarketRuntime::Open,"Salvage and Market retain distinct panel callbacks");
    for(unsigned mask=0;mask<8;++mask) {
        labels.clear();actions.clear();*At<void**>(0x2a487b0)=nullptr;
        stockSettings.hasShop=(mask&1)!=0;ScrapRuntime::ready.store((mask&2)!=0);MarketRuntime::ready.store((mask&4)!=0);
        BuildMenu(2);queued(owner,nullptr);std::vector<std::string> expected{"Test Merchant"};
        if(mask&1)expected.push_back("trade");if(mask&2)expected.push_back("Salvage");if(mask&4)expected.push_back("Market");expected.push_back("cancel");
        Check(labels==expected,"the native conversation includes only the selected sections for every combination");
    }
    TransmogMenuTests::Run();
    stockSettings.hasShop=true;
    ScrapRuntime::ready.store(false);MarketRuntime::ready.store(false);*At<void**>(0x2a487b0)=nullptr;
    std::array<unsigned char,0x110> game{};game[0x106]=2;
    const std::uint16_t classId=1075;std::memcpy(record.data(),&classId,2);
    npcRecord=Record;generateItem=Generate;originalStorePage=Page;originalFreeGrid=Grid;
    for(unsigned i=0;i<StockCodes.size();++i)stockClasses[2][i].store(100+i);
    Head token{4,100,600},otherToken{4,101,601},wrongType{1,100,600};
    Check(StorePage(&token)==0xff,"quest item page unchanged outside merchant generation");
    {
        const StockPageScope outer(100,3);
        Check(StorePage(&token)==3,"matching token gets the scoped shop page");
        Check(StorePage(&otherToken)==0xff&&StorePage(&wrongType)==0xff,"other identities and unit types keep their native page");
        nativePage=1;Check(StorePage(&token)==3,"explicit category overrides a native shop page inside generation");nativePage=0xff;
        Check(OverflowGrid(nullptr,&token,5,nullptr,nullptr,2)==0&&gridDelegations==0,"full category cannot overflow into the next named category");
        Check(OverflowGrid(nullptr,&otherToken,5,nullptr,nullptr,2)==1&&gridDelegations==1,"unrelated nested generation preserves native overflow");
        bool unrelatedThreadChanged=true;
        std::thread isolated([&](){unrelatedThreadChanged=StorePage(&token)!=0xff;});isolated.join();
        Check(!unrelatedThreadChanged,"other threads never inherit merchant stock scope");
        {const StockPageScope nested(101,2);Check(StorePage(&otherToken)==2&&StorePage(&token)==0xff,"nested generation has its own identity and page");}
        Check(StorePage(&token)==3,"nested scope restores outer stock context");
    }
    Check(StorePage(&token)==0xff,"stock scope restores native quest-item behavior");
    Check(OverflowGrid(nullptr,&token,5,nullptr,nullptr,2)==1&&gridDelegations==2,"other vendors keep native overflow");
    FillStock(game.data(),&player,&gheed);Check(delegatedStock==1&&generated==0,"other vendor fill unchanged");
    FillStock(game.data(),&player,&merchant);
    Check(generated==3&&codes==std::vector<std::uint32_t>(StockCodes.begin(),StockCodes.end()),"exact three-token independent stock");
    Check(StorePage(&token)==0xff,"stock generation leaves no shop-page override behind");
    PurchaseCases(game.data());
    StockSwitchTests::Run(game.data());
    GraphicTests::Run();
    configured.store(false);FillStock(game.data(),&player,&merchant);Check(generated==3,"disabled stock does not generate");
    configured.store(true);single=false;FillStock(game.data(),&player,&merchant);Check(generated==3,"TCP/IP stock does not generate");single=true;
    NativeShopUiTest::Run(game.data());
    ShopSalesTests::Run();
    const auto before=generation.load();
    D2RL::Lifecycle::GameplayEvent event{};event.structSize=D2RL::Lifecycle::GameplayEventSize;event.kind=D2RL::Lifecycle::GameplayEventKind::GameLeft;
    menuPending.store(true);Gameplay(owner,&event,nullptr);
    Check(!menuPending.load()&&generation.load()==before+1,"session cleanup invalidates pending menu");
    Check(D2RLoaderGetPluginInfo()->flags==Info.flags&&std::string_view(Info.author)=="MadMike","plugin metadata");
    D2RL::DataTableService tableService{};tableService.getTable=GetTable;tableService.findRowByCode=FindCode;dataTables=&tableService;
    const std::uint16_t nameId=65000;
    for(const auto npcClass:catalog.npcClasses) {
        std::memcpy(monsterTable.data()+static_cast<unsigned>(npcClass)*0x1fc+0x36,&nameId,2);
        monsterTable[static_cast<unsigned>(npcClass)*0x1fc+0x3d]=2;
    }
    D2RL::Lifecycle::DataTablesLoadedEvent loaded{};loaded.structSize=D2RL::Lifecycle::DataTablesLoadedEventSize;loaded.revision=7;
    TablesLoaded(owner,&loaded,nullptr);Check(Ready(2)&&Ready(3),"compiled NPC identity, tokens and stock page enable both expansion banks");
    Check(stockClasses[3][2].load()==102,"compiled configured stock identities are retained by value");
    missingToken=true;TablesLoaded(owner,&loaded,nullptr);Check(!Ready(2)&&!Ready(3),"missing stock token keeps Trade unavailable");missingToken=false;
    badLayout=true;TablesLoaded(owner,&loaded,nullptr);Check(!Ready(2)&&!Ready(3),"unvalidated row layout is refused");badLayout=false;
    loaded.revision=8;TablesLoaded(owner,&loaded,nullptr);Check(!Ready(2)&&!Ready(3),"stale table revisions are refused");loaded.revision=7;
    originalPermanent.store(Permanent);const auto savedStock=stockSettings;
    stockSettings.entries={{StockCodes[0],1,0},{StockCodes[1],1,1}};
    bankReady[2].store(true);stockClasses[2][0].store(901);stockClasses[2][1].store(902);
    Head modItem{4,901,701},unlisted{4,904,703};
    for(int vendor=1075;vendor<=1079;++vendor)Check(PermanentStock(2,0,vendor,&modItem),"configured stock remains permanent for each Curator");
    Check(!PermanentStock(2,0,1075,&unlisted)&&!PermanentStock(2,0,147,&modItem),"unconfigured items and other vendors retain native stock behavior");
    Check(!PermanentStock(1,0,1075,&modItem)&&!PermanentStock(2,3,1075,&modItem),"unsupported bank or difficulty cannot activate persistence");
    Check(!PermanentStock(2,0,1075,nullptr)&&!PermanentStock(2,0,1075,&player),"invalid units delegate safely");
    single=false;Check(!PermanentStock(2,0,1075,&modItem),"multiplayer retains native stock behavior");single=true;
    configured=false;Check(!PermanentStock(2,0,1075,&modItem),"disabled plugin delegates native behavior");configured=true;
    permanentResult=true;Check(PermanentStock(2,0,147,&unlisted),"other native permanent items stay permanent");permanentResult=false;
    Check(permanentCalls==9,"unmatched persistence queries delegate once");stockSettings=savedStock;
    D2RL::MutationService mutations{};
    mutations.beginTransaction=Begin;mutations.stageInlineHook=Inline;mutations.stageRelay=Relay;
    mutations.stageBytePatch=Patch;mutations.stageRel32Patch=Rel32;mutations.commit=Commit;mutations.getInlineHookOriginal=Original;mutations.cancelTransaction=Cancel;
    Check(Install(owner,&mutations)&&commits==1&&cancels==0&&staged==16,"eleven production hooks and five owned relays commit together");
    Check(inlineRvas==std::vector<std::uint64_t>{0x3971a0,0x1147a0,0x3de0e0,0x38c7d0,0x5c1e80},"only intended inline targets");
    {stockSettings.alternateEntries=stockSettings.entries;staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=0;
    Check(Install(owner,&mutations)&&staged==17&&commits==1&&std::find(inlineRvas.begin(),inlineRvas.end(),0x502f60)!=inlineRvas.end(),"a second configured inventory adds only the guarded native shop-session hook");stockSettings.alternateGoldPrice=1;staged=commits=cancels=relaysStaged=0;inlineRvas.clear();
    Check(Install(owner,&mutations)&&staged==18&&commits==1&&std::find(inlineRvas.begin(),inlineRvas.end(),0x36f0c0)!=inlineRvas.end(),"explicit alternate pricing guards the shared client/server quote seam in the same transaction");
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=5;Check(!Install(owner,&mutations)&&!commits&&cancels==1,"a price hook conflict cancels installation atomically");
    stockSettings.alternateEntries.clear();stockSettings.alternateGoldPrice=0;}
    {const auto priorReady=ShopSales::ready.load();const auto priorPut=ScrapRuntime::nextPut,priorTake=ScrapRuntime::nextTake;const auto priorActivate=ScrapRuntime::nextActivate;
    ShopSales::ready=true;ScrapRuntime::nextPut=ShopSalesTests::Put;ScrapRuntime::nextTake=ShopSalesTests::Put;ScrapRuntime::nextActivate=ShopSalesTests::Activate;staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=0;
    Check(Install(owner,&mutations)&&staged==18&&commits==1&&inlineRvas.size()==5,"shop-only configuration installs sale input guards without requiring Salvage or Market");
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=5;Check(!Install(owner,&mutations)&&!commits&&cancels==1,"a shop input-route conflict cancels installation atomically");
    ShopSales::ready=priorReady;ScrapRuntime::nextPut=priorPut;ScrapRuntime::nextTake=priorTake;ScrapRuntime::nextActivate=priorActivate;}
    {const auto priorMarket=MarketRuntime::ready.load();MarketRuntime::ready=true;staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=0;
    Check(Install(owner,&mutations)&&staged==17&&commits==1&&relaysStaged==5&&std::find(inlineRvas.begin(),inlineRvas.end(),Native::ClientPlaceRva)!=inlineRvas.end(),"Market installs its witnessed client page routing even when Scrap is disabled");MarketRuntime::ready=priorMarket;}
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=2;
    Check(!Install(owner,&mutations)&&commits==0&&cancels==1,"staging conflict cancels without commit");
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=16;
    Check(!Install(owner,&mutations)&&commits==0&&cancels==1,"final overflow-call conflict cancels the entire transaction");
    if(argc>1)ScrapTests::Run(std::filesystem::path(argv[1]));
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=0;ScrapRuntime::ready.store(true);ScrapRuntime::nextPut=ScrapRuntime::Put;ScrapRuntime::nextTake=ScrapRuntime::Take;ScrapRuntime::nextActivate=ScrapTests::ForeignActivate;
    Check(Install(owner,&mutations)&&staged==22&&commits==1&&cancels==0,"enabled Scrap commits binding, cursor routes, client placement, activation and cell lookup atomically");
    Check(inlineRvas.size()==8&&std::set<std::uint64_t>(inlineRvas.begin(),inlineRvas.end())==std::set<std::uint64_t>{0x3971a0,0x1147a0,0x3de0e0,0x2aab40,0x1c87e0,0x2c49f0,0x38c7d0,0x5c1e80},"only the reviewed Scrap native entries are added");
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=6;
    Check(!Install(owner,&mutations)&&commits==0&&cancels==1,"a Scrap grid-hook conflict cancels the entire mutation transaction");
    staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=0;ScrapRuntime::Cursor::available.store(true);
    Check(Install(owner,&mutations)&&staged==27&&commits==1&&cancels==0&&relaysStaged==7,"single-item cursor and Scrap input commit all 20 sites and seven relays atomically");
    Check(std::find(inlineRvas.begin(),inlineRvas.end(),0x14e990)!=inlineRvas.end(),"cursor renderer is the only additional inline target");
    for(unsigned failure:{10u,11u,12u,13u,14u,26u,27u}) {
        staged=commits=cancels=relaysStaged=0;inlineRvas.clear();failAt=failure;
        Check(!Install(owner,&mutations)&&commits==0&&cancels==1,"a cursor/relay/call staging failure cancels the entire transaction");
    }
    ScrapRuntime::Cursor::available.store(false);ScrapRuntime::ready.store(false);
    std::cout<<checks<<" checks passed; captured native Trade callback and UI/stock doubles, no game launched.\n";
    }catch(const std::exception& error){std::cerr<<"Test exception: "<<error.what()<<'\n';return 1;}
}

