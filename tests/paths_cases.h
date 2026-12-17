#pragma once
namespace PathTests {
inline void Run(const std::filesystem::path& package) {
    using namespace TownVendor;
    const auto root=package/("loader-paths-"+std::to_string(GetCurrentProcessId()))/"Demo";
    const auto support=root/"d2rloader",data=support/"config/custom-town-merchant-salvager",archive=root/"Demo.mpq";
    std::filesystem::create_directories(data);std::filesystem::create_directories(archive);
    const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    std::filesystem::copy_file(source/"presets/base.curator",data/"shop-and-salvage.curator",std::filesystem::copy_options::overwrite_existing);
    auto runtime=*owner;const auto archiveString=archive.wstring(),supportString=support.wstring(),configString=(support/"config/madmike-town-vendor.toml").wstring();
    runtime.modDirectory=archiveString.c_str();runtime.modSupportDirectory=supportString.c_str();runtime.pluginConfigPath=configString.c_str();
    Check(SupportDirectory(&runtime)==support&&DataDirectory(&runtime)==data,"official support directory stays distinct from the loose game-data archive");
    StockSettings stock;Scrap::Settings salvage;std::string effective,error;
    Check(ReadSettings(&runtime,stock,error,&effective)&&!stock.hasShop&&stock.hasMarket&&stock.entries.empty(),"real loader context reads the configured file outside the game-data archive");
    Scrap::Definitions definitions;
    Check(Scrap::Parse(effective,salvage,error)&&Scrap::ReadDefinitions(package/"lottery-base",definitions,error)&&Scrap::ValidateLottery(package/"lottery-base",salvage.lottery,definitions,error),"the same active mod lottery initializes Salvage instead of selecting the incompatible bundled base lottery");
    runtime.modSupportDirectory=nullptr;Check(SupportDirectory(&runtime)==support,"the actual plugin config path resolves older support contexts");
    runtime.pluginConfigPath=nullptr;Check(SupportDirectory(&runtime)==support,"archive-directory fallback removes the .mpq component before resolving support data");
    for(unsigned mask=0;mask<8;++mask) {
        const auto text=std::string("[features]\nshop = ")+(mask&1?"true":"false")+"\nsalvage = "+(mask&2?"true":"false")+"\nmarket = "+(mask&4?"true":"false")+"\n";
        Check(ParseStockSettings(text,stock,error)&&stock.hasShop==((mask&1)!=0)&&stock.hasSalvage==((mask&2)!=0)&&stock.hasMarket==((mask&4)!=0),"native settings recognize every independent Shop/Salvage/Market combination");
        if(!(mask&1))Check(stock.entries.empty(),"omitting Shop never introduces fallback stock");
    }
}
}
