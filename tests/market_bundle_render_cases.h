#pragma once
std::string bundleNativeTitle;bool bundleRanges{};unsigned bundlePreviewCalls{};
bool BundleRanges() noexcept{return bundleRanges;}
Items::Result __cdecl BundlePreview(const PluginContext*,const Items::ItemPreviewSpec*,char* out,unsigned capacity,unsigned*) noexcept {
    ++bundlePreviewCalls;
    const auto text=bundleNativeTitle.empty()?std::string{}:"Item description\n"+TownVendor::MarketDisplay::Tag('0')+bundleNativeTitle;
    if(capacity<=text.size())return Items::Result::BufferTooSmall;std::memcpy(out,text.c_str(),text.size()+1);return Items::Result::Success;
}
inline void BundleRenderCases() {
    using namespace TownVendor;const auto oldWidgets=widgets;const auto oldItems=R::items;const auto oldPanels=R::panels;const auto oldView=R::view;const auto oldMode=R::mode;
    const auto oldReady=R::ready.load(),oldOpened=R::opened.load(),oldHasSelection=R::hasSelection;const auto oldSelected=R::selected;const auto oldRanges=R::rangeHeld;const auto oldCategories=R::categories;
    const auto oldStringId=stringId;const auto oldStringText=stringText;stringId=UiStringId;stringText=UiStringText;
    WidgetService ui{};ui.findPanel=UiPanel;ui.findWidget=UiFind;ui.setWidgetVisible=UiFlag;ui.setWidgetEnabled=UiFlag;ui.setText=UiText;ui.setTooltipText=UiText;ui.releaseHandle=UiRelease;ui.setImageSprite=UiImage;widgets=&ui;
    PanelService panelService{};panelService.getPanelInfo=UiInfo;R::panels=&panelService;ItemService itemService{};itemService.getItemPreviewTooltip=BundlePreview;R::items=&itemService;
    R::ready=true;R::opened=true;R::mode=R::Mode::Buy;R::rangeHeld=BundleRanges;R::view={};R::view.game=generation.load();R::view.session=R::epoch.load();R::view.mode=R::Mode::Buy;
    R::Row row;row.id=421;row.name="Perfect Sapphire";row.bundleCount=8;row.price="2 Ist";row.status="available";row.action=true;row.item=Item(1,"gpb",Items::ItemContainer::CustomPage,11);row.previewValid=true;row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.code=row.item.code;row.preview.quality=Items::Quality::Normal;
    R::view.rows={row};R::selected=row;R::hasSelection=true;bundleNativeTitle="Saphir parfait";
    Check(R::SearchMatches(MarketSearch::Parse("pack sapphire"),row.name,row.item,nullptr,"",false,8),"pack search finds a matching multi-unit gem offer");
    Check(R::SearchMatches(MarketSearch::Parse("bundles"),row.name,row.item,nullptr,"",false,8)&&!R::SearchMatches(MarketSearch::Parse("packs"),row.name,row.item,nullptr,"",false,1),"bundle aliases are indexed only for multi-unit offers");
    for(bool ranges:{false,true,false}){bundleRanges=ranges;R::Render(owner,nullptr);
        Check(inputText[nameHandles.at("name0")]=="8 \xc3\x97 Saphir parfait","actual row widget retains pack quantity after native localized name replacement");
        Check(inputText[90]=="8 \xc3\x97 Saphir parfait"&&inputText[4]=="2 Ist","selected pack retains quantity and the unchanged total lot price");
        Check(R::view.rows[0].name=="Saphir parfait"&&R::view.rows[0].bundleCount==8,"render cache stores unit name separately so repeated and Ctrl renders cannot lose or duplicate quantity");
    }
    R::view.rows[0].bundleCount=1;R::Render(owner,nullptr);Check(inputText[nameHandles.at("name0")]=="Saphir parfait"&&inputText[90]=="Saphir parfait","single-item row and selection do not receive a pack prefix");
    PackItemCode("r01",R::view.rows[0].item.code);R::view.rows[0].preview.code=R::view.rows[0].item.code;R::categories[R::view.rows[0].item.code].rune=true;R::view.rows[0].bundleCount=3;bundleNativeTitle="El Rune";R::Render(owner,nullptr);
    Check(inputText[nameHandles.at("name0_crafted")]=="3 \xc3\x97 El Rune","rune pack quantity reaches the orange native-name widget");
    R::view.rows[0].name="El Rune";bundleNativeTitle.clear();R::Render(owner,nullptr);Check(inputText[nameHandles.at("name0_crafted")]=="3 \xc3\x97 El Rune","quantity survives unavailable native tooltip text without accumulating prefixes");
    ui.setWidgetVisible=UiVisible;R::view.rows[0].item.handle=0;R::mode=R::view.mode=R::Mode::Own;R::view.rows[0].status="sold";R::Render(owner,nullptr);
    Check(visibleFlags[nameHandles.at("edge0_sold")]&&!visibleFlags[nameHandles.at("edge0_expired")],"sold My Listings row uses the green border independently of selection");
    R::view.rows[0].status="expired";R::Render(owner,nullptr);
    Check(!visibleFlags[nameHandles.at("edge0_sold")]&&visibleFlags[nameHandles.at("edge0_expired")],"expired My Listings row replaces green with the red border");
    R::view.rows[0].status="active";R::Render(owner,nullptr);Check(!visibleFlags[nameHandles.at("edge0_sold")]&&!visibleFlags[nameHandles.at("edge0_expired")],"waiting listings clear both status borders");
    R::view.rows[0].status="sold";R::mode=R::view.mode=R::Mode::Buy;R::Render(owner,nullptr);Check(!visibleFlags[nameHandles.at("edge0_sold")],"a recycled Buy row cannot retain a My Listings border");
    auto& jewels=R::view.rows[0];jewels.randomJewels=true;jewels.name="Random Jewels";jewels.bundleCount=30;PackItemCode("jew",jewels.item.code);jewels.item.quality=Items::Quality::Rare;
    bundleNativeTitle="First Jewel of Misleading Stats";const auto beforeJewels=bundlePreviewCalls;
    for(bool ranges:{false,true,false}){bundleRanges=ranges;R::Render(owner,nullptr);
        Check(inputText[nameHandles.at("row0")]==MarketDisplay::Tag('0')+"Random Jewels","random jewel tooltip contains only its pack label, including with Ctrl held");
        Check(inputText[nameHandles.at("name0")]=="30 \xc3\x97 Random Jewels"&&inputText[90]=="30 \xc3\x97 Random Jewels","random jewel row and selected title keep the pack name and quantity");
        Check(bundlePreviewCalls==beforeJewels,"random jewel packs never request a member's native tooltip even when preview data is present");
    }
    auto& activity=R::view.rows[0];activity.randomJewels=false;activity.name="Requested Base";activity.tooltip="Requested Base\nNormal / 4 sockets\nSupply exact items";activity.bundleCount=1;
    for(auto tab:{R::Mode::History,R::Mode::Watch}){R::mode=R::view.mode=tab;R::Render(owner,nullptr);
        Check(inputText[nameHandles.at("row0")]==MarketDisplay::Tag('0')+activity.tooltip&&R::view.rows[0].name=="Requested Base","activity tabs retain their own labels and explanatory tooltips");
        Check(bundlePreviewCalls==beforeJewels&&!visibleFlags[nameHandles.at("edge0_sold")]&&!visibleFlags[nameHandles.at("edge0_expired")],"activity rows never render a fabricated item preview or My Listings status border");}
    R::view.rows.clear();R::mode=R::view.mode=R::Mode::Own;R::Render(owner,nullptr);Check(!visibleFlags[nameHandles.at("edge0_sold")]&&!visibleFlags[nameHandles.at("edge0_expired")],"empty recycled rows clear sale status borders");
    widgets=oldWidgets;R::items=oldItems;R::panels=oldPanels;R::view=oldView;R::mode=oldMode;R::ready=oldReady;R::opened=oldOpened;R::hasSelection=oldHasSelection;R::selected=oldSelected;R::rangeHeld=oldRanges;R::categories=oldCategories;stringId=oldStringId;stringText=oldStringText;
}
inline void LoadingViewCases() {
    using namespace TownVendor;const auto oldWidgets=widgets;const auto oldPanels=R::panels;const auto oldView=R::view;const auto oldMode=R::mode;
    const auto oldReady=R::ready.load(),oldOpened=R::opened.load(),oldSelection=R::hasSelection;const auto oldPage=R::pageNumber;const auto oldRanges=R::rangeHeld;
    const auto oldStringId=stringId;const auto oldStringText=stringText;stringId=UiStringId;stringText=UiStringText;
    WidgetService ui{};ui.findPanel=UiPanel;ui.findWidget=UiFind;ui.setWidgetVisible=UiVisible;ui.setWidgetEnabled=UiFlag;ui.setText=UiText;ui.setTooltipText=UiText;ui.releaseHandle=UiRelease;widgets=&ui;
    PanelService panelService{};panelService.getPanelInfo=UiInfo;R::panels=&panelService;R::ready=true;R::opened=true;R::hasSelection=false;R::mode=R::Mode::Buy;R::rangeHeld=BundleRanges;
    R::view={};R::view.game=generation.load();R::view.session=R::epoch.load();R::view.mode=R::Mode::Own;R::view.page=3;R::view.status="Ready";R::view.rows.resize(32);
    for(unsigned i=0;i<8;++i)for(const auto* status:{"sold","expired"})R::With("edge"+std::to_string(i)+"_"+status,[&](auto handle){ui.setWidgetVisible(owner,handle,true);});
    R::ShowLoadingView();
    Check(R::view.rows.empty()&&R::view.mode==R::Mode::Buy&&R::view.status=="Loading"&&R::pageNumber==0,"opening Market clears stale cached rows synchronously before offers are generated");
    for(unsigned i=0;i<8;++i)for(const auto* status:{"sold","expired"})Check(!visibleFlags.at(nameHandles.at("edge"+std::to_string(i)+"_"+status)),"every sale-status overlay is hidden during the first loading frame");
    for(unsigned i=0;i<8;++i)for(const auto* color:{"","_magic","_rare","_set","_unique","_crafted","_gray","_red"})Check(!visibleFlags.at(nameHandles.at("name"+std::to_string(i)+color)),"first loading frame contains no stale colored listing text");
    const auto oldThreads=threads;ThreadService scheduler{};scheduler.runOnUiThread=ScheduleUi;threads=&scheduler;
    R::view.rows.emplace_back();R::view.rows.back().id=123;R::Job failedJob;failedJob.game=generation.load();failedJob.session=R::epoch.load();failedJob.mode=R::Mode::Buy;
    R::PublishFailure(failedJob,"MissingPayment","2 Ist");Check(R::view.rows.size()==1&&R::view.rows[0].id==123&&R::view.failed&&R::view.detail=="2 Ist","action failure preserves visible offers and full specific error details");threads=oldThreads;
    widgets=oldWidgets;R::panels=oldPanels;R::view=oldView;R::mode=oldMode;R::ready=oldReady;R::opened=oldOpened;R::hasSelection=oldSelection;R::pageNumber=oldPage;R::rangeHeld=oldRanges;stringId=oldStringId;stringText=oldStringText;
}
