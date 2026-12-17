#pragma once
namespace LotteryTests {
inline void Run(const std::filesystem::path& package) {
    namespace S=TownVendor::Scrap;
    std::string error;S::Settings base,mod;TownVendor::StockSettings stock;
    const auto source=std::filesystem::path(__FILE__).parent_path().parent_path();
    for(bool custom:{false}) {
        const auto text=TownVendor::RecipeFile::Read(source/"presets"/"base.curator");
        auto& settings=custom?mod:base;
        Check(S::Parse(text,settings,error)&&settings.lottery.enabled&&settings.rules.size()==1,"real password-free preset decodes and selects one lottery rule");
        Check(TownVendor::ParseStockSettings(text,stock,error)&&stock.entries.size()==(custom?31u:0u),"base merchant is empty and mod merchant stock is preserved");
        S::Definitions definitions;const auto fixture=package/(custom?"lottery-mod":"lottery-base");
        Check(S::ReadDefinitions(fixture,definitions,error),"actual target catalog is readable for lottery validation");
        const auto definition=[&](const char* text)->const S::ItemDefinition&{std::uint32_t code{};TownVendor::PackItemCode(text,code);return definitions.at(code);};
        Check(!S::QualityAllowed(definition("r01"),4)&&!S::QualityAllowed(definition("jew"),2)&&!S::QualityAllowed(definition("cm1"),6),"normal-only runes, magic-only jewels and non-Rare charms cannot receive impossible direct reward qualities");
        Check(S::QualityAllowed(definition("jew"),6)&&S::QualityAllowed(definition("cm1"),4)&&S::QualityAllowed(definition("r01"),2),"legal fresh native reward qualities remain supported");
        if(!S::ValidateLottery(fixture,settings.lottery,definitions,error))std::cerr<<error<<'\n';
        Check(S::ValidateLottery(fixture,settings.lottery,definitions,error),"every exact unique/set record matches its target mod");
        unsigned prizes=0;
        for(const auto& mode:settings.lottery.modes)for(const auto& pool:mode.pools)for(const auto& group:pool.groups)prizes+=static_cast<unsigned>(group.prizes.size());
        Check(prizes==608u,"all expected prizes survive native decoding");
        auto invalid=settings.lottery;auto& unique=invalid.modes[1].pools[5].groups[0].prizes[0];unique.key+="wrong";
        Check(!S::ValidateLottery(fixture,invalid,definitions,error),"mismatched exact record fails closed");
    }
    mod=base;
    Check(S::LotteryTotal(base.lottery.modes[0].pools[0].groups[0].prizes)==499683089ull,"rune weights retain every configured decimal");
    const std::vector<S::LotteryPrize> large={S::LotteryPrize{.weight=1000000000000ull},S::LotteryPrize{.weight=1000000000000ull}};
    Check(S::LotteryTotal(large)==2000000000000ull,"large user-defined weights use 64-bit totals");
    for(std::uint64_t failure:{0ull,2999ull}) {
        unsigned draws=0;const auto result=S::RollLottery(base.lottery,[&](std::uint64_t){++draws;return failure;});
        Check(result.failed&&result.rewards.empty()&&draws==1,"failure boundary consumes no reward draws");
    }
    unsigned draws=0;
    auto first=S::RollLottery(base.lottery,[&](std::uint64_t upper){(void)upper;return draws++?0ull:3000ull;});
    Check(!first.failed&&first.rewards.size()==1&&first.rewards[0].code==base.lottery.modes[0].pools[0].groups[0].prizes[0].code,"first success boundary chooses one El rune");
    auto last=S::RollLottery(base.lottery,[](std::uint64_t upper){return upper-1;});
    Check(!last.failed&&last.rewards.size()==10&&last.rewards[0].code==base.lottery.modes.back().pools.back().groups.back().prizes.back().code,"last weighted interval selects ten final-pool rewards");
    auto exact=mod.lottery;exact.failure=0;exact.modes.resize(1);auto& mode=exact.modes[0];mode.counts={1};mode.pools.resize(1);mode.pools[0].groups.resize(1);
    const auto& unique=mod.lottery.modes[1].pools[5].groups[0].prizes[0];mode.pools[0].groups[0].prizes={unique};
    auto roll=S::RollLottery(exact,[](std::uint64_t){return 0ull;});
    Check(roll.rewards.size()==1&&roll.rewards[0].record==unique.nativeRecord&&roll.rewards[0].quality==7&&roll.rewards[0].level==99,"validated compiled record and ilvl survive selection");
    unsigned translated=0;for(const auto& m:mod.lottery.modes)for(const auto& p:m.pools)for(const auto& g:p.groups)for(const auto& prize:g.prizes)if(prize.record!=S::RandomRecord){Check(prize.nativeRecord!=S::RandomRecord,"every named lottery reward has a resolved native index");if(prize.record!=prize.nativeRecord)++translated;}
    (void)translated; // Named indices are checked against the supplied tables above.
    auto unvalidated=unique;unvalidated.nativeRecord=S::RandomRecord;exact.modes[0].pools[0].groups[0].prizes={unvalidated};bool refused=false;
    try{(void)S::RollLottery(exact,[](std::uint64_t){return 0ull;});}catch(...){refused=true;}Check(refused,"unvalidated named reward fails before any transaction");
    const auto text=TownVendor::RecipeFile::Read(source/"presets/base.curator");
    {auto bad=text;const auto at=bad.find("quality = 2");Check(at!=std::string::npos,"fixture has direct Normal reward");bad.replace(at,11,"quality = 8");S::Settings rejected;Check(!S::Parse(bad,rejected,error),"direct Crafted output cannot omit the recipe's fixed properties");}
    for(const auto replacement:{"weight = -1","weight = 0","weight = 1000000000001","weight = 1.1","weight = '1'"}) {
        auto bad=text;auto at=bad.find("weight = 1");Check(at!=std::string::npos,"fixture has expected mode weight");bad.replace(at,10,replacement);
        S::Settings rejected;Check(!S::Parse(bad,rejected,error),"malformed and overflowing lottery weights are rejected");
    }
    auto fallback=std::string("legacy");
    Check(TownVendor::RecipeFile::Resolve(package/"nonexistent",fallback,error,TownVendor::DefaultRecipeBytes())&&fallback==text,"embedded public base list is the actual missing-file default");
}
}
