#pragma once
std::vector<std::string> historySprites;
WR __cdecl HistoryImage(const PluginContext*,Widgets::WidgetHandle,const char* sprite,const Widgets::Rect*) noexcept {historySprites.emplace_back(sprite);return WR::Success;}
Items::Result __cdecl HistoryNative(const PluginContext* context,ItemHandle handle,Items::NativeItemEditCallback callback,void* token) noexcept {
    const auto at=std::find_if(world.begin(),world.end(),[&](const auto& item){return item.handle==handle;});if(at==world.end())return Items::Result::StaleHandle;
    std::array<unsigned char,128> unit{},data{};TownVendor::Head head{4,at->classId,at->runtimeId};std::memcpy(unit.data(),&head,sizeof(head));auto* pointer=data.data();std::memcpy(unit.data()+0x10,&pointer,sizeof(pointer));data[0x5e]=2;
    callback(context,unit.data(),token);return Items::Result::Success;
}
inline void HistoryCases() {
    using namespace TownVendor;const auto oldWidgets=widgets;const auto oldItems=R::items;const auto oldPanels=R::panels;const auto oldView=R::view;const auto oldMode=R::mode;
    const auto oldReady=R::ready.load(),oldOpened=R::opened.load(),oldSelection=R::hasSelection;const auto oldRanges=R::rangeHeld;const auto oldCatalog=R::catalog;const auto oldDisplay=R::displayItems;const auto oldCategories=R::categories;
    const auto oldStringId=stringId;const auto oldStringText=stringText;stringId=UiStringId;stringText=UiStringText;
    WidgetService ui{};ui.findPanel=UiPanel;ui.findWidget=UiFind;ui.setWidgetVisible=UiVisible;ui.setWidgetEnabled=UiFlag;ui.setText=UiText;ui.setTooltipText=UiText;ui.releaseHandle=UiRelease;ui.setImageSprite=HistoryImage;widgets=&ui;
    PanelService panelService{};panelService.getPanelInfo=UiInfo;R::panels=&panelService;ItemService service{};service.getItemDetails=Details;service.getItemPreviewTooltip=BundlePreview;service.editNativeItem=HistoryNative;R::items=&service;
    R::ready=true;R::opened=true;R::hasSelection=false;R::mode=R::Mode::History;R::rangeHeld=BundleRanges;R::catalog={};R::displayItems.clear();R::categories.clear();
    R::view={};R::view.game=generation.load();R::view.session=R::epoch.load();R::view.mode=R::Mode::History;
    M::TradeRecord receipt;receipt.id=1;receipt.origin=1;receipt.owner="HistoryTester";receipt.name="Cunning Tiara of the Elephant";receipt.event="Bought";receipt.at=1000;PackItemCode("ci2",receipt.code);receipt.quality=4;
    R::displayItems[receipt.code].icon="ITEMS/armor/tiara";
    const auto beforePreview=bundlePreviewCalls;
    for(const auto& [quality,suffix]:std::array<std::pair<unsigned,const char*>,7>{{{2,""},{3,""},{4,"_magic"},{5,"_set"},{6,"_rare"},{7,"_unique"},{8,"_crafted"}}}){
        receipt.quality=quality;R::view.rows={R::HistoryRow(receipt)};historySprites.clear();R::Render(owner,nullptr);
        Check(inputText[nameHandles.at(std::string("name0")+suffix)]==receipt.name,"history uses its item's quality color despite a text-only tooltip");
        Check(historySprites==std::vector<std::string>{"ITEMS/armor/tiara"},"legacy history resolves the item image without a live native handle");
    }
    Check(bundlePreviewCalls==beforePreview,"history artwork never constructs or formats a synthetic gameplay item");
    Items::ItemInfo metadata{};metadata.quality=Items::Quality::Normal;metadata.socketCount=4;Check(R::HistoryColor(metadata)=='5',"socketed normal history names are gray");metadata.socketCount=0;metadata.stateFlags=Items::ItemStateEthereal;Check(R::HistoryColor(metadata)=='5',"ethereal normal history names are gray");
    M::Entry runeword;runeword.kind="runeword";Check(R::HistoryColor(metadata,&runeword)=='4',"runeword history names use gold instead of base quality");
    PackItemCode("r01",metadata.code);R::categories[metadata.code].rune=true;Check(R::HistoryColor(metadata)=='8',"rune history names are orange");
    M::Entry tiara;tiara.id="history:tiara";tiara.name=receipt.name;tiara.code=receipt.code;tiara.quality=4;tiara.kind="magic";tiara.icon="ITEMS/armor/tiara";R::catalog.entries={tiara};
    auto item=Item(900,"ci2",Items::ItemContainer::Inventory);item.quality=Items::Quality::Magic;item.stateFlags=Items::ItemStateIdentified;world={item};
    M::State state;state.nextId=2;M::Listing source;source.id=1;source.entry=tiara.id;source.name=receipt.name;source.owner=receipt.owner;source.status="purchased";source.created=100;source.expires=10000;source.item=R::Fingerprint(item);source.itemFlags=item.stateFlags;state.listings={source};
    M::RecordListing(state,source,"Bought",1000);R::CaptureHistoryArt(state,world,receipt.owner);
    Check(state.history[0].color=='3'&&state.history[0].icon==tiara.icon,"existing tiara history gains correct saved color and artwork from its original offer");
    auto missing=state;missing.listings[0].entry.clear();missing.history[0].color=0;missing.history[0].icon.clear();R::CaptureHistoryArt(missing,{},receipt.owner);Check(missing.history[0].color=='3'&&missing.history[0].icon==tiara.icon,"uncatalogued player items retain quality color and code-based artwork");
    M::Entry jewel; jewel.id="history:jewel";jewel.kind="rare";jewel.quality=6;PackItemCode("jew",jewel.code);jewel.icon="ITEMS/misc/gem/perfect_diamond";R::catalog.entries.push_back(jewel);
    auto gem=Item(901,"jew",Items::ItemContainer::CustomPage,12);gem.quality=Items::Quality::Rare;gem.stateFlags=Items::ItemStateIdentified;world={gem};auto sold=source;sold.id=state.nextId++;sold.entry=jewel.id;sold.name="Rare Jewel";sold.status="sold";sold.player=true;sold.item=R::Fingerprint(gem);state.listings.push_back(sold);
    R::CaptureListingArt(state,state.listings.back(),world);Check(state.listings.back().historyGraphic==2,"jewel artwork is captured in the listing before collection consumes its original");
    const auto saleHistory=state.history.size();M::RecordListing(state,state.listings.back(),"Sold",1001);Check(state.history.size()==saleHistory,"an uncollected sale cannot create a Sold receipt");
    world.clear();state.listings.back().status="claimed";M::RecordListing(state,state.listings.back(),"Sold",1002);R::CaptureHistoryArt(state,world,receipt.owner);
    Check(state.history.back().graphic==2&&state.history.back().color=='9',"completed collection retains the original rare jewel artwork after the original is consumed");
    state.listings.clear();const auto encoded=M::Serialize(state);auto restored=M::ParseState(encoded,R::catalog);Check(M::Serialize(restored)==encoded,"history color/icon/jewel variant survive reload without their original listing");
    R::view.rows={R::HistoryRow(restored.history.back())};historySprites.clear();R::Render(owner,nullptr);Check(historySprites==std::vector<std::string>{"ITEMS/misc/gem/perfect_diamond3"},"history render preserves the saved jewel color when no live handle exists");
    for(unsigned fault=0;fault<3;++fault){auto bad=restored;if(!fault)bad.history[0].icon="ITEMS/../bad";else if(fault==1)bad.history[0].color='X';else bad.history[0].graphic=6;bool rejected=false;try{M::ParseState(M::Serialize(bad),R::catalog);}catch(const std::exception&){rejected=true;}Check(rejected,"invalid persisted artwork fields are rejected before reaching native widgets");}
    widgets=oldWidgets;R::items=oldItems;R::panels=oldPanels;R::view=oldView;R::mode=oldMode;R::ready=oldReady;R::opened=oldOpened;R::hasSelection=oldSelection;R::rangeHeld=oldRanges;R::catalog=oldCatalog;R::displayItems=oldDisplay;R::categories=oldCategories;stringId=oldStringId;stringText=oldStringText;historySprites.clear();world.clear();
}
