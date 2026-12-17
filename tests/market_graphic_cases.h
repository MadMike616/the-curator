#pragma once
namespace GraphicTests {
using namespace D2RL;
struct NativeUnit {TownVendor::Head head{4,660,123};unsigned mode{};void* data{};};
inline NativeUnit unit;inline std::array<unsigned char,0x60> data;inline bool unavailable{};
inline Items::Result __cdecl Edit(const PluginContext* context,ItemHandle,Items::NativeItemEditCallback callback,void* token) noexcept {
    if(unavailable)return Items::Result::StaleHandle;callback(context,&unit,token);return Items::Result::Success;
}
inline void Run() {
    namespace R=TownVendor::MarketRuntime;namespace D=TownVendor::MarketDisplay;
    const auto previous=R::items;ItemService service{};service.editNativeItem=Edit;R::items=&service;unit.data=data.data();
    Items::ItemInfo item{};item.handle=1;item.runtimeId=123;item.classId=660;item.code=0x2077656au;
    for(unsigned char i=0;i<6;++i) {
        data[0x5e]=i;item.itemSeed=0;
        Check(D::Icon("ITEMS/misc/gem/perfect_diamond",item.code,R::Graphic(item))=="ITEMS/misc/gem/perfect_diamond"+std::to_string(i+1),"listing artwork comes from native inventory graphic, independently of saved seed");
    }
    data[0x5e]=6;Check(R::Graphic(item)==-1&&D::Icon("ITEMS/misc/gem/perfect_diamond",item.code,-1).empty(),"unrecognized native jewel graphic hides the icon without guessing");data[0x5e]=2;
    ++unit.head.id;Check(R::Graphic(item)==-1,"stale SDK identity cannot supply artwork");--unit.head.id;
    ++unit.head.classId;Check(R::Graphic(item)==-1,"other native item class cannot supply artwork");--unit.head.classId;
    unavailable=true;Check(R::Graphic(item)==-1,"native access failure does not advertise an invented color");unavailable=false;
    service.editNativeItem=nullptr;Check(R::Graphic(item)==-1,"missing native item service fails closed");
    Check(D::Icon("ITEMS/misc/gem/perfect_diamond",0x20777067u,-1)=="ITEMS/misc/gem/perfect_diamond"
        &&D::Icon("ITEMS/misc/gem/crafting_jewel",item.code,-1)=="ITEMS/misc/gem/crafting_jewel","real diamonds and dedicated custom artwork preserve their asset mappings");
    R::items=previous;
}
}
