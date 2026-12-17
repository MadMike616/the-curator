#pragma once
// Included inside ScrapTests, after its service doubles.
namespace C=R::Cursor;
unsigned cursorLoads{},cursorReleases{},cursorHands{},cursorDraws{};
bool cursorLoadFails{},cursorWasPainting{};
bool hdMode=true;
bool inputStartFails{};unsigned inputStarts{},inputStops{};
bool StartInput() noexcept {++inputStarts;C::inputWindow.store(reinterpret_cast<HWND>(1));return !inputStartFails;}
void StopInput() noexcept {++inputStops;C::inputWindow.store(nullptr);C::cancellingRight.store(false);}
bool AcceptInputWindow(HWND window) noexcept {return window==reinterpret_cast<HWND>(1);}
int cursorMode{};void* heldNative{};C::Sprite normalSprite;
C::Sprite* seenSprite{};R::Cell seenPoint{};const void* seenStyle{};float seenScale{};
unsigned char hardwareDuringHand{};
void __fastcall LoadSprite(C::Sprite* sprite,const char* path,bool cache) noexcept {
    Check(std::string_view(path)=="PANEL\\d2rloader\\madmike-town-vendor\\scrap_cursor"&&cache,"cursor loads only the registered private asset");
    ++cursorLoads;if(!cursorLoadFails)sprite->hd=&nativeClientData;
}
void __fastcall ReleaseSprite(C::Sprite* sprite) noexcept {++cursorReleases;*sprite={};}
int __fastcall SpriteFrames(C::Sprite* sprite) noexcept {seenSprite=sprite;return sprite==&C::sprite?1:2;}
void __fastcall DrawSprite(C::Sprite* sprite,const R::Cell* cell,const void* style,float scale) noexcept {
    ++cursorDraws;seenSprite=sprite;seenPoint=*cell;seenStyle=style;seenScale=scale;
}
int __fastcall CursorMode() noexcept {return cursorMode;}
void* __fastcall HeldNative() noexcept {return heldNative;}
bool __fastcall HdMode() noexcept {return hdMode;}
void __fastcall NativeHand(R::Cell cell) noexcept {
    ++cursorHands;hardwareDuringHand=*TownVendor::At<unsigned char*>(0x22be170);cursorWasPainting=C::painting;
    C::Frames(&normalSprite);C::Draw(&normalSprite,&cell,&normalSprite,.75f);
}
void ActionCases(const PluginContext* context,const SharedEvents::UiMessageEvent& batch) {
    const auto savedRules=R::settings.rules;
    S::Rule rule;rule.id="target";rule.codes={Code("tsc"),Code("r01")};rule.outputs={{Code("r01"),2,1,1,10000,1,1}};
    R::settings.rules={rule};
    State();world={Item(400,"tsc"),Item(401,"isc",Items::ItemContainer::CustomPage,6)};
    R::nextClientPlace.store(NativeClientPlace);
    const auto priorLookup=TownVendor::clientUnit;previousClientLookup=priorLookup;TownVendor::clientUnit=NativeClientLookup;
    R::Message(context,&batch,nullptr);aliasClientPages=true;Drain();
    Check(transactions==1&&world.size()==2,"a reward matching the same rule is not recursively processed in its creation batch");
    auto output=std::find_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("r01");});
    Check(output!=world.end()&&output->container==Items::ItemContainer::CustomPage&&output->inventoryPage==8,"batch reward stays in the exact Scrap page instead of main inventory");
    R::Projection projection;Check(R::GetProjection(output->runtimeId,projection),"new reward has a canonical page projection");
    ClientFixture(*output);DrainUi();
    Check(nativeClientData[0x55]==8&&clientGridPages[output->runtimeId]==8&&world[0].inventoryPage==6,"reward alias repair attaches it to Scrap without altering a foreign page");
    R::TrackProjection(*output,output->x,output->y,true);R::ClientPlace(static_cast<unsigned short>(output->x),static_cast<unsigned short>(output->y),8,&player,nativeClientItem.data());
    Check(R::GetProjection(output->runtimeId,projection),"an already-correct output placement retains its selectable projection");
    const auto reward=*output;
    R::Message(context,&batch,nullptr);Drain();Check(transactions==1&&R::IsReward(reward),"later batches leave a matching reward untouched until collection");
    world.push_back(Item(405,"tsc"));aliasClientPages=false;
    R::Message(context,&batch,nullptr);Drain();Check(transactions==2&&std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("r01");})==2,"adding a new input processes it while the previous reward remains unchanged");
    R::Queue({R::Kind::FromPage,TownVendor::generation.load(),R::epoch.load(),55,{reward}});Drain();
    auto collected=*std::find_if(world.begin(),world.end(),[&](const auto& i){return i.runtimeId==reward.runtimeId;});
    Check(collected.container==Items::ItemContainer::Inventory,"protected rewards can still be Ctrl-collected");
    R::Queue({R::Kind::ToPage,TownVendor::generation.load(),R::epoch.load(),55,{collected}});Drain();
    R::Message(context,&batch,nullptr);Drain();Check(transactions==3,"collecting and deliberately restaging a reward makes it an eligible input again");
    State();world={Item(406,"r01")};R::Queue({R::Kind::Synchronize,TownVendor::generation.load(),R::epoch.load(),55,{}});Drain();
    R::Message(context,&batch,nullptr);Drain();Check(transactions==0&&R::IsReward(world[0]),"unclassified saved-page leftovers are protected after reload until collection and restaging");
    auto identifyRule=rule;identifyRule.codes={Code("isc")};identifyRule.outputs[0].code=Code("gcv");
    auto gemRule=rule;gemRule.codes={Code("gcv")};R::settings.rules={identifyRule,rule,gemRule};
    State();world={Item(407,"isc")};R::Message(context,&batch,nullptr);Drain();
    Check(transactions==1&&world.size()==1&&world[0].code==Code("gcv"),"Identify scroll produces a protected chipped amethyst");
    world.push_back(Item(408,"tsc"));R::Message(context,&batch,nullptr);Drain();
    Check(transactions==2&&world.size()==2&&std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("gcv");})==1,"the reported Identify-then-TP sequence preserves the amethyst despite its matching gem recipe");
    R::Message(context,&batch,nullptr);Drain();Check(transactions==2,"repeated Scrap All leaves both generated results unchanged");
    const auto mouseReward=world[0];const auto marked=R::rewardCount;
    R::Queue({R::Kind::CursorTake,TownVendor::generation.load(),R::epoch.load(),55,{mouseReward},static_cast<unsigned>(mouseReward.x),static_cast<unsigned>(mouseReward.y)});Drain();
    Check(R::rewardCount==marked-1&&world[0].container==Items::ItemContainer::Cursor,"normal mouse pickup collects a reward and releases its protection mark");
    R::settings.rules={rule};
    TownVendor::clientUnit=priorLookup;
    State();world={Item(402,"tsc")};rewardSlots=0;R::Message(context,&batch,nullptr);Drain();
    Check(transactions==0&&world.size()==1&&world[0].runtimeId==402,"insufficient reward space retains the input atomically");
    State();world={Item(403,"tsc"),Item(404,"tsc")};misrouteRewards=true;R::Message(context,&batch,nullptr);Drain();
    Check(transactions==1&&R::routingFault.load()&&std::any_of(world.begin(),world.end(),[](const auto& i){return i.runtimeId==404;}),"a failed reward-page postcondition stops later inputs without recreating the committed reward");
    C::load=LoadSprite;C::release=ReleaseSprite;C::frames=SpriteFrames;C::draw=DrawSprite;C::mode=CursorMode;C::held=HeldNative;C::hd=HdMode;C::nextHand.store(NativeHand);C::available.store(true);
    C::startInput=StartInput;C::stopInput=StopInput;C::acceptInputWindow=AcceptInputWindow;
    State();cursorLoadFails=false;cursorMode=0;heldNative=nullptr;cursorLoads=cursorReleases=cursorHands=cursorDraws=0;
    const SharedEvents::UiMessageEvent one{.structSize=SharedEvents::UiMessageEventSize,.target="PanelManager",.command="OpenPanel",.text="MadMikeTownVendorScrapOne"};
    R::Message(context,&one,nullptr);Check(C::armed.load()&&cursorLoads==1,"the lower-right button loads and arms the private cursor");
    const R::Cell point{31,47};*TownVendor::At<unsigned char*>(0x22be170)=1;
    C::Hand(point);
    Check(cursorWasPainting&&hardwareDuringHand==0&&*TownVendor::At<unsigned char*>(0x22be170)==1&&!C::painting,"private rendering temporarily uses software and restores the hardware setting exactly");
    Check(seenSprite==&C::sprite&&seenPoint.x==19&&seenPoint.y==15&&seenStyle==&normalSprite&&seenScale==.75f,"hammer face is anchored at the real pointer with scaled art-only offset and unchanged style");
    C::Draw(&normalSprite,&point,&normalSprite,1.f);Check(seenPoint.x==31&&seenPoint.y==47&&seenSprite==&normalSprite,"normal cursor rendering retains its exact native coordinates");
    heldNative=&player;C::Hand(point);Check(!cursorWasPainting&&hardwareDuringHand==1&&seenSprite==&normalSprite,"an actual held item keeps the normal cursor renderer");heldNative=nullptr;
    cursorMode=3;C::Hand(point);Check(!cursorWasPainting&&seenSprite==&normalSprite,"another native targeting mode is never replaced");cursorMode=0;
    R::Message(context,&one,nullptr);Check(!C::armed.load(),"clicking Scrap again cancels targeting");
    C::Hand(point);Check(!cursorWasPainting&&seenSprite==&normalSprite,"unarmed rendering delegates without changing cursor appearance");
    State();cursorLoadFails=true;R::Message(context,&one,nullptr);Check(!C::armed.load(),"a missing sprite cannot arm an invisible targeting mode");cursorLoadFails=false;
    State();hdMode=false;R::Message(context,&one,nullptr);Check(!C::armed.load(),"legacy graphics cannot arm a cursor without its own native legacy art");hdMode=true;
    R::Message(context,&one,nullptr);hdMode=false;C::Hand(point);Check(!C::armed.load()&&!cursorWasPainting,"a graphics-mode transition disarms targeting and delegates rendering");hdMode=true;
    *TownVendor::At<unsigned char*>(0x22be170)=2;R::Message(context,&one,nullptr);Check(!C::armed.load(),"an unknown hardware flag refuses targeting before it can hide the action");*TownVendor::At<unsigned char*>(0x22be170)=1;
    State();shown=false;R::Message(context,&one,nullptr);Check(!C::armed.load(),"a closed panel cannot arm targeting");shown=true;
    State();inputStartFails=true;R::Message(context,&one,nullptr);Check(!C::armed.load(),"targeting refuses to arm without a working cancel-input channel");inputStartFails=false;
    State();R::Message(context,&one,nullptr);
    MSG right{};right.hwnd=reinterpret_cast<HWND>(1);right.message=WM_RBUTTONDOWN;right.wParam=MK_RBUTTON;right.lParam=123;
    Check(!C::InterceptRight(HC_ACTION,PM_NOREMOVE,&right)&&C::armed.load(),"peeking at a right click does not cancel or mutate the queued message");
    Check(!C::InterceptRight(-1,PM_REMOVE,&right)&&C::armed.load(),"negative hook codes delegate without inspecting input");
    right.hwnd=reinterpret_cast<HWND>(2);Check(!C::InterceptRight(HC_ACTION,PM_REMOVE,&right)&&C::armed.load(),"another window's right click remains untouched");right.hwnd=reinterpret_cast<HWND>(1);
    Check(C::InterceptRight(HC_ACTION,PM_REMOVE,&right)&&!C::armed.load()&&right.message==WM_NULL&&!right.wParam&&!right.lParam,"right click anywhere in the game cancels targeting and consumes the press");
    C::Hand(point);Check(!cursorWasPainting&&seenSprite==&normalSprite,"the next draw restores the exact normal cursor immediately after cancel");
    right.message=WM_RBUTTONUP;Check(C::InterceptRight(HC_ACTION,PM_REMOVE,&right)&&right.message==WM_NULL&&!C::cancellingRight.load(),"the cancelling release is consumed too, preventing item use or skill activation");
    right.message=WM_RBUTTONDOWN;Check(!C::InterceptRight(HC_ACTION,PM_REMOVE,&right)&&right.message==WM_RBUTTONDOWN,"ordinary right clicks after cancellation pass through");
    R::Message(context,&one,nullptr);right.message=WM_KILLFOCUS;Check(!C::InterceptRight(HC_ACTION,PM_REMOVE,&right)&&!C::armed.load()&&!C::cancellingRight.load(),"focus loss cancels safely without consuming the focus message");
    State();world={Item(409,"tsc",Items::ItemContainer::Inventory,0)};R::Message(context,&one,nullptr);
    ItemInteractions::ItemInteractionEvent pending{};pending.structSize=ItemInteractions::ItemInteractionEventSize;pending.player=55;pending.item=10409;pending.container=Items::ItemContainer::Inventory;
    R::Interaction(context,&pending,nullptr);right.message=WM_RBUTTONDOWN;C::InterceptRight(HC_ACTION,PM_REMOVE,&right);Drain();
    Check(transactions==0&&world.size()==1&&!R::busy.load(),"cancelling invalidates a queued but uncommitted single-item scrap without destroying its input");
    State();world={Item(410,"tsc",Items::ItemContainer::Inventory,0),Item(411,"isc"),Item(412,"isc",Items::ItemContainer::CustomPage,6)};
    R::Message(context,&one,nullptr);
    ItemInteractions::ItemInteractionEvent click{};click.structSize=ItemInteractions::ItemInteractionEventSize;click.player=55;click.item=10410;click.container=Items::ItemContainer::Inventory;
    Check(R::Interaction(context,&click,nullptr)==ItemInteractions::Decision::Consume&&R::busy.load()&&transactions==0,"an armed inventory click queues exactly one game-side scrap");
    R::Interaction(context,&click,nullptr);Check(gameQueue.size()==1,"repeated clicks while busy cannot queue a duplicate scrap");Drain();
    Check(transactions==1&&world.size()==3&&C::armed.load()&&!R::busy.load(),"single-item mode processes only the clicked inventory item and remains available");
    Check(std::count_if(world.begin(),world.end(),[](const auto& i){return i.code==Code("r01")&&i.container==Items::ItemContainer::CustomPage&&i.inventoryPage==8;})==1,"single-item rewards stay on Scrap while staged and foreign inputs remain");
    State();world={Item(413,"d01",Items::ItemContainer::Inventory,0),Item(414,"rt1",Items::ItemContainer::Inventory,0)};R::Message(context,&one,nullptr);
    click.item=10413;R::Interaction(context,&click,nullptr);Drain();click.item=10414;R::Interaction(context,&click,nullptr);Drain();
    Check(transactions==0&&world.size()==2,"single-item mode retains unmatched and protected inventory items");
    State();world={Item(415,"tsc",Items::ItemContainer::Inventory,0)};R::Message(context,&one,nullptr);click.item=10415;R::Interaction(context,&click,nullptr);world[0].quantity++;
    Drain();Check(transactions==0&&world.size()==1,"single-item mode revalidates the clicked snapshot on the game thread");
    State();world={Item(416,"tsc",Items::ItemContainer::Inventory,0)};rewardSlots=0;R::Message(context,&one,nullptr);click.item=10416;R::Interaction(context,&click,nullptr);Drain();
    Check(transactions==0&&world[0].container==Items::ItemContainer::Inventory,"a full reward page preserves a single-target input in inventory");
    State();world={Item(417,"tsc",Items::ItemContainer::Inventory,0)};R::settings.rules[0].failure=10000;R::Message(context,&one,nullptr);click.item=10417;R::Interaction(context,&click,nullptr);Drain();
    Check(transactions==1&&world.empty(),"a failed single-target roll destroys only its selected input");R::settings.rules[0].failure=0;
    State();R::Message(context,&one,nullptr);R::Message(context,&batch,nullptr);Check(!C::armed.load(),"Scrap All exits single-item targeting");
    R::Message(context,&one,nullptr);Points(120,100);R::merchantId.store(merchant.id);R::Monitor(context,reinterpret_cast<void*>(static_cast<std::uintptr_t>(R::epoch.load())));
    Check(!C::armed.load()&&!shown,"walking out of range closes the panel and cancels its cursor");
    State();R::Message(context,&one,nullptr);const auto released=cursorReleases;R::Reset();Check(!C::armed.load()&&!C::sprite.hd&&cursorReleases==released+1,"session reset releases the private sprite and restores normal targeting");
    C::available.store(false);R::settings.rules=savedRules;
}
