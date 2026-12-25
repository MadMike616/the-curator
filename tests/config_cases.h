#pragma once
namespace ConfigTests {
inline void Run() {
    using namespace TownVendor;
    StockSettings result;std::string error;
    Check(ParseStockSettings("[town-vendor]\nenabled = true\n[iht]\nexclude = true\n",result,error),"legacy booleans and IHT metadata remain compatible");
    Check(ParseStockSettings("[town-vendor]\nalternate_gold_price=1",result,error)&&result.alternateGoldPrice==1,"optional alternate fixed gold price parses independently");
    Check(ParseStockSettings("[town-vendor]\nalternate_gold_price=0",result,error)&&!result.alternateGoldPrice,"zero preserves native gold pricing");
    for(const auto* price:{"-1","2000000001","1.5","true","'1'"})Check(!ParseStockSettings(std::string("[town-vendor]\nalternate_gold_price=")+price,result,error),"invalid fixed gold prices fail closed");
    Check(CategoryPage(0,3)==0&&CategoryPage(1,3)==1&&CategoryPage(2,3)==3&&CategoryPage(2,4)==2,"custom categories map to distinct native pages");
    std::uint32_t code{};
    Check(PackItemCode("d22",code)&&code==0x20323264,"item codes use native space padding");
    Check(!PackItemCode("abcde",code),"overlong item code is refused");
    const std::string prefix="[town-vendor]\ncategories = ['Runes/Gems', 'Gear', 'Misc']\n";
    Check(ParseStockSettings(prefix+"[[stock]]\ncode='abcd'\ncategory='Gear'\nquantity=3\nquality=7\n",result,error)
        &&result.entries.size()==1&&result.entries[0].category==1&&result.entries[0].quantity==3&&result.entries[0].quality==7,"arbitrary configured item, quantity, quality and named category");
    Check(ParseStockSettings(prefix+"[[alternate-stock]]\ncode='r01'\ncategory='Runes/Gems'\nquality=4\n",result,error)&&result.entries.empty()&&result.alternateEntries.size()==1&&result.Stock(1)[0].quality==4,"alternate stock parses independently without restoring fallback main items");
    Check(!ParseStockSettings(prefix+"[[alternate-stock]]\ncode='r01'\ncategory='Wrong'\n",result,error),"alternate entries receive the same category validation");
    for(const auto* fields:{"code='r01'\ncategory='Wrong'","code='r01'\ncategory='Runes/Gems'\nquantity=0",
        "code='r01'\ncategory='Runes/Gems'\nquantity=1.5","code='r01'\ncategory='Runes/Gems'\nquality=5",
        "code='r01'\ncategory='Runes/Gems'\nquantitiy=2","code='r01'\ncode='r02'\ncategory='Runes/Gems'"})
        Check(!ParseStockSettings(prefix+"[[stock]]\n"+fields+"\n",result,error),"invalid stock setting fails before changing live state");
    Check(!ParseStockSettings("[town-vendor]\ncategories=['X','X']",result,error),"duplicate category names are refused");
    Check(!ParseStockSettings("[town-vendor]\ncategories=['1','2','3','4','5']",result,error),"more than four native stock categories are refused");
    const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    auto read=[](const std::filesystem::path& path) {std::ifstream input(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(input),{});};
    Check(read(source/"config/madmike-town-vendor.toml").size()<1024,"metadata defaults do not duplicate recipe or Market definitions");
    Check(ParseStockSettings(RecipeFile::Read(source/"presets/base.curator"),result,error)&&result.entries.empty(),"default example has no shop items");
}
}
