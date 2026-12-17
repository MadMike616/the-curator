#pragma once
inline void SearchCases(const std::filesystem::path& package,const TownVendor::MarketDisplay::Catalog& display) {
    namespace S=TownVendor::MarketSearch;TownVendor::Scrap::Definitions definitions;std::string error;
    Check(TownVendor::Scrap::ReadDefinitions(package,definitions,error),"search loads current-mod item inheritance without changing the tables");
    const auto index=S::Build(package,definitions,display);
    const auto item=[](const char* code,const char* name="Test Item"){S::Candidate value;TownVendor::PackItemCode(code,value.code);value.quality=7;value.name=name;return value;};
    auto armor=item("utp","Enigma"),helmet=item("uap","Nightcap"),boots=item("hbt","Snowdrop"),sword=item("7cr","Blade"),pelt=item("dr1","Wolfhowl");
    const auto matches=[&](const S::Candidate& value,std::string_view text){return S::Matches(index,S::Parse(text),value);};
    Check(matches(armor,"armor")&&matches(armor,"armour")&&matches(armor,"torso")&&matches(armor,"chest"),"armor and chest aliases find torso items whose unique/runeword name does not mention armor");
    Check(!matches(helmet,"armor")&&!matches(boots,"armor"),"broad armo ancestry does not classify helmets or boots as torso armor");
    Check(matches(item("cm1","Ice Armor Charm"),"armor"),"name matches remain available outside the requested category");
    for(const auto& [code,query]:std::array<std::pair<const char*,const char*>,12>{{{"uap","helmet"},{"uap","head"},{"hbt","feet"},{"hgl","hands"},{"lbl","waist"},{"uit","shield"},{"rin","ring"},{"amu","neck"},{"7cr","sword"},{"sst","staves"},{"jew","jewel"},{"dr1","druid helmet"}}})
        Check(matches(item(code),query),"current-mod type inheritance supports the other item slots, weapon families and classes");
    Check(matches(armor,"archon plate"),"a named item can be found through its underlying base name");
    Check(matches(armor,"unique armor")&&!matches(armor,"rare armor"),"all typed words must match across quality, slot and name fields");
    sword.quality=3;sword.ethereal=true;sword.sockets=3;
    Check(matches(sword,"superior ethereal 3 sockets sword")&&matches(sword,"3os"),"conditions combine with exact socket counts and weapon type");
    sword.name="Blade 3";sword.sockets=5;Check(!matches(sword,"3 sockets")&&!matches(sword,"3os"),"a socket count cannot match an unrelated number in the item name or code");
    sword.sockets=0;Check(matches(sword,"0 sockets")&&!matches(sword,"socketed"),"unsocketed items are distinct from socketed ones");
    Check(matches(armor,"  ArMoR  ")&&matches(item("hbt","LÄDER"),"läder"),"search ignores leading spaces and uses Unicode case folding");
    armor.runeword=true;Check(matches(armor,"runeword torso")&&matches(armor,"utp"),"runeword state and native base code are searchable");
    Check(matches(pelt,"")&&!matches(pelt,"thisdoesnotexist"),"empty queries keep stock and unknown terms return no match");
    const auto categories=S::BuildCategories(package,definitions);
    const auto filter=[&](const char* code,S::Filter f,bool rw=false){const auto candidate=item(code);return S::MatchesFilter(categories,f,candidate.code,candidate.quality,rw);};
    for(const auto* code:{"utp","hbt","hgl","lbl","uit","rin","amu","7cr","dr1"})Check(!filter(code,S::Filter::Miscellaneous),"all equipment slots, including rings and amulets from misc.txt, are excluded from Miscellaneous");
    for(const auto* code:{"r01","jew","cm1","key","gpw","tbk"})Check(filter(code,S::Filter::Miscellaneous),"runes, jewels, charms, keys, gems and books without body slots are Miscellaneous");
    Check(filter("r01",S::Filter::Runes)&&!filter("gpw",S::Filter::Runes)&&!filter("jew",S::Filter::Runes),"Runes follows active rune type ancestry instead of gem names or Normal quality");
    Check(filter("utp",S::Filter::Runeword,true)&&!filter("utp",S::Filter::Runeword),"Runeword requires an actual completed recipe rather than base quality or gold text");
    Check(!filter("utp",S::Filter::Count),"invalid filter values cannot broaden results");

}
