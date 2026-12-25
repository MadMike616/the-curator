#pragma once
namespace TransmogMenuTests {
using namespace D2RL;
using Result=PluginCommunication::Result;
std::uint64_t session=17,opened{};
unsigned acquired{},released{},canceled{};
bool present=true,accepted=true;
Result acquireResult=Result::Success;
std::uint64_t __cdecl Available() noexcept {return session;}
bool __cdecl Request(std::uint64_t expected) noexcept {
    Check(canceled==1,"native conversation closes before requesting the Transmog panel");
    opened=expected;return accepted;
}
bool __fastcall Cancel() noexcept {++canceled;return true;}
TransmogService::Panel panel{Available,Request};
Result __cdecl Acquire(const PluginContext*,const PluginCommunication::AcquireServiceRequest* request,PluginCommunication::AcquiredService* out) noexcept {
    Check(std::string_view(request->providerPluginId)=="transmog"&&std::string_view(request->name)=="panel"
        &&request->minimumVersion==1&&request->minimumTableSize==sizeof(panel),"optional service uses an explicit provider, version and minimum table size");
    if(acquireResult!=Result::Success)return acquireResult;
    ++acquired;out->handle=99;out->table=&panel;out->serviceVersion=1;out->tableSize=sizeof(panel);return Result::Success;
}
Result __cdecl Release(const PluginContext*,PluginCommunication::ServiceHandle handle) noexcept {
    Check(handle==99,"Transmog releases only its acquired service handle");++released;return Result::Success;
}
PluginCommunicationService service{.serviceSize=PluginCommunicationServiceSize,.serviceVersion=PluginCommunicationService::AbiVersion,
    .acquireService=Acquire,.releaseService=Release};
ServiceQueryResult __cdecl Query(const PluginContext*,ServiceId id,unsigned version,const void** out) noexcept {
    *out=nullptr;if(!present||id!=ServiceId::PluginCommunication||version!=PluginCommunicationService::AbiVersion)return ServiceQueryResult::Unavailable;
    *out=&service;return ServiceQueryResult::Success;
}
void Run() {
    using namespace TownVendor;
    const auto* previousOwner=owner;auto api=*owner->GetApi();api.queryService=Query;auto context=*owner;context.api=&api;owner=&context;
    const auto previousCancel=cancelAction;cancelAction=Cancel;
    auto menu=[&](){cancelAction=previousCancel;labels.clear();actions.clear();*At<void**>(0x2a487b0)=nullptr;
        *At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=merchant.id;BuildMenu(2);queued(owner,nullptr);cancelAction=Cancel;};
    for(unsigned mask=0;mask<16;++mask){stockSettings.hasShop=(mask&1)!=0;ScrapRuntime::ready=(mask&2)!=0;MarketRuntime::ready=(mask&4)!=0;session=mask&8?17:0;
        menu();std::vector<std::string> expected{"Test Merchant"};if(mask&1)expected.push_back("trade");if(mask&2)expected.push_back("Salvage");
        if(mask&4)expected.push_back("Market");if(mask&8)expected.push_back("Transmog");expected.push_back("cancel");
        Check(labels==expected,"Transmog is independently optional alongside all Curator service combinations");}
    session=17;menu();Check(actions[actions.size()-2]==TransmogMenu::Open,"Transmog row uses its own callback");
    opened=canceled=0;TransmogMenu::Open();Check(opened==17&&canceled==1,"Transmog receives the offered gameplay session");
    TransmogMenu::Open();Check(canceled==1,"the same native action cannot submit an offer twice");
    menu();opened=canceled=0;session=18;TransmogMenu::Open();Check(!opened&&!canceled,"a changed Transmog session rejects a stale dialog action");
    menu();generation.fetch_add(1);TransmogMenu::Open();Check(!opened&&!canceled,"a new Curator game generation rejects a stale dialog action");
    menu();*At<unsigned*>(0x2a4875c)=gheed.id;TransmogMenu::Open();Check(!opened&&!canceled,"another NPC cannot invoke the offered Transmog action");
    menu();*At<unsigned*>(0x2a48760)=0;TransmogMenu::Open();Check(!opened&&!canceled,"a closed conversation cannot invoke Transmog");
    menu();single=false;TransmogMenu::Open();Check(!opened&&!canceled,"unsupported play cannot invoke Transmog");single=true;
    present=false;menu();Check(std::find(labels.begin(),labels.end(),"Transmog")==labels.end(),"missing communication service leaves the ordinary menu usable");present=true;
    service.serviceSize=8;menu();Check(std::find(labels.begin(),labels.end(),"Transmog")==labels.end(),"truncated communication service hides the row");service.serviceSize=PluginCommunicationServiceSize;
    for(auto result:{Result::NotFound,Result::OwnerInactive,Result::UnsupportedVersion,Result::TableTooSmall}){acquireResult=result;menu();
        Check(std::find(labels.begin(),labels.end(),"Transmog")==labels.end(),"missing, inactive and incompatible providers are optional");}acquireResult=Result::Success;
    panel.requestOpen=nullptr;menu();Check(std::find(labels.begin(),labels.end(),"Transmog")==labels.end(),"an incomplete provider table cannot add a broken row");panel.requestOpen=Request;
    session=0;menu();Check(std::find(labels.begin(),labels.end(),"Transmog")==labels.end(),"disabled or unavailable Transmog does not appear");
    session=17;menu();accepted=false;opened=canceled=0;const auto before=warnings;TransmogMenu::Open();
    Check(canceled==1&&warnings==before+1,"queue failure gives one actionable warning");accepted=true;
    Check(acquired==released,"every optional service acquisition is released after use");
    owner=previousOwner;cancelAction=previousCancel;labels.clear();actions.clear();TransmogMenu::offered={};
    *At<void**>(0x2a487b0)=nullptr;*At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a4875c)=merchant.id;
}
}
