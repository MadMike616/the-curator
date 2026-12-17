#pragma once
namespace RecipeFileTests {
inline void Run(const std::filesystem::path& package) {
    const auto directory=package/"recipe-fixtures";
    for(const auto* name:{"public.curator","protected.curator"}) {
        const auto text=TownVendor::RecipeFile::Read(directory/name);TownVendor::StockSettings stock;TownVendor::Scrap::Settings scrap;std::string error;
        Check(TownVendor::ParseStockSettings(text,stock,error)&&stock.entries.size()==31,"native reader decodes Python public/encrypted files with complete stock");
        Check(TownVendor::Scrap::Parse(text,scrap,error)&&scrap.rules.size()==7,"native reader uses the exact seven exported rules");
    }
    for(const auto* name:{"corrupt-public.curator","corrupt-protected.curator","locked.curator","truncated.curator"}) {
        bool refused=false;try {TownVendor::RecipeFile::Read(directory/name);}catch(const std::exception&){refused=true;}
        Check(refused,"corrupt, unauthenticated, locked and truncated recipe files fail closed in native code");
    }
    std::string text="fallback",error;
    Check(TownVendor::RecipeFile::Resolve(directory/"absent-mod",text,error)&&text=="fallback","absent recipe file keeps legacy TOML fallback");
    Check(TownVendor::RecipeFile::Resolve(directory/"valid-mod",text,error)&&text!="fallback","exact config/scrap list/recipes.curator file overrides legacy settings");
    text="fallback";Check(!TownVendor::RecipeFile::Resolve(directory/"bad-mod",text,error)&&text=="fallback"&&!error.empty(),"a present damaged active file fails closed instead of silently selecting fallback recipes");
}
}
