// Copyright (c) 2026 MadMike. MIT. Recipe precedence and exact native identities.
#include "../src/scrap_rules.h"
#include <iostream>
#include <cstdlib>
namespace S=TownVendor::Scrap;
namespace fs=std::filesystem;
unsigned checks{};
void Check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
std::uint32_t Code(const char* name){std::uint32_t code{};if(!TownVendor::PackItemCode(name,code))throw std::runtime_error("test code");return code;}
int main(){try{
    const auto parent=fs::absolute(fs::current_path()/"salvage-fixtures");const auto root=parent/"recipe-identities";fs::create_directories(root/"data/global/excel");
    {std::ofstream f(root/"data/global/excel/uniqueitems.txt");f<<"*ID\tindex\tcode\tspawnable\tdisabled\n400\tSpecific Cap\tcap\t1\t0\n\t\t\t\t\n12\tOther Cap\tcap\t1\t0\n401\tSpecific Cap\tcap\t1\t0\n";}
    {std::ofstream f(root/"data/global/excel/setitems.txt");f<<"*ID\tindex\titem\tspawnable\tdisabled\n88\tSet Cap\tcap\t1\t0\n";}
    const std::string text=R"([scrap]
enabled=true
[[scrap.rules]]
id='Specific unique'
uniques=['Specific Cap']
qualities=[7]
[[scrap.rules.outputs]]
code='r02'
[[scrap.rules]]
id='Other uniques'
qualities=[7]
failure_chance_percent=30.25
output_mode='grouped'
[scrap.rules.rewards]
enabled=true
failure_chance_percent=0
[[scrap.rules.rewards.modes]]
id='Rewards'
weight=1
count_weights=[1]
[[scrap.rules.rewards.modes.pools]]
id='Runes'
weight=1
[[scrap.rules.rewards.modes.pools.groups]]
id='Low runes'
weight=1
[[scrap.rules.rewards.modes.pools.groups.prizes]]
code='r01'
name='El Rune'
weight=1000000000000
[[scrap.rules]]
id='Sets'
qualities=[5]
sets=['Set Cap']
[[scrap.rules.outputs]]
code='cap'
quality=7
record_id=400
record_key='Specific Cap'
[[scrap.rules]]
id='Other armor'
types=['armo']
[[scrap.rules.outputs]]
code='r01'
)";
    S::Settings settings;std::string error;S::Definitions definitions;
    definitions[Code("cap")].types={"armo","helm"};definitions[Code("cap")].equipment=true;
    definitions[Code("r01")].normalOnly=true;definitions[Code("r02")].normalOnly=true;
    Check(S::Parse(text,settings,error)&&settings.rules.size()==4,"one ordered list accepts direct and grouped recipes");
    Check(S::ValidateRecipes(root,settings,definitions,error),"named inputs and rewards resolve against actual table keys");
    const auto match=[&](unsigned quality,unsigned record){return S::Match(settings,definitions,Code("cap"),quality,record);};
    Check(match(7,0)&&match(7,0)->id=="Specific unique","exact unique selects the first recipe");
    Check(match(7,2)&&match(7,2)->id=="Other uniques","different unique on the same base falls through to general unique recipe");
    Check(match(7,3)&&match(7,3)->id=="Specific unique","a named selection without a variant includes its same-name variants");
    settings.rules[0].uniqueRecords={400};Check(S::ValidateRecipes(root,settings,definitions,error),"exact named variant binding validates");
    Check(match(7,3)&&match(7,3)->id=="Other uniques","an unselected same-name variant falls through to the general recipe");
    Check(match(5,0)&&match(5,0)->id=="Sets","exact set identity selects its recipe");
    Check(match(2,0)&&match(2,0)->id=="Other armor","normal armor falls through to its general category");
    settings.rules[0].enabled=false;Check(match(7,0)->id=="Other uniques","disabled specific recipe does not intercept its category");settings.rules[0].enabled=true;
    std::swap(settings.rules[0],settings.rules[1]);Check(match(7,0)->id=="Other uniques","moving general recipe above specific recipe changes precedence");std::swap(settings.rules[0],settings.rules[1]);
    bool large=false;const auto result=S::RollRecipe(settings.rules[1],[&](std::uint64_t upper){large|=upper>0xffffffffull;return upper-1;});
    Check(!result.failed&&result.rewards.size()==1&&result.rewards[0].code==Code("r01")&&large,"grouped recipe retains 64-bit weights without truncation");
    const auto failure=S::RollRecipe(settings.rules[1],[](std::uint64_t){return 3024ull;});Check(failure.failed&&failure.rewards.empty(),"recipe failure chance evaluated before grouped rewards");
    auto reward=S::RollRecipe(settings.rules[2],[](std::uint64_t){return 0ull;});Check(reward.rewards.size()==1&&reward.rewards[0].record==0,"comment record ID translates to compiled native reward ID");
    settings.rules[0].uniques={"missing unique"};Check(!S::ValidateRecipes(root,settings,definitions,error),"unknown exact input fails before activating Salvage");
    settings.rules[0].uniques={"Specific Cap"};settings.rules[2].outputs[0].key="Other Cap";Check(!S::ValidateRecipes(root,settings,definitions,error),"mismatched named reward cannot create a different item");
    definitions[Code("cap")].quest=true;Check(!match(7,0),"quest protection applies before exact or general recipes");
    const auto relative=fs::weakly_canonical(root).lexically_relative(fs::weakly_canonical(parent));Check(!relative.empty()&&!relative.has_root_path()&&*relative.begin()!="..","fixture deletion stays inside its parent");fs::remove_all(root);
    std::cout<<checks<<" ordered salvage identity/reward checks passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
