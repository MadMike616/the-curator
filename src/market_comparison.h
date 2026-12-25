#pragma once
// Read-only equipment lookup and hit-transparent comparison cards. MIT, MadMike.
namespace EquipmentCompare {
struct Rule {std::set<int> slots;bool weapon{},twoHanded{},oneOrTwo{},claw{};};
using Rules=std::map<std::uint32_t,Rule>;
Rules rules;
Rules ReadRules(const std::filesystem::path& package,const Scrap::Definitions& bases) {
    const std::map<std::string,int> body{{"head",1},{"neck",2},{"tors",3},{"rarm",4},{"larm",5},{"rrin",6},{"lrin",7},{"belt",8},{"feet",9},{"glov",10}};
    std::map<std::string,std::set<int>> slots;
    for(const auto& row:MarketDisplay::ReadDisplayTable(package/"data/global/excel/itemtypes.txt")){
        const auto type=MarketTraits::Field(row,"Code");for(const auto* key:{"BodyLoc1","BodyLoc2"})if(const auto at=body.find(MarketTraits::Field(row,key));at!=body.end())slots[type].insert(at->second);
    }
    Rules result;for(const auto* file:{"weapons.txt","armor.txt","misc.txt"})for(const auto& row:MarketDisplay::ReadDisplayTable(package/"data/global/excel"/file)){
        std::uint32_t code{};if(!PackItemCode(MarketTraits::Field(row,"code"),code))continue;const auto base=bases.find(code);if(base==bases.end())continue;
        Rule rule;for(const auto& type:base->second.types)if(const auto at=slots.find(type);at!=slots.end())rule.slots.insert(at->second.begin(),at->second.end());
        rule.weapon=std::string_view(file)=="weapons.txt";rule.twoHanded=MarketTraits::Field(row,"2handed")=="1";rule.oneOrTwo=MarketTraits::Field(row,"1or2handed")=="1";
        rule.claw=base->second.types.contains("h2h")||base->second.types.contains("h2h2");if(!rule.slots.empty())result.emplace(code,std::move(rule));
    }return result;
}
std::set<int> Slots(const Rule& rule,unsigned playerClass) {
    auto slots=rule.slots;
    if(rule.weapon&&slots.contains(4)&&slots.contains(5)){
        const bool occupiesBoth=rule.twoHanded&&!(rule.oneOrTwo&&playerClass==4);
        if(!occupiesBoth&&playerClass!=4&&!(playerClass==6&&rule.claw))slots.erase(5);
    }return slots;
}
int HoveredRow(const std::vector<std::string>& names,unsigned count) {
    for(const auto& name:names)for(const auto* prefix:{"row","name","icon","condition","price","state","edge","fill","selected"}){
        const std::string_view p=prefix,n=name;if(!n.starts_with(p)||n.size()<=p.size())continue;const auto digit=n[p.size()];
        if(digit<'0'||digit>'7'||(n.size()>p.size()+1&&n[p.size()+1]!='_'))continue;
        const auto index=static_cast<unsigned>(digit-'0');return index<std::min(count,8u)?static_cast<int>(index):-1;
    }return -1;
}
struct Equipped {Items::ItemInfo item{};std::string text;};
std::vector<Equipped> EquippedItems(PlayerHandle actor,const Rule& rule,unsigned playerClass) {
    std::vector<Equipped> result;std::set<unsigned> identities;
    if(!inventory||!inventory->getEquippedItem||!items||!items->getItemInfo||!items->getItemTooltip)return result;
    for(const auto slot:Slots(rule,playerClass)){
        ItemHandle handle{};if(inventory->getEquippedItem(owner,actor,slot,&handle)!=Inventory::Result::Success||!handle)continue;
        Items::ItemInfo info{};info.structSize=Items::ItemInfoSize;
        if(items->getItemInfo(owner,handle,&info)!=Items::Result::Success||info.handle!=handle||info.container!=Items::ItemContainer::Equipment||!info.runtimeId)continue;
        const bool location=info.bodyLocation==slot||(slot==4&&info.bodyLocation==11)||(slot==5&&info.bodyLocation==12);
        if(!location||!identities.insert(info.runtimeId).second)continue;
        std::array<char,16384> text{};if(items->getItemTooltip(owner,handle,text.data(),static_cast<unsigned>(text.size()),nullptr)!=Items::Result::Success)continue;
        auto tooltip=MarketDisplay::Tooltip(text.data());if(!tooltip.empty())result.push_back({info,std::move(tooltip)});
        if(result.size()==2)break;
    }return result;
}
// These are native TextBoxWidget cards in the Market layout. The overlay
// callback supplies UI timing/viewport metrics only; it draws no text or boxes.
const OverlayService* overlay{};Overlay::CallbackHandle callback{};
std::vector<std::string> content;
std::vector<Widgets::Rect> cardBounds;
int suppressed{-1};ULONGLONG nextRead{},retryAfter{};std::uint64_t lastEpoch{};
float layoutWidth{},layoutHeight{};bool pendingLayout{},laidOut{};unsigned layoutAttempts{};
void RestoreTooltip() {
    if(suppressed<0)return;const auto index=static_cast<unsigned>(suppressed);std::string text;
    {std::lock_guard lock(viewMutex);const auto at=static_cast<std::size_t>(view.page)*8+index;if(at<view.rows.size())text=view.rows[at].tooltipText;}
    With("row"+std::to_string(index),[&](auto handle){widgets->setTooltipText(owner,handle,text.c_str());});suppressed=-1;
}
void HideCards() {
    if(!widgets||!widgets->setWidgetVisible)return;
    for(unsigned i=0;i<3;++i)With("compare"+std::to_string(i),[&](auto handle){widgets->setWidgetVisible(owner,handle,false);});
}
void Reset() {
    if(suppressed>=0||!content.empty()||pendingLayout||laidOut){RestoreTooltip();HideCards();}
    content.clear();cardBounds.clear();pendingLayout=laidOut=false;layoutAttempts=0;nextRead=0;lastEpoch=epoch.load();
}
void SuppressCurrent() {if(suppressed>=0&&laidOut)With("row"+std::to_string(suppressed),[&](auto handle){widgets->setTooltipText(owner,handle,"");});}
bool ReadShift() noexcept {
    DWORD process{};const auto window=GetForegroundWindow();return window&&GetWindowThreadProcessId(window,&process)&&process==GetCurrentProcessId()&&(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;
}
bool (*shiftHeld)()=ReadShift;
unsigned ReadPlayerClass() {Head head{};return Read(LocalUnit(),0,head)&&head.type==0&&head.classId<7?head.classId:UINT32_MAX;}
unsigned (*playerClassReader)()=ReadPlayerClass;
bool SetBounds(std::string_view name,const Widgets::Rect& rect) {
    bool result=false;With(name,[&](auto handle){result=widgets->setWidgetRect(owner,handle,&rect)==Widgets::Result::Success;});return result;
}
bool ReadBounds(std::string_view name,Widgets::Rect& rect) {
    bool result=false;With(name,[&](auto handle){result=widgets->getWidgetRect(owner,handle,&rect)==Widgets::Result::Success;});return result;
}
struct Area {float left{},top{},right{},bottom{},anchorX{},belowY{},aboveY{},scaleX{1},scaleY{1};};
bool ReadArea(const Overlay::Frame& frame,int row,Area& area) {
    Widgets::WidgetHandle root{};if(widgets->findPanel(owner,"madmike-town-vendor/Market",&root)!=Widgets::Result::Success||!root)return false;
    Widgets::Rect local{};Widgets::ScreenRect screen{};
    const bool read=widgets->getWidgetRect(owner,root,&local)==Widgets::Result::Success&&widgets->getWidgetScreenRect(owner,root,&screen)==Widgets::Result::Success;
    widgets->releaseHandle(owner,root);
    if(!read||local.width<=0||local.height<=0||!std::isfinite(screen.x)||!std::isfinite(screen.y)||!std::isfinite(screen.width)||!std::isfinite(screen.height)||screen.width<=0||screen.height<=0)return false;
    const auto sx=screen.width/local.width,sy=screen.height/local.height;
    if(sx<.05f||sy<.05f||sx>8||sy>8)return false;
    Widgets::Rect target{};if(!ReadBounds("row"+std::to_string(row),target))return false;
    area={-screen.x/sx,-screen.y/sy,(frame.screenWidth-screen.x)/sx,(frame.screenHeight-screen.y)/sy,
        target.x+target.width*.5f,static_cast<float>(target.y+target.height+4),static_cast<float>(target.y),sx,sy};
    return std::isfinite(area.right)&&std::isfinite(area.bottom)&&area.right-area.left>=160&&area.bottom-area.top>=160;
}
std::vector<Widgets::Rect> Arrange(const std::vector<Widgets::Rect>& measured,const Area& area) {
    constexpr int padX=20,padY=12,gap=18,margin=12;
    if(measured.size()<2||measured.size()>3)return {};
    const auto availableWidth=area.right-area.left-margin*2,availableHeight=area.bottom-area.top-margin*2;
    if(!std::isfinite(availableWidth)||!std::isfinite(availableHeight)||availableWidth<=0||availableHeight<=0
        ||!std::isfinite(area.anchorX)||!std::isfinite(area.belowY)||!std::isfinite(area.aboveY))return {};
    int total=gap*static_cast<int>(measured.size()-1),equippedWidth=0,equippedHeight=0,equippedColumnHeight=0;
    for(unsigned i=0;i<measured.size();++i){const auto& r=measured[i];
        if(r.width<=0||r.height<=0||r.width>8192||r.height>8192||r.width+padX*2>availableWidth||r.height+padY*2>availableHeight)return {};
        total+=r.width+padX*2;if(i){equippedWidth=std::max(equippedWidth,r.width+padX*2);equippedHeight=std::max(equippedHeight,r.height+padY*2);equippedColumnHeight+=r.height+padY*2+(i>1?gap:0);}
    }
    const auto mainWidth=measured[0].width+padX*2,mainHeight=measured[0].height+padY*2;
    const bool stacked=total>availableWidth;
    const auto groupWidth=stacked?mainWidth+gap+equippedWidth:total;
    if(groupWidth>availableWidth||(stacked&&equippedColumnHeight>availableHeight))return {};
    // Anchor the hovered item by its own size, not the combined width or the
    // height of a taller equipped item. Move left only if the right edge needs it.
    const auto x=std::clamp(area.anchorX-mainWidth*.5f,area.left+margin,area.right-margin-groupWidth);
    auto y=area.aboveY-mainHeight;if(y<area.top+margin)y=area.belowY;
    y=std::clamp(y,area.top+margin,area.bottom-margin-mainHeight);
    std::vector<Widgets::Rect> result{{static_cast<int>(std::round(x)),static_cast<int>(std::round(y)),mainWidth,mainHeight}};
    auto equippedX=x+mainWidth+gap;
    auto equippedY=std::clamp(y,area.top+margin,area.bottom-margin-(stacked?equippedColumnHeight:equippedHeight));
    for(unsigned i=1;i<measured.size();++i){const auto& r=measured[i];result.push_back({static_cast<int>(std::round(equippedX)),static_cast<int>(std::round(equippedY)),r.width+padX*2,r.height+padY*2});
        if(stacked)equippedY+=r.height+padY*2+gap;else equippedX+=r.width+padX*2+gap;
    }return result;
}
bool StageCards(const std::vector<std::string>& fresh) {
    if(fresh.empty()||fresh.size()>3||std::any_of(fresh.begin(),fresh.end(),[](const auto& text){return text.empty()||text.size()>4095;}))return false;
    HideCards();bool good=true;
    for(unsigned i=0;i<fresh.size();++i){const auto suffix=std::to_string(i);bool textSet=false;
        With("compare_text"+suffix,[&](auto handle){textSet=widgets->setText(owner,handle,fresh[i].c_str())==Widgets::Result::Success;});
        good=textSet&&SetBounds("compare"+suffix,{-16000,-16000,0,0})&&good;
        With("compare"+suffix,[&](auto handle){widgets->setWidgetVisible(owner,handle,true);});
    }
    pendingLayout=good;laidOut=false;layoutAttempts=0;return good;
}
bool PositionCards(const Overlay::Frame& frame) {
    Area area;if(!ReadArea(frame,suppressed,area))return false;
    std::vector<Widgets::Rect> measured;for(unsigned i=0;i<content.size();++i){Widgets::Rect text{};if(!ReadBounds("compare_text"+std::to_string(i),text))return false;measured.push_back(text);}
    const auto bounds=Arrange(measured,area);if(bounds.size()!=content.size())return false;
    // One native unit is less than a screen pixel at common HD scales. Round
    // thickness up so every edge survives rasterization, without an opaque backing.
    const int edgeX=static_cast<int>(std::ceil(1.f/area.scaleX)),edgeY=static_cast<int>(std::ceil(1.f/area.scaleY));
    for(unsigned i=0;i<bounds.size();++i){const auto suffix=std::to_string(i);const auto& rect=bounds[i];
        if(!SetBounds("compare_top"+suffix,{0,0,rect.width,edgeY})||!SetBounds("compare_bottom"+suffix,{0,rect.height-edgeY,rect.width,edgeY})
            ||!SetBounds("compare_left"+suffix,{0,edgeY,edgeX,rect.height-edgeY*2})||!SetBounds("compare_right"+suffix,{rect.width-edgeX,edgeY,edgeX,rect.height-edgeY*2})
            ||!SetBounds("compare_fill"+suffix,{edgeX,edgeY,rect.width-edgeX*2,rect.height-edgeY*2})||!SetBounds("compare"+suffix,rect))return false;
    }
    cardBounds=bounds;layoutWidth=frame.screenWidth;layoutHeight=frame.screenHeight;pendingLayout=false;laidOut=true;SuppressCurrent();return true;
}
void __cdecl Draw(const PluginContext*,const Overlay::Frame* frame,void*) noexcept {
    try {
        if(!frame||frame->structSize<Overlay::FrameSize||!std::isfinite(frame->screenWidth)||!std::isfinite(frame->screenHeight)||frame->screenWidth<320||frame->screenHeight<240)return;
        if(!IsOpen()||!gameActive.load()||!shiftHeld()){if(suppressed>=0||!content.empty())Reset();return;}
        if(lastEpoch!=epoch.load()){Reset();retryAfter=0;}
        const auto now=GetTickCount64();if(now<retryAfter)return;
        if(now>=nextRead){nextRead=now+100;
            Row hovered;std::vector<std::string> names;unsigned count{};int index=-1;
            {std::lock_guard lock(viewMutex);const auto first=static_cast<std::size_t>(view.page)*8;if(first<view.rows.size())count=static_cast<unsigned>(std::min<std::size_t>(8,view.rows.size()-first));}
            if(HoverHelp::readPath(names))index=HoveredRow(names,count);
            if(index>=0){std::lock_guard lock(viewMutex);const auto at=static_cast<std::size_t>(view.page)*8+static_cast<unsigned>(index);if(at<view.rows.size())hovered=view.rows[at];}
            const auto rule=rules.find(hovered.item.code);PlayerHandle actor{};
            if(index<0||hovered.randomJewels||hovered.tooltipText.empty()||rule==rules.end()||inventory->getLocalPlayer(owner,&actor)!=Inventory::Result::Success||!actor){Reset();return;}
            auto equipped=EquippedItems(actor,rule->second,playerClassReader());if(equipped.empty()){Reset();return;}
            std::vector<std::string> fresh{hovered.tooltipText};for(const auto& entry:equipped)fresh.push_back(entry.text+"\n"+MarketDisplay::Tag('5')+L("CompareEquipped"));
            if(suppressed!=index||fresh!=content){Reset();suppressed=index;content=std::move(fresh);nextRead=now+100;
                if(!StageCards(content)){Reset();retryAfter=now+1000;}return;
            }
        }
        if(content.empty())return;
        if(pendingLayout){if(!PositionCards(*frame)&&++layoutAttempts>=3){Reset();retryAfter=now+1000;}return;}
        if(laidOut&&(layoutWidth!=frame->screenWidth||layoutHeight!=frame->screenHeight)){
            if(!PositionCards(*frame)){Reset();retryAfter=now+1000;}
        }
    }catch(...){try{Reset();retryAfter=GetTickCount64()+1000;}catch(...){}}
}
void Initialize(const PluginContext* context,const std::filesystem::path& package,const Scrap::Definitions& bases) {
    rules=ReadRules(package,bases);if(callback)return;
    if(context->QueryService(&overlay)!=ServiceQueryResult::Success||!HasOverlayServiceField(overlay,OverlayServiceRequiredSize)||!overlay->registerFrameCallback||!inventory->getEquippedItem||!widgets->getWidgetRect||!widgets->getWidgetScreenRect||!widgets->setWidgetRect||!widgets->setText||!widgets->setWidgetVisible){overlay=nullptr;context->LogWarn("Curator Market: native Shift comparison is unavailable because its SDK timing/widget/equipment services are missing.");return;}
    const Overlay::CallbackRegistration registration{.structSize=Overlay::CallbackRegistrationSize,.phase=Overlay::Phase::AfterGameUi,.priority=-20,.callback=Draw};
    if(overlay->registerFrameCallback(context,&registration,&callback)!=Overlay::Result::Success){overlay=nullptr;context->LogWarn("Curator Market: native Shift comparison could not register its UI callback.");}
}
}
