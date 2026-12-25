#pragma once
namespace HoverTests {
inline std::map<std::string,D2RL::Widgets::WidgetHandle> names;
inline std::map<D2RL::Widgets::WidgetHandle,std::string> captions;
inline std::vector<std::string> hitPath;inline bool hitValid=true;
inline WR __cdecl Find(const PluginContext*,Widgets::WidgetHandle,const char* name,Widgets::WidgetHandle* out) noexcept {
    const auto at=names.find(name);if(at==names.end())return WR::NotFound;*out=at->second;return WR::Success;
}
inline WR __cdecl Text(const PluginContext*,Widgets::WidgetHandle id,const char* value) noexcept {captions[id]=value;return WR::Success;}
inline bool Path(std::vector<std::string>& out){out=hitPath;return hitValid;}
struct Node {
    std::array<unsigned char,0x88> bytes{};std::string label;
    Node(const char* name,Node* parent=nullptr):label(name){
        const auto* text=label.data();const auto size=label.size();void* up=parent?parent->bytes.data():nullptr;
        std::memcpy(bytes.data()+8,&text,8);std::memcpy(bytes.data()+0x10,&size,8);std::memcpy(bytes.data()+0x30,&up,8);bytes[0x50]=bytes[0x51]=1;
    }
};
inline void Run() {
    using namespace TownVendor;const auto oldWidgets=widgets;const auto oldPanels=R::panels;const auto oldView=R::view;const auto oldMode=R::mode;const auto oldSelected=R::selected;
    const auto oldReady=R::ready.load(),oldOpened=R::opened.load(),oldSelection=R::hasSelection;const auto oldPath=R::HoverHelp::readPath;const auto oldStringId=stringId;const auto oldStringText=stringText;
    WidgetService ui{};ui.serviceSize=WidgetServiceSize;ui.serviceVersion=1;ui.findPanel=UiPanel;ui.findWidget=Find;ui.setText=Text;ui.releaseHandle=UiRelease;widgets=&ui;
    PanelService panelService{};panelService.getPanelInfo=UiInfo;R::panels=&panelService;R::ready=true;R::opened=true;R::hasSelection=false;R::mode=R::Mode::Buy;R::HoverHelp::readPath=Path;stringId=UiStringId;stringText=UiStringText;
    R::view={};R::view.game=generation.load();R::view.session=R::epoch.load();R::view.status="MissingPayment";R::view.failed=true;R::view.rows.resize(1);
    names={{"hint",1},{"status",2}};captions[2]="Missing: 2 Ist";
    Node root("madmike-town-vendor/Market"),buy("buy",&root),label("buy_label",&buy),ask("ask",&root),caret("caret",&ask),foreign("another-panel"),foreignBuy("buy",&foreign);
    std::vector<std::string> path;
    Check(R::HoverHelp::Collect(label.bytes.data(),root.bytes.data(),path)&&std::string_view(R::HoverHelp::Resolve(path,1))=="HelpBuy","native hovered label resolves its owning Buy control without coordinates or DPI assumptions");
    Check(!R::HoverHelp::Collect(foreignBuy.bytes.data(),root.bytes.data(),path),"same-named controls in another panel cannot supply Market help");
    buy.bytes[0x50]=0;Check(!R::HoverHelp::Collect(label.bytes.data(),root.bytes.data(),path),"a hidden ancestor prevents stale native hover help");buy.bytes[0x50]=1;
    void* cycle=label.bytes.data();std::memcpy(buy.bytes.data()+0x30,&cycle,8);Check(!R::HoverHelp::Collect(label.bytes.data(),root.bytes.data(),path),"corrupt parent cycles cannot trap the UI thread");void* up=root.bytes.data();std::memcpy(buy.bytes.data()+0x30,&up,8);
    std::array<unsigned char,0x1a8> container{},routing{};void* router=routing.data();void* hovered=buy.bytes.data();void* keyboard=ask.bytes.data();void* marketRoot=root.bytes.data();auto** roots=&marketRoot;std::size_t count=1;
    void* parentContainer=container.data();std::memcpy(root.bytes.data()+0x30,&parentContainer,8);
    std::memcpy(container.data()+0xd0,&router,8);std::memcpy(container.data()+0x58,&roots,8);std::memcpy(container.data()+0x60,&count,8);
    std::memcpy(routing.data()+0x178,&hovered,8);std::memcpy(routing.data()+0x190,&keyboard,8);
    Check(R::HoverHelp::NativePath(container.data(),path)&&std::string_view(R::HoverHelp::Resolve(path,1))=="HelpBuy","actual container-to-routing indirection uses mouse target instead of a different keyboard-focused input");
    hovered=foreignBuy.bytes.data();std::memcpy(routing.data()+0x178,&hovered,8);Check(!R::HoverHelp::NativePath(container.data(),path),"native routing rejects another panel's hover even when Market owns keyboard focus");
    Check(std::string_view(R::HoverHelp::Resolve({"caret","search","madmike-town-vendor/Market"},1))=="HelpSearch","unnamed internal decorations can resolve through their actual input parent");
    Check(std::string_view(R::HoverHelp::Resolve({"secondary_label","secondary"},1))=="HelpSave","Save Search label resolves its exact native action");
    Check(std::string_view(R::HoverHelp::Resolve({"icon0"},0))=="Hint"&&std::string_view(R::HoverHelp::Resolve({"name0_magic"},1))=="HelpBuy","only populated native listing targets provide row help");
    Check(std::string_view(R::HoverHelp::Resolve({"catcher","madmike-town-vendor/Market"},1))=="Hint","background and gaps cannot borrow a nearby control's explanation");
    R::mode=R::Mode::Own;R::hasSelection=true;R::selected.status="sold";Check(std::string_view(R::HoverHelp::Key("action"))=="HelpCollect","sold-listing action explains payment collection");R::selected.status="expired";Check(std::string_view(R::HoverHelp::Key("action"))=="HelpReturn","expired-listing action explains returning the original");
    Check(std::string_view(R::HoverHelp::Key("payment"))=="HelpReceivePayment","own-listing payment describes receiving payment rather than spending it");
    R::mode=R::Mode::Sell;Check(std::string_view(R::HoverHelp::Key("ask"))=="HelpAsk"&&std::string_view(R::HoverHelp::Key("action"))=="HelpListAction","price entry and listing action have distinct control-specific explanations");
    R::mode=R::Mode::Watch;Check(std::string_view(R::HoverHelp::Key("secondary"))=="HelpRemove"&&std::string_view(R::HoverHelp::Key("action"))=="HelpApply","Saved Searches controls explain their own actions");
    R::mode=R::Mode::Buy;hitPath={"search"};hitValid=true;R::HoverHelp::Update(true);Check(!captions[1].empty()&&captions[2]=="Missing: 2 Ist"&&R::view.failed,"native hover help updates the footer without erasing transaction errors or changing input focus");
    hitValid=false;R::HoverHelp::Update(true);Check(captions[1]==R::L("Hint")&&captions[2]=="Missing: 2 Ist","absent or foreign mouse targets restore the ordinary hint while preserving errors");
    widgets=oldWidgets;R::panels=oldPanels;R::view=oldView;R::mode=oldMode;R::selected=oldSelected;R::ready=oldReady;R::opened=oldOpened;R::hasSelection=oldSelection;R::HoverHelp::readPath=oldPath;stringId=oldStringId;stringText=oldStringText;R::HoverHelp::lastKey.clear();R::HoverHelp::lastEpoch=0;R::HoverHelp::nextCheck=0;names.clear();captions.clear();hitPath.clear();hitValid=true;
}
}
