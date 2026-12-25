#pragma once
namespace StockSwitchTests {
inline unsigned sends{},clears{};
inline void __fastcall Send(unsigned char command,unsigned mode,unsigned id) noexcept {Check(command==0x38&&mode==1&&id==merchant.id,"stock switch uses the ordinary NPC interaction request");++sends;}
inline void __fastcall Clear(void*,void* value,void* npc) noexcept {Check(value==record.data()&&npc==&merchant,"only the independent Curator stock record is cleared");++clears;}
inline void Run(void* game) {
    using namespace TownVendor;
    const auto wasActive=gameActive.load();gameActive=true;const auto settings=stockSettings;const auto session=originalSession.load();const auto oldSend=sendShopCommand;const auto oldClear=clearStock;
    stockSettings.alternateEntries=stockSettings.entries;sendShopCommand=Send;clearStock=Clear;originalSession=StockSession;StockSwitch::Reset();
    *At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=merchant.id;*At<unsigned*>(0x2a486a4)=2;
    const std::uint16_t identity=static_cast<std::uint16_t>(merchant.classId);std::memcpy(record.data(),&identity,2);
    D2RL::SharedEvents::UiMessageEvent event{};event.structSize=D2RL::SharedEvents::UiMessageEventSize;event.target="PanelManager";event.command="OpenPanel";event.text="MadMikeTownVendorSwitchStock";
    Check(StockSwitch::Message(owner,&event,nullptr)==D2RL::SharedEvents::UiMessageAction::Consume&&sends==1&&StockSwitch::pending&&activeProfile==0&&clears==0,"button queues a switch without replacing native stock on the UI thread");
    StockSwitch::Message(owner,&event,nullptr);Check(sends==1,"pending stock requests cannot be duplicated by repeated clicks");
    StockSwitch::Session(game,&gheed,&player,2);Check(clears==0&&StockSwitch::pending,"another vendor session cannot consume the Curator request");
    StockSwitch::Session(game,&merchant,&player,2);Check(clears==1&&activeProfile==1&&!StockSwitch::pending,"authoritative Curator session selects the alternate inventory exactly once");
    StockSwitch::Message(owner,&event,nullptr);StockSwitch::Session(game,&merchant,&player,2);Check(clears==2&&activeProfile==0,"second switch returns to main stock");
    StockSwitch::Message(owner,&event,nullptr);const std::uint16_t wrong=147;std::memcpy(record.data(),&wrong,2);StockSwitch::Session(game,&merchant,&player,2);
    Check(clears==2&&activeProfile==0&&!StockSwitch::pending,"a foreign stock record refuses the switch without removing or changing inventory");std::memcpy(record.data(),&identity,2);
    *At<unsigned*>(0x2a4875c)=gheed.id;StockSwitch::Message(owner,&event,nullptr);Check(sends==3,"other merchants cannot trigger stock switching");
    *At<unsigned*>(0x2a4875c)=merchant.id;stockSettings.alternateEntries.clear();StockSwitch::Message(owner,&event,nullptr);Check(sends==3,"single-inventory shops cannot trigger the switch");
    const auto price=StockSwitch::originalPrice.load();const auto wasInstalled=installed.load();const auto wasSingle=single;installed=true;single=true;stockSettings.enabled=stockSettings.hasShop=true;
    stockSettings.alternateEntries=settings.entries;stockSettings.alternateGoldPrice=1;activeProfile=1;StockSwitch::originalPrice=NativePrice;Head item{4,123,456};priceCalls=0;
    Check(StockSwitch::Price(&player,&item,0,nullptr,static_cast<int>(merchant.classId),0)==1&&priceCalls==1,"alternate Curator buy quotes and authoritative debits share one fixed price and one native delegation");
    for(const auto kind:{1,2,3})Check(StockSwitch::Price(&player,&item,0,nullptr,static_cast<int>(merchant.classId),kind)==99328,"selling, gambling and repair prices remain native");
    Check(StockSwitch::Price(&player,&item,0,nullptr,static_cast<int>(gheed.classId),0)==99328,"other merchants keep native buy prices");
    activeProfile=0;Check(StockSwitch::Price(&player,&item,0,nullptr,static_cast<int>(merchant.classId),0)==99328,"main Curator inventory keeps native prices");activeProfile=1;
    single=false;Check(StockSwitch::Price(&player,&item,0,nullptr,static_cast<int>(merchant.classId),0)==99328,"online mode delegates native pricing");single=true;
    Check(StockSwitch::Price(nullptr,&item,0,nullptr,static_cast<int>(merchant.classId),0)==99328&&StockSwitch::Price(&merchant,&item,0,nullptr,static_cast<int>(merchant.classId),0)==99328,"missing or non-player buyers cannot gain fixed pricing");
    Check(StockSwitch::Price(&player,nullptr,0,nullptr,static_cast<int>(merchant.classId),0)==99328&&StockSwitch::Price(&player,&player,0,nullptr,static_cast<int>(merchant.classId),0)==99328,"only valid item quotes qualify");
    Check(StockSwitch::Price(&player,&item,3,nullptr,static_cast<int>(merchant.classId),0)==99328,"unsupported difficulty delegates");
    stockSettings.alternateGoldPrice=0;Check(StockSwitch::Price(&player,&item,0,nullptr,static_cast<int>(merchant.classId),0)==99328,"an absent or zero override preserves normal pricing");
    StockSwitch::originalPrice=price;installed=wasInstalled;single=wasSingle;
    event.target="VendorPanelMessage";event.command="RefreshTradeStock";event.text=nullptr;*At<unsigned*>(0x2a4875c)=merchant.id;
    Check(StockSwitch::Message(owner,&event,nullptr)==D2RL::SharedEvents::UiMessageAction::Consume,"Curator refuses an underlying loader trade-refresh message");
    event.command="RefreshAll";Check(StockSwitch::Message(owner,&event,nullptr)==D2RL::SharedEvents::UiMessageAction::Consume,"Curator refuses the underlying native refresh message");
    *At<unsigned*>(0x2a4875c)=gheed.id;Check(StockSwitch::Message(owner,&event,nullptr)==D2RL::SharedEvents::UiMessageAction::Continue,"another merchant's refresh message remains native");
    *At<unsigned*>(0x2a4875c)=merchant.id;
    StockSwitch::Reset();gameActive=wasActive;stockSettings=settings;originalSession=session;sendShopCommand=oldSend;clearStock=oldClear;
}
}
