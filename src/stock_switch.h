#pragma once
// Included inside TownVendor. Stock replacement stays in the native game-thread
// shop session, reached through the ordinary validated shop request.
namespace TownVendor::StockSwitch {
const D2RL::PanelService* panels{};
D2RL::Panels::RegistrationHandle panel{};
struct Suppressed {bool captured{},collapsed{};D2RL::Widgets::State state{};D2RL::Widgets::Rect rect{};std::uint64_t game{};};
std::array<Suppressed,2> suppressed;
constexpr std::array<const char*,2> refreshNames{"button_refresh","D2RLoaderRefreshStock"};
std::atomic_bool pending{};
std::atomic_uint npcId{},requested{};
std::atomic_uint64_t requestGame{};
bool wasOpen{};
using PriceFn=int(__fastcall*)(void*,void*,unsigned,void*,int,int) noexcept;
std::atomic<PriceFn> originalPrice{};
int __fastcall Price(void* player,void* item,unsigned difficulty,void* quests,int vendor,int kind) noexcept {
    const auto next=originalPrice.load(std::memory_order_acquire);
    const auto normal=next?next(player,item,difficulty,quests,vendor,kind):0;
    Head buyer{},stockItem{};
    if(kind==0&&gameActive.load()&&installed.load()&&activeProfile.load()==1
        &&stockSettings.hasShop&&stockSettings.enabled&&stockSettings.alternateGoldPrice>0&&!stockSettings.alternateEntries.empty()
        &&vendor>=0&&MerchantTown(static_cast<unsigned>(vendor))<5&&difficulty<=2
        &&Read(player,0,buyer)&&buyer.type==0&&Read(item,0,stockItem)&&stockItem.type==4&&Enabled(unitBank(player)))
        return stockSettings.alternateGoldPrice;
    return normal;
}

void Update(bool own) noexcept {
    D2RL::Widgets::WidgetHandle vendor{};WidgetScope handles;
    if((own||std::any_of(suppressed.begin(),suppressed.end(),[](const auto& s){return s.captured;}))
        &&widgets->findPanel(owner,"VendorPanelLayout",&vendor)==D2RL::Widgets::Result::Success){
        handles.Keep(vendor);
        for(unsigned i=0;i<refreshNames.size();++i){
            D2RL::Widgets::WidgetHandle refresh{};
            if(widgets->findWidget(owner,vendor,refreshNames[i],&refresh)!=D2RL::Widgets::Result::Success)continue;
            handles.Keep(refresh);auto& saved=suppressed[i];
            D2RL::Widgets::State current{};D2RL::Widgets::Rect bounds{};
            if(widgets->getWidgetState(owner,refresh,&current)!=D2RL::Widgets::Result::Success
                ||widgets->getWidgetRect(owner,refresh,&bounds)!=D2RL::Widgets::Result::Success)continue;
            if(saved.captured&&saved.game!=generation.load())saved={};
            if(own){
                if(!saved.captured){
                    if(bounds.width<=0||bounds.height<=0)continue; // Wait for sprite geometry.
                    saved.captured=true;saved.state=current;saved.rect=bounds;saved.game=generation.load();
                }
                // Loader updates can re-enable an invisible control. A zero-area
                // hitbox cannot supply its old tooltip or intercept the switch.
                if(bounds.width>0||bounds.height>0){
                    if(bounds.width>0)saved.rect.width=bounds.width;if(bounds.height>0)saved.rect.height=bounds.height;
                    auto hidden=bounds;hidden.width=hidden.height=0;
                    if(widgets->setWidgetRect(owner,refresh,&hidden)==D2RL::Widgets::Result::Success)saved.collapsed=true;}
                widgets->setWidgetVisible(owner,refresh,false);widgets->setWidgetEnabled(owner,refresh,false);
            }else if(saved.captured){
                // Restore only the dimensions/state we suppressed. Native shop
                // configuration may already have supplied new geometry or flags.
                if(saved.collapsed&&(bounds.width==0||bounds.height==0)){
                    if(bounds.width==0)bounds.width=saved.rect.width;if(bounds.height==0)bounds.height=saved.rect.height;
                    if(widgets->setWidgetRect(owner,refresh,&bounds)!=D2RL::Widgets::Result::Success)continue;
                }
                if(!current.visible&&!current.enabled){
                    widgets->setWidgetVisible(owner,refresh,saved.state.visible);
                    widgets->setWidgetEnabled(owner,refresh,saved.state.enabled);
                }
                saved={};
            }
        }
    }
    const bool show=own&&!stockSettings.alternateEntries.empty();
    if(panels&&panel){
        D2RL::Panels::PanelInfo info{};info.structSize=D2RL::Panels::PanelInfoSize;
        if(panels->getPanelInfo(owner,panel,&info)==D2RL::Panels::Result::Success){
            const bool open=info.presentationState==D2RL::Panels::PresentationState::Open;
            if(show&&!open)panels->openPanel(owner,panel);
            else if(!show&&open)panels->closePanel(owner,panel);
        }
        if(show){
            D2RL::Widgets::WidgetHandle root{},button{};
            if(widgets->findPanel(owner,"madmike-town-vendor/StockSwitch",&root)==D2RL::Widgets::Result::Success){
                handles.Keep(root);
                if(widgets->findWidget(owner,root,"switch",&button)==D2RL::Widgets::Result::Success){
                    handles.Keep(button);widgets->setWidgetEnabled(owner,button,!pending.load());
                    // This independent button has no native tooltip text style.
                    // An empty tooltip avoids a clipped, blank hover rectangle.
                    widgets->setTooltipText(owner,button,"");
                }
            }
        }
    }
    if(!own&&wasOpen&&!*At<unsigned*>(0x2a48760))pending=false;
    wasOpen=own;
}
void Reset() noexcept {pending=false;activeProfile=0;for(auto& profile:generatedProfile)profile=2;}

D2RL::SharedEvents::UiMessageAction __cdecl Message(const D2RL::PluginContext*,const D2RL::SharedEvents::UiMessageEvent* event,void*) noexcept {
    using A=D2RL::SharedEvents::UiMessageAction;
    if(event&&event->structSize>=D2RL::SharedEvents::UiMessageEventRequiredSize&&event->target&&event->command
        &&std::string_view(event->target)=="VendorPanelMessage"
        &&(std::string_view(event->command)=="RefreshTradeStock"||std::string_view(event->command)=="RefreshAll")
        &&gameActive.load()&&installed.load()&&stockSettings.hasShop&&stockSettings.enabled
        &&*At<unsigned*>(0x2a48760)&&*At<unsigned*>(0x2a486a4)==2){
        auto* npc=clientUnit(*At<unsigned*>(0x2a4875c),1);
        if(IsMerchant(npc)&&Enabled(unitBank(npc)))return A::Consume;
    }
    if(!event||event->structSize<D2RL::SharedEvents::UiMessageEventRequiredSize||!event->target||!event->command
        ||std::string_view(event->target)!="PanelManager"||std::string_view(event->command)!="OpenPanel"||!event->text
        ||std::string_view(event->text)!="MadMikeTownVendorSwitchStock")return A::Continue;
    if(stockSettings.alternateEntries.empty()||!gameActive.load()||!installed.load()||!*At<unsigned*>(0x2a48760)||*At<unsigned*>(0x2a486a4)!=2)return A::Consume;
    const auto id=*At<unsigned*>(0x2a4875c);auto* npc=clientUnit(id,1);
    if(!IsMerchant(npc)||!Enabled(unitBank(npc))||pending.load())return A::Consume;
    requested=1-activeProfile.load();npcId=id;requestGame=generation.load();pending.store(true,std::memory_order_release);
    sendShopCommand(0x38,1,id);return A::Consume;
}
void __fastcall Session(void* game,void* npc,void* player,unsigned char mode) noexcept {
    Head head{};
    if(mode==2&&game&&player&&IsMerchant(npc)&&Read(npc,0,head)&&Enabled(unitBank(npc))){
        const auto town=MerchantTown(head.classId);
        const bool switching=pending.load(std::memory_order_acquire)&&requestGame.load()==generation.load()&&head.id==npcId.load();
        const auto selected=switching?requested.load():activeProfile.load();
        const auto generated=generatedProfile[town].load();
        if(switching||(generated<2&&generated!=selected)){
            int index{};auto* record=npcRecord(game,npc,&index);std::uint16_t actual{};
            if(Read(record,0,actual)&&actual==head.classId){
                {std::lock_guard lock(generatedStockMutex);generatedStock[town]={};}
                clearStock(game,record,npc);generatedProfile[town]=2;activeProfile=selected;
            }else owner->LogWarn("Curator: stock switch refused because its independent merchant record was unavailable.");
            if(switching)pending=false;
        }
    }
    if(const auto next=originalSession.load(std::memory_order_acquire))next(game,npc,player,mode);
}
bool Initialize(const D2RL::PluginContext* context) {
    if(stockSettings.alternateEntries.empty())return true;
    const D2RL::ResourceService* resources{};const D2RL::SharedEventService* events{};
    if(context->QueryService(&resources)!=D2RL::ServiceQueryResult::Success||!D2RL::HasResourceServiceField(resources,D2RL::ResourceServiceRequiredSize)||!resources->registerResource
        ||context->QueryService(&panels)!=D2RL::ServiceQueryResult::Success||!D2RL::HasPanelServiceField(panels,D2RL::PanelServiceRequiredSize)||!panels->registerPanel||!panels->openPanel||!panels->closePanel||!panels->getPanelInfo
        ||context->QueryService(&events)!=D2RL::ServiceQueryResult::Success||!D2RL::HasSharedEventServiceField(events,D2RL::SharedEventServiceRequiredSize)||!events->registerUiMessageListener
        ||!widgets->setTooltipText)return false;
    const auto add=[&](const char* path,auto bytes){D2RL::Resources::RegistrationHandle handle{};
        const D2RL::Resources::ResourceRegistration request{.structSize=D2RL::Resources::ResourceRegistrationSize,.path=path,.bytes=bytes.data(),.byteCount=bytes.size()};
        return !bytes.empty()&&resources->registerResource(context,&request,&handle)==D2RL::Resources::Result::Success;};
    if(!add("data/local/lng/strings/d2rloader/madmike-town-vendor/stock.json",MarketRuntime::Resource(1117))
        ||!add("data/hd/global/ui/d2rloader/madmike-town-vendor/questionbutton.sprite",MarketRuntime::Resource(1118))
        ||!add("data/hd/global/ui/d2rloader/madmike-town-vendor/questionbutton.lowend.sprite",MarketRuntime::Resource(1119)))return false;
    // A small independent panel avoids editing a shared vendor layout on disk.
    // No click catcher, background or focusable default extends beyond the button.
    constexpr std::string_view hd=R"JSON({"type":"Panel","name":"madmike-town-vendor/StockSwitch","fields":{"priority":6,"anchor":"$LeftPanelAnchor","rect":{"x":169,"y":1277,"width":110,"height":110}},"children":[{"type":"ButtonWidget","name":"switch","fields":{"rect":{"x":0,"y":0,"width":110,"height":110},"filename":"d2rloader\\madmike-town-vendor\\questionbutton","normalFrame":0,"pressedFrame":1,"hoveredFrame":2,"disabledFrame":3,"focusOnMouseOver":false,"sound":"cursor_menu_select_hd","onClickMessage":"PanelManager:OpenPanel:MadMikeTownVendorSwitchStock"}}]})JSON";
    if(!add("data/global/ui/layouts/madmike-town-vendor/StockSwitchhd.json",hd))return false;
    const D2RL::Panels::PanelRegistration registration{.structSize=D2RL::Panels::PanelRegistrationSize,.flags=D2RL::Panels::PanelFlags::None,.localId="StockSwitch"};
    if(panels->registerPanel(context,&registration,&panel)!=D2RL::Panels::Result::Success)return false;
    const D2RL::SharedEvents::UiMessageListener listener{.structSize=D2RL::SharedEvents::UiMessageListenerSize,.callback=Message};D2RL::SharedEvents::ListenerHandle handle{};
    return events->registerUiMessageListener(context,&listener,&handle)==D2RL::SharedEvents::Result::Success;
}
}
