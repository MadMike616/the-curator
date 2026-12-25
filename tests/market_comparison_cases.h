#pragma once
// Native equipment pairing, measured game-font cards and tooltip restoration.
namespace EC=R::EquipmentCompare;
inline bool compareShift=true,compareMeasureFails{};
inline unsigned compareClass=1,compareLookups{},compareTooltipCalls{};
inline int compareRow=0;
inline std::map<int,ItemHandle> compareEquipped;
inline std::map<std::string,Widgets::WidgetHandle> compareHandles;
inline std::map<Widgets::WidgetHandle,std::string> compareTooltips,compareLabels;
inline std::map<Widgets::WidgetHandle,Widgets::Rect> compareRects;
inline std::map<Widgets::WidgetHandle,bool> compareVisible;
inline std::string compareNewlinePolicy;
inline std::string EmbeddedComparisonNewlines() {
    const auto layout=nlohmann::json::parse(TownVendor::MarketAssets::Hd);
    for(const auto& group:layout.at("children"))if(group.at("name")=="compare0")
        for(const auto& child:group.at("children"))if(child.at("name")=="compare_text0")return child.at("fields").at("style").at("options").at("newlineHandling").get<std::string>();
    throw std::runtime_error("Missing generated native comparison layout.");
}
inline bool CompareHeld(){return compareShift;}
inline unsigned CompareClass(){return compareClass;}
inline bool ComparePath(std::vector<std::string>& names){names={compareRow<0?"search":"icon"+std::to_string(compareRow),"madmike-town-vendor/Market"};return true;}
inline std::uint16_t __fastcall CompareStringId(const D2RL::Reimplementations::StringView* text,std::uint16_t flags) noexcept {return std::string_view(text->data,text->size)=="MadMikeMarketCompareEquipped"?10:UiStringId(text,flags);}
inline const char* __fastcall CompareStringText(std::uint16_t id) noexcept {return id==10?"Currently Equipped":UiStringText(id);}
inline Inventory::Result __cdecl ComparePlayer(const PluginContext*,PlayerHandle* actor) noexcept {*actor=55;return Inventory::Result::Success;}
inline Inventory::Result __cdecl CompareEquipped(const PluginContext*,PlayerHandle,int slot,ItemHandle* handle) noexcept {
    ++compareLookups;const auto at=compareEquipped.find(slot);*handle=at==compareEquipped.end()?0:at->second;return *handle?Inventory::Result::Success:Inventory::Result::NotFound;
}
inline Items::Result __cdecl CompareTooltip(const PluginContext*,ItemHandle handle,char* output,unsigned capacity,unsigned*) noexcept {
    ++compareTooltipCalls;const auto text=TownVendor::MarketDisplay::Tag('3')+std::string("+15% Enhanced Damage\n")+TownVendor::MarketDisplay::Tag('0')+(handle==1?"Equipped 1":"Longer Equipped 2");if(text.size()+1>capacity)return Items::Result::BufferTooSmall;std::memcpy(output,text.c_str(),text.size()+1);return Items::Result::Success;
}
inline Widgets::Result __cdecl CompareFind(const PluginContext*,Widgets::WidgetHandle,const char* name,Widgets::WidgetHandle* out) noexcept {
    const auto [at,inserted]=compareHandles.emplace(name,100+compareHandles.size());(void)inserted;*out=at->second;return Widgets::Result::Success;
}
inline Widgets::Result __cdecl CompareSetTooltip(const PluginContext*,Widgets::WidgetHandle widget,const char* text) noexcept {compareTooltips[widget]=text;return Widgets::Result::Success;}
inline Widgets::Result __cdecl CompareLabel(const PluginContext*,Widgets::WidgetHandle widget,const char* text) noexcept {
    compareLabels[widget]=text;auto plain=TownVendor::MarketDisplay::Plain(text);
    // The engine ignores line breaks for the unsupported testing.16 "normal"
    // mode. Native top-down text requires "standard" (bottom-up: "reversed").
    if(compareNewlinePolicy!="standard"&&compareNewlinePolicy!="reversed")std::replace(plain.begin(),plain.end(),'\n',' ');
    std::istringstream lines(plain);std::string line;unsigned maximum=0,count=0;
    while(std::getline(lines,line)){maximum=std::max(maximum,static_cast<unsigned>(line.size()));++count;}
    compareRects[widget]={20,12,static_cast<int>(maximum*18),static_cast<int>(count*54)};return Widgets::Result::Success;
}
inline Widgets::Result __cdecl CompareRect(const PluginContext*,Widgets::WidgetHandle widget,Widgets::Rect* rect) noexcept {
    if(widget==1){*rect={0,0,1950,1630};return Widgets::Result::Success;}
    if(compareHandles.contains("row0")&&widget==compareHandles["row0"]){*rect={95,365,1760,108};return Widgets::Result::Success;}
    *rect=compareMeasureFails?Widgets::Rect{}:compareRects[widget];return Widgets::Result::Success;
}
inline Widgets::Result __cdecl CompareScreen(const PluginContext*,Widgets::WidgetHandle,Widgets::ScreenRect* rect) noexcept {*rect={0,0,1300,1630*2.0f/3};return Widgets::Result::Success;}
inline Widgets::Result __cdecl CompareSetRect(const PluginContext*,Widgets::WidgetHandle widget,const Widgets::Rect* rect) noexcept {compareRects[widget]=*rect;return Widgets::Result::Success;}
inline Widgets::Result __cdecl CompareVisible(const PluginContext*,Widgets::WidgetHandle widget,bool value) noexcept {compareVisible[widget]=value;return Widgets::Result::Success;}
inline void ComparisonCases() {
    using namespace TownVendor;
    const auto oldNewlines=compareNewlinePolicy;const auto embeddedNewlines=EmbeddedComparisonNewlines();
    Check(embeddedNewlines=="standard","the compiled comparison layout selects the native top-down newline contract");
    std::string description="Example item";for(unsigned i=0;i<12;++i)description+="\n+25% Example modifier text";
    compareNewlinePolicy="normal";CompareLabel(owner,10001,description.c_str());CompareLabel(owner,10002,description.c_str());
    Check(compareRects[10001].height==54&&EC::Arrange({compareRects[10001],compareRects[10002]},{0,0,3840,2160,975,485,353}).empty(),"the observed invalid-mode regression flattens descriptions and hides overwide cards");
    compareNewlinePolicy=embeddedNewlines;CompareLabel(owner,10001,description.c_str());CompareLabel(owner,10002,description.c_str());
    Check(compareRects[10001].height==13*54&&EC::Arrange({compareRects[10001],compareRects[10002]},{0,0,3840,2160,975,485,353}).size()==2,"the actual generated newline policy preserves rows and permits the native comparison to fit");
    EC::Rule ring;ring.slots={6,7};Check(EC::Slots(ring,1)==std::set<int>({6,7}),"ring comparisons include both ring slots");
    EC::Rule shield;shield.slots={5};Check(EC::Slots(shield,4)==std::set<int>({5}),"shields compare the off hand only");
    EC::Rule weapon;weapon.slots={4,5};weapon.weapon=true;
    Check(EC::Slots(weapon,1)==std::set<int>({4})&&EC::Slots(weapon,4)==std::set<int>({4,5}),"one-hand weapons distinguish ordinary and Barbarian dual-wield slots");
    weapon.claw=true;Check(EC::Slots(weapon,6)==std::set<int>({4,5}),"Assassin claws compare both weapon slots");weapon.claw=false;weapon.twoHanded=true;
    Check(EC::Slots(weapon,1)==std::set<int>({4,5}),"a two-hand weapon compares both items it would replace");weapon.oneOrTwo=true;
    Check(EC::Slots(weapon,4)==std::set<int>({4,5}),"Barbarian one-or-two-handed swords retain both possible weapon slots");
    Check(EC::HoveredRow({"name1_rare","row1"},2)==1&&EC::HoveredRow({"row10"},8)==-1&&EC::HoveredRow({"row7"},2)==-1,"comparison hover follows exact visible native row ancestry");
    const EC::Area area{0,0,3840,2160,975,485,353};const auto geometry=EC::Arrange({{0,0,420,210},{0,0,630,300}},area);
    Check(geometry.size()==2&&geometry[0].width==460&&geometry[1].width==670&&geometry[0].height==234&&geometry[1].height==324,"comparison bounds fit each native measured description plus tooltip padding rather than half the viewport");
    Check(geometry[0].x==745&&geometry[0].y==119&&geometry[0].x+geometry[0].width+18==geometry[1].x&&geometry[0].y==geometry[1].y,"hovered card anchors by its own size above the row, with equipment to the right");
    const auto taller=EC::Arrange({{0,0,420,210},{0,0,900,900}},area);
    Check(taller.size()==2&&taller[0].x==geometry[0].x&&taller[0].y==geometry[0].y,"changing equipped tooltip width or height does not recenter or lower the hovered card when room is available");
    const auto staff=EC::Arrange({{0,0,830,432},{0,0,1104,1188}},{0,0,3840,2160,975,709,597});
    Check(staff.size()==2&&staff[0].x==540&&staff[0].y==141&&staff[1].x==1428,"short Long Staff screenshot remains at its ordinary 360x94 screen anchor at two-thirds scale with equipped staff on its right");
    const auto shieldGeometry=EC::Arrange({{0,0,1136,972},{0,0,1104,1188}},{0,0,3840,2160,975,477,365});
    Check(shieldGeometry.size()==2&&shieldGeometry[0].x==387&&shieldGeometry[0].y==477&&shieldGeometry[1].x==1581,"a tooltip too tall to fit above the first row stays below it independently of the comparison height");
    const auto bottom=EC::Arrange({{0,0,420,210},{0,0,630,900}},{0,0,3840,1200,975,1110,1000});
    Check(bottom.size()==2&&bottom[0].y==766&&bottom[1].y==264,"a tall equipped card clamps to the bottom without pushing the hovered card upward");
    const auto stack=EC::Arrange({{0,0,500,200},{0,0,600,300},{0,0,700,400}},{0,0,1600,1200,600,500,350});
    Check(stack.size()==3&&stack[0].x==290&&stack[1].x==848&&stack[2].x==848&&stack[2].y==stack[1].y+stack[1].height+18,"two equipment slots stack on the right when a horizontal row cannot fit");
    Check(EC::Arrange({{0,0,500,200},{0,0,600,700},{0,0,700,700}},{0,0,1600,1200,600,500,350}).empty(),"unfit horizontal and vertical comparisons preserve the ordinary tooltip");
    const auto edge=EC::Arrange({{0,0,500,700},{0,0,600,300}},{0,0,1600,1000,1599,980,900});
    Check(edge.size()==2&&edge.front().x>=12&&edge.back().x+edge.back().width<=1588&&edge.front().y>=12&&edge.front().y+edge.front().height<=988,"native cards clamp at viewport edges without changing font size");
    Check(EC::Arrange({{0,0,0,20}},area).empty()&&EC::Arrange({{0,0,5000,20}},area).empty(),"unmeasured or unfit native text leaves normal tooltip available");
    const auto oldStringId=stringId;const auto oldStringText=stringText;stringId=CompareStringId;stringText=CompareStringText;
    const auto oldItems=R::items;const auto oldInventory=R::inventory;const auto oldWidgets=widgets;const auto oldPanels=R::panels;const auto oldReady=R::ready.load();const auto oldOpened=R::opened.load();const auto oldActive=gameActive.load();auto oldWorld=world;auto oldRules=EC::rules;
    const auto oldOverlay=EC::overlay;const auto oldShift=EC::shiftHeld;const auto oldClass=EC::playerClassReader;const auto oldPath=R::HoverHelp::readPath;auto oldView=R::view;
    ItemService compareService{};compareService.getItemInfo=Get;compareService.getItemTooltip=CompareTooltip;InventoryService compareInventory{};compareInventory.getEquippedItem=CompareEquipped;compareInventory.getLocalPlayer=ComparePlayer;
    R::items=&compareService;R::inventory=&compareInventory;
    auto right=Item(1,"rin",Items::ItemContainer::Equipment);right.bodyLocation=6;auto left=Item(2,"rin",Items::ItemContainer::Equipment);left.bodyLocation=7;world={right,left};compareEquipped={{6,1},{7,2}};compareLookups=compareTooltipCalls=0;
    auto both=EC::EquippedItems(55,ring,1);Check(both.size()==2&&compareLookups==2&&compareTooltipCalls==2&&both[0].text.find("Equipped 1")!=std::string::npos,"both ring descriptions use current SDK equipment handles and native item tooltips");
    compareEquipped[7]=1;Check(EC::EquippedItems(55,ring,1).size()==1,"the same native item is not shown twice");
    compareEquipped[6]=999;compareEquipped[7]=2;world[1].container=Items::ItemContainer::Inventory;Check(EC::EquippedItems(55,ring,1).empty(),"stale handles and items no longer equipped are skipped");world={right,left};compareEquipped={{6,1},{7,2}};
    WidgetService compareWidgets{};compareWidgets.findPanel=UiPanel;compareWidgets.findWidget=CompareFind;compareWidgets.setTooltipText=CompareSetTooltip;compareWidgets.releaseHandle=UiRelease;compareWidgets.setText=CompareLabel;compareWidgets.setWidgetVisible=CompareVisible;compareWidgets.getWidgetRect=CompareRect;compareWidgets.setWidgetRect=CompareSetRect;compareWidgets.getWidgetScreenRect=CompareScreen;widgets=&compareWidgets;
    PanelService comparePanels{};comparePanels.getPanelInfo=UiInfo;R::panels=&comparePanels;R::ready=true;R::opened=true;gameActive=true;
    OverlayService compareOverlay{};EC::overlay=&compareOverlay;EC::shiftHeld=CompareHeld;EC::playerClassReader=CompareClass;R::HoverHelp::readPath=ComparePath;
    R::view={};R::view.game=generation.load();R::view.session=R::epoch.load();R::Row hovered;hovered.id=11;hovered.item=right;hovered.item.container=Items::ItemContainer::CustomPage;hovered.item.handle=0;hovered.tooltipText=MarketDisplay::Tag('4')+std::string("Market Ring\n")+MarketDisplay::Tag('3')+"+20 Life";R::view.rows={hovered};EC::rules={{right.code,ring}};compareShift=true;compareClass=1;compareRow=0;compareMeasureFails=false;compareTooltips.clear();compareLabels.clear();compareRects.clear();compareHandles.clear();compareVisible.clear();EC::Reset();EC::retryAfter=0;
    const Overlay::Frame frame{.structSize=Overlay::FrameSize,.canvas=1,.screenWidth=2560,.screenHeight=1440,.defaultTextSize=20};EC::Draw(owner,&frame,nullptr);
    Check(EC::pendingLayout&&!EC::laidOut,"new native text gets one UI paint to fit before its dimensions are consumed");EC::Draw(owner,&frame,nullptr);
    Check(EC::laidOut&&EC::cardBounds.size()==3&&EC::suppressed==0,"Shift shows the market item and both equipped rings using only native text widgets");
    Check(EC::content.front()==hovered.tooltipText&&EC::content[1].ends_with("Currently Equipped")&&EC::content[1].find(MarketDisplay::Tag('3'))!=std::string::npos,"hovered item is first, equipment appears to its right, its label is a footer and native inline colors survive");
    for(unsigned i=0;i<3;++i){const auto& text=compareRects[compareHandles["compare_text"+std::to_string(i)]];Check(EC::cardBounds[i].width==text.width+40&&EC::cardBounds[i].height==text.height+24,"native card size uses the real widget measurement and tooltip padding");}
    for(unsigned i=0;i<3;++i){const auto& card=EC::cardBounds[i];const auto& top=compareRects[compareHandles["compare_top"+std::to_string(i)]];const auto& leftEdge=compareRects[compareHandles["compare_left"+std::to_string(i)]];const auto& fill=compareRects[compareHandles["compare_fill"+std::to_string(i)]];
        Check(top.height==2&&leftEdge.width==2&&top.height*2.0f/3>=1&&leftEdge.width*2.0f/3>=1,"gray border edges remain at least one rasterized pixel thick at two-thirds HD scaling");
        Check(fill.x==2&&fill.y==2&&fill.width==card.width-4&&fill.height==card.height-4,"only the perimeter is opaque and the inset tooltip fill stays translucent");}
    const auto oldContent=EC::content;compareShift=false;EC::Draw(owner,&frame,nullptr);Check(EC::content.empty()&&EC::suppressed==-1,"releasing Shift removes native cards and restores the ordinary hover tooltip");
    Check(std::any_of(compareTooltips.begin(),compareTooltips.end(),[&](const auto& entry){return entry.second==hovered.tooltipText;}),"native row tooltip text is restored exactly");
    compareShift=true;EC::nextRead=0;compareEquipped[6]=2;compareEquipped.erase(7);world[1].bodyLocation=6;EC::Draw(owner,&frame,nullptr);EC::Draw(owner,&frame,nullptr);Check(EC::content.size()==2&&EC::content!=oldContent&&EC::laidOut,"changed equipment is re-read without a retained native handle");
    compareRow=-1;EC::nextRead=0;EC::Draw(owner,&frame,nullptr);Check(EC::content.empty()&&EC::suppressed==-1,"leaving the row clears native comparisons");compareRow=0;
    EC::Reset();compareMeasureFails=true;EC::Draw(owner,&frame,nullptr);for(unsigned i=0;i<3;++i)EC::Draw(owner,&frame,nullptr);Check(EC::content.empty()&&EC::suppressed==-1&&!EC::laidOut,"failed native text measurement restores ordinary tooltip instead of rendering guessed dimensions");compareMeasureFails=false;EC::retryAfter=0;
    R::opened=false;EC::Draw(owner,&frame,nullptr);Check(EC::content.empty()&&EC::suppressed==-1,"closing Market clears comparison data");
    EC::Reset();compareNewlinePolicy=oldNewlines;stringId=oldStringId;stringText=oldStringText;R::items=oldItems;R::inventory=oldInventory;widgets=oldWidgets;R::panels=oldPanels;R::ready=oldReady;R::opened=oldOpened;gameActive=oldActive;world=std::move(oldWorld);EC::rules=std::move(oldRules);EC::overlay=oldOverlay;EC::shiftHeld=oldShift;EC::playerClassReader=oldClass;R::HoverHelp::readPath=oldPath;R::view=std::move(oldView);
}
