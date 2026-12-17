#pragma once
std::vector<std::string> chatLines;
ChatCommands::Result chatResult=ChatCommands::Result::Success;
ChatCommands::Result __cdecl PostSale(const PluginContext*,const char* line) noexcept {
    if(chatResult==ChatCommands::Result::Success)chatLines.emplace_back(line);return chatResult;
}
std::string saleOwner="NoticeTester";bool saleHardcore{},saleIdentityValid=true;
bool saleGameThread{},saleIdentityThrows{};
Inventory::Result __cdecl SalePlayer(const PluginContext* context,PlayerHandle* out) noexcept {Check(!saleGameThread,"local player handles are acquired on the UI thread, not in the sale game task");return LocalPlayer(context,out);}
bool SaleIdentity(std::string& who,bool& hc){Check(!saleGameThread,"sale identity is captured on the UI thread");if(saleIdentityThrows)throw std::runtime_error("identity temporarily unavailable");who=saleOwner;hc=saleHardcore;return saleIdentityValid;}
inline void NotificationCases(const std::filesystem::path& directory,const M::Catalog& data) {
    using namespace TownVendor;
    const auto priorThreads=threads;const auto priorInventory=R::inventory;const auto priorItems=R::items;const auto priorChat=R::saleChat;const auto priorIdentity=R::saleIdentity;
    const auto priorStringId=stringId;const auto priorStringText=stringText;const auto priorOffline=offline;
    const bool priorSingle=single,priorGame=gameActive.load(),priorInstalled=installed.load();const auto priorGeneration=generation.load();
    const auto priorCatalog=R::catalog;const auto priorMod=R::modDirectory,priorData=R::dataDirectory;
    const auto priorPageGame=R::pageGame.load();const auto priorStock=R::stockIndex.load(),priorEscrow=R::escrowIndex.load();const auto priorPlacement=ScrapRuntime::nextClientPlace.load();
    R::pageGame=priorGeneration;R::stockIndex=11;R::escrowIndex=12;ScrapRuntime::nextClientPlace=IgnoreMarketPlacement;
    R::ResetSales();R::catalog=data;R::modDirectory=directory;R::dataDirectory=directory;R::opened=false;R::ready=true;
    single=true;gameActive=true;installed=true;offline=Offline;stringId=UiStringId;stringText=UiStringText;
    ThreadService ts{};ts.runOnGameThread=ScheduleGame;ts.runOnUiThread=ScheduleUi;threads=&ts;
    InventoryService is{};is.getLocalPlayer=SalePlayer;is.forEachInventoryItem=Enumerate;R::inventory=&is;
    ItemService its{};its.getItemInfo=Get;its.getItemDetails=Details;R::items=&its;
    ChatCommandService cs{};cs.serviceSize=ChatCommandServiceSize;cs.serviceVersion=ChatCommandService::AbiVersion;cs.postLocalLine=PostSale;R::saleChat=&cs;R::saleIdentity=SaleIdentity;
    saleOwner="NoticeTester";saleHardcore=false;saleIdentityValid=true;chatLines.clear();chatResult=ChatCommands::Result::Success;world.clear();
    const auto at=std::find_if(data.entries.begin(),data.entries.end(),[](const auto& e){return e.kind=="rune"&&e.automaticQuote;});Check(at!=data.entries.end(),"sale notification fixture has a researched eligible rune");
    M::State state;state.seed=11;state.nextId=20;state.nextRefresh=100;M::Listing listed;
    listed.id=1;listed.entry=at->id;listed.name="El Rune";listed.owner=saleOwner;listed.player=true;listed.status="active";listed.itemFlags=0;
    listed.item={at->code,at->quality,123,456,-1,1};listed.fair=100;listed.payment=M::ParsePayment(data,"1 El");listed.created=100;listed.expires=300;listed.saleAt=200;
    state.listings={listed};M::AdvanceSales(state,data,1000);
    Check(state.listings[0].status=="sold"&&state.nextRefresh==100&&state.listings.size()==1,"offline elapsed sales complete before expiry without refreshing or creating NPC stock");
    auto expired=listed;expired.id=2;expired.saleAt=400;state.listings.push_back(expired);auto unscheduled=listed;unscheduled.id=3;unscheduled.saleAt=0;state.listings.push_back(unscheduled);M::AdvanceSales(state,data,1001);
    Check(state.listings[1].status=="expired"&&state.listings[2].status=="expired","expiry and unscheduled listings never produce sold notices");
    const auto legacy=M::Serialize(state);Check(legacy.find("sale_notified")==std::string::npos&&!M::ParseState(legacy,data).listings[0].saleNotified,"retained ledgers default to an unnotified sale without migration or history rewrites");
    state.listings[0].saleNotified=true;const auto flagged=M::Serialize(state);Check(M::ParseState(flagged,data).listings[0].saleNotified,"delivered notification receipt persists in the checksummed ledger");
    for(const auto* value:{"1","\"true\""}){auto invalid=flagged;invalid.replace(invalid.find("sale_notified = true"),20,std::string("sale_notified = ")+value+"\n");bool refused=false;try{M::ParseState(invalid,data);}catch(...){refused=true;}Check(refused,"notification receipt rejects a nonboolean value");}
    {auto invalid=state;invalid.listings[0].player=false;bool refused=false;try{M::ParseState(M::Serialize(invalid),data);}catch(...){refused=true;}Check(refused,"NPC offers cannot claim a player sale receipt");}
    state.listings[0].saleNotified=false;state.listings[0].expires=M::Now()+1000;
    auto other=state.listings[0];other.id=4;other.owner="OtherCharacter";state.listings.push_back(other);
    auto claimed=state.listings[0];claimed.id=5;claimed.status="claimed";state.listings.push_back(claimed);
    auto cancelled=state.listings[0];cancelled.id=6;cancelled.status="cancelled";state.listings.push_back(cancelled);
    const auto path=R::StatePath(false);M::Save(path,state);auto hcState=state;M::Save(R::StatePath(true),hcState);
    auto token=reinterpret_cast<void*>(static_cast<std::uintptr_t>(generation.load()));
    chatResult=ChatCommands::Result::Unavailable;R::NotifySales(owner,token);
    Check(chatLines.empty()&&!M::Load(path,data).listings[0].saleNotified,"unavailable local chat retains an unsent notice for retry");
    chatResult=ChatCommands::Result::Success;R::NotifySales(owner,token);
    Check(chatLines.size()==1&&chatLines[0]=="[Market] Sold: El Rune. Collect payment in My Listings.","sold notice names the item and collection location in local chat");
    Check(M::Load(path,data).listings[0].saleNotified&&!M::Load(path,data).listings[3].saleNotified&&!M::Load(R::StatePath(true),data).listings[0].saleNotified,"only the current character and mode receive a durable notice receipt");
    R::NotifySales(owner,token);R::ResetSales();R::NotifySales(owner,token);Check(chatLines.size()==1,"repeat polling and a fresh session do not repeat delivered sale notices");
    // Hold the real saved ledger readable but not replaceable. Chat succeeds,
    // the durable write fails, and retry must save without posting it again.
    M::Save(path,state);const auto blocked=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    Check(blocked!=INVALID_HANDLE_VALUE,"notification fixture can block replacement without blocking ledger reads");R::NotifySales(owner,token);
    Check(chatLines.size()==2&&!M::Load(path,data).listings[0].saleNotified,"failed durable receipt retains the accepted chat line in memory");CloseHandle(blocked);R::NotifySales(owner,token);
    Check(chatLines.size()==2&&M::Load(path,data).listings[0].saleNotified,"accepted chat line persists its receipt on disk retry without reposting");
    saleOwner="OtherCharacter";R::NotifySales(owner,token);Check(chatLines.size()==3,"another character receives its own pending sale notice");
    saleOwner="NoticeTester";saleHardcore=true;R::NotifySales(owner,token);Check(chatLines.size()==4,"Hardcore sale notices have their own ledger and identity");saleHardcore=false;
    M::Save(path,state);R::ResetSales();saleIdentityValid=false;R::NotifySales(owner,token);saleIdentityValid=true;single=false;R::NotifySales(owner,token);single=true;gameActive=false;R::NotifySales(owner,token);gameActive=true;
    ++generation;R::NotifySales(owner,token);generation=priorGeneration;
    Check(chatLines.size()==4&&!M::Load(path,data).listings[0].saleNotified,"unverified identity, online/menu state and stale session callbacks cannot post or consume notices");
    Check(R::SaleMessage("{item} {item}","x").empty()&&R::SaleMessage("Missing placeholder","x").empty(),"invalid localized templates fail closed");
    const auto plain=R::SaleMessage("Sold: {item}",MarketDisplay::Tag('4')+"Rune\nName\t");Check(plain=="Sold: Rune Name ","item names cannot inject chat colors or extra lines");
    std::string unicode;for(unsigned i=0;i<200;++i)unicode+="\xe7\x9f\xb3";
    const auto bounded=R::SaleMessage("Sold: {item}",unicode);Check(bounded.size()<=ChatCommands::MaxReplyBytes&&(bounded.size()-6)%3==0,"UTF-8 item names truncate only between codepoints within the SDK chat limit");
    // No Market window, NPC, panel, item creation, or transaction callbacks are
    // supplied. The background game task must advance only the saved sale.
    state.listings={listed};state.listings[0].saleAt=M::Now()-10;state.listings[0].expires=M::Now()+1000;state.lastTime=0;
    M::Save(path,state);chatLines.clear();gameCallback=uiCallback=nullptr;const auto beforeCommits=commits,beforeExchanges=exchanges,beforeNext=nextId;
    R::nextSalesCheck=0;R::SalesMonitor(owner,token);Check(gameCallback==R::PollSales,"UI monitor captures the player before scheduling sale work");
    saleGameThread=true;gameCallback(owner,gameToken);saleGameThread=false;auto after=M::Load(path,data);
    Check(!R::opened&&after.listings[0].status=="sold"&&uiCallback==R::NotifySales,"a due sale with Market closed queues a UI chat notification");
    Check(after.listings.size()==1&&after.nextRefresh==100&&M::PaymentText(data,after.listings[0].payment)==M::PaymentText(data,listed.payment)&&world.empty()&&commits==beforeCommits&&exchanges==beforeExchanges&&nextId==beforeNext,"background checks preserve NPC refresh, payment and inventory without creating, moving or paying items");
    uiCallback(owner,uiToken);Check(chatLines.size()==1&&M::Load(path,data).listings[0].saleNotified,"background sale is delivered by the UI task and its receipt is saved");
    const auto bytes=RecipeFile::Bytes(path,4*1024*1024);R::PollSales(owner,token);Check(bytes==RecipeFile::Bytes(path,4*1024*1024),"idle polling does not rewrite a ledger just to advance its clock");
    R::ResetSales();gameCallback=uiCallback=nullptr;R::StartSales();Check(uiCallback==R::SalesMonitor&&R::salesMonitorQueued,"game join starts a single SDK UI monitor without opening Market");
    R::nextSalesCheck=0;uiCallback(owner,uiToken);Check(gameCallback==R::PollSales&&R::salesQueued,"monitor dispatches authoritative game work through the SDK");
    gameCallback=nullptr;R::nextSalesCheck=0;R::SalesMonitor(owner,token);Check(!gameCallback,"an outstanding background check cannot be queued twice");
    R::salesQueued=false;R::nextSalesCheck=0;saleIdentityThrows=true;R::SalesMonitor(owner,token);saleIdentityThrows=false;
    Check(!R::salesQueued&&uiCallback==R::SalesMonitor,"a transient identity failure leaves background sale checks retryable");
    gameActive=false;R::SalesMonitor(owner,token);Check(!R::salesMonitorQueued,"leaving the game stops the notification monitor");
    R::ResetSales();world.clear();gameCallback=uiCallback=nullptr;R::saleChat=priorChat;R::saleIdentity=priorIdentity;R::catalog=priorCatalog;R::modDirectory=priorMod;R::dataDirectory=priorData;R::ready=false;
    R::ResetEscrowMirror();R::pageGame=priorPageGame;R::stockIndex=priorStock;R::escrowIndex=priorEscrow;ScrapRuntime::nextClientPlace=priorPlacement;
    threads=priorThreads;R::inventory=priorInventory;R::items=priorItems;stringId=priorStringId;stringText=priorStringText;offline=priorOffline;single=priorSingle;gameActive=priorGame;installed=priorInstalled;generation=priorGeneration;
}
