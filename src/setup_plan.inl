// Copyright (c) 2026 MadMike. MIT. Included only by setup.cpp.
constexpr std::array<const char*,5> Npcs{"madmike_test_merchant","madmike_test_merchant_act2","madmike_test_merchant_act3","madmike_test_merchant_act4","madmike_test_merchant_act5"};
constexpr auto NameKey="MadMikeTestMerchantName";
constexpr auto Model="madmike_curator";
constexpr std::array<const char*,13> Languages{"enUS","zhTW","deDE","esES","frFR","itIT","koKR","plPL","esMX","jaJP","ptBR","ruRU","zhCN"};
struct Location {fs::path root,package;};
bool Same(const fs::path& a,const fs::path& b){return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;}
Location Locate(const D2RL::PluginContext& context) {
    auto support=SupportDirectory(&context);
    if(support.empty()||!support.is_absolute()||support.filename()!=L"d2rloader")Fail("cannot locate this mod's support folder");
    const auto candidate=support.parent_path();const auto attributes=Attributes(candidate);
    if(attributes==Missing||!(attributes&FILE_ATTRIBUTE_DIRECTORY)||(attributes&FILE_ATTRIBUTE_REPARSE_POINT))Fail("the mod root must be a real loose-file directory");
    const auto root=fs::canonical(candidate);if(!context.activeMod)Fail("an active mod is required");
    const fs::path name(std::u8string_view(reinterpret_cast<const char8_t*>(context.activeMod)));
    if(name.empty()||name.has_root_path()||name.has_parent_path()||name==L"."||name==L".."||name.native().find_first_of(L"<>:\"/\\|?*")!=std::wstring::npos)Fail("invalid active mod name");
    fs::path package=name.native()+L".mpq";
    if(const auto found=Checked(root,package);found!=Missing){if(!(found&FILE_ATTRIBUTE_DIRECTORY))Fail("packed MPQ mods need a loose .mpq folder for setup");}
    else {package.clear();const auto data=Checked(root,L"data");if(data==Missing||!(data&FILE_ATTRIBUTE_DIRECTORY))Fail("the active mod has no loose data folder");}
    if(!context.pluginConfigPath||!Same(fs::path(context.pluginConfigPath).lexically_normal(),(root/ConfigFile).lexically_normal()))Fail("configuration is outside this mod's support folder");
    return {root,package};
}
std::string Source(const Location& location,const fs::path& relative) {
    if(const auto value=Read(location.root,location.package/relative))return *value;
    for(const auto& path:{fs::path(BaseFiles)/relative,fs::path(BaseFiles)/relative.lexically_relative(L"data")}){
        if(const auto value=Read(location.root,path))return *value;
    }
    Fail("missing "+relative.generic_string()+"; extract the required originals with Ladik's Casc Viewer into this mod's d2rloader/plugins/basefiles-and-backups/basefiles/data folder, then restart D2RLoader");
}
std::string TableSource(const Location& location,const fs::path& relative) {
    if(const auto value=Read(location.root,location.package/relative))return *value;
    auto compiled=relative;compiled.replace_extension(L".bin");
    if(Read(location.root,location.package/compiled))Fail("a compiled-only mod table needs its matching TXT source before setup: "+relative.generic_string());
    return Source(location,relative);
}
struct Edit {fs::path root,relative;std::optional<std::string> before,after;};
void Add(std::vector<Edit>& edits,const fs::path& root,const fs::path& relative,std::optional<std::string> after) {
    auto before=Read(root,relative);if(before!=after)edits.push_back({root,relative,std::move(before),std::move(after)});
}
bool Complete(const fs::path& root) {
    const auto bytes=Read(root,TokenFile);if(!bytes)return false;
    const auto token=toml::parse(*bytes);const auto version=token["install"]["data_version"];
    if(!version)return false;
    if(!version.is_integer()||version.value<std::int64_t>()!=1)Fail("unsupported installation token; retain it and check the matching Curator version");
    return true;
}
std::string AppendObject(std::string original,const Json& additions,char closer) {
    if(additions.empty())return original;
    const auto clean=CleanJson(original,false);const auto close=clean.find_last_not_of(" \t\r\n");
    if(close==std::string::npos||clean[close]!=closer)Fail("invalid JSON terminator");
    const auto previous=clean.find_last_not_of(" \t\r\n",close-1);if(previous==std::string::npos)Fail("invalid JSON container");
    const bool comma=clean[previous]==',';const bool empty=clean[previous]==(closer==']'?'[':'{');
    auto body=additions.dump(2,' ',false);body=body.substr(1,body.size()-2);
    original.insert(close,"\n"+body+(comma?",":"")+"\n");if(!empty&&!comma)original.insert(previous+1,",");
    return original;
}
std::string ReplaceEntry(std::string original,const Json& old,const Json& updated) {
    const auto clean=CleanJson(original,false);unsigned depth{};bool quoted{};std::size_t start{};
    for(std::size_t i=0;i<clean.size();++i){
        if(quoted){if(clean[i]=='\\')++i;else if(clean[i]=='"')quoted=false;continue;}
        if(clean[i]=='"'){quoted=true;continue;}
        if(clean[i]=='{'&&depth++==0)start=i;
        if(clean[i]=='}'&&--depth==0&&ParseJson(std::string_view(original).substr(start,i-start+1))==old){original.replace(start,i-start+1,updated.dump(2,' ',false));return original;}
    }
    Fail("cannot locate the owned localization entry");
}
std::string MonStats(const std::string& raw) {
    const Table table(raw,"Id");const auto* donor=table.Find("gheed");const auto* appearance=table.Find("darkwanderer");
    if(!donor||!appearance||appearance->at("Code").empty())Fail("missing merchant or Dark Wanderer donor row");
    auto output=raw;unsigned count{};for(const auto& row:table.rows)if(!row.at("Id").empty()&&row.at("Id")!="Expansion")++count;
    for(const auto* key:Npcs){
        if(const auto* existing=table.Find(key)){
            for(const auto& [column,value]:Row{{"BaseId",key},{"NameStr",NameKey},{"MonStatsEx",Model},{"AI","Npc"},{"npc","1"},{"interact","1"},{"inventory","1"},{"inTown","1"}})
                if(existing->at(column)!=value)Fail("existing Curator NPC identity was customized or collides");
            continue;
        }
        if(count>=32767)Fail("no supported appended NPC class remains");
        auto row=*donor;const Row owned{{"Id",key},{"*hcIdx",std::to_string(count++)},{"BaseId",key},{"NextInClass",""},{"NameStr",NameKey},{"MonStatsEx",Model},
            {"Code",appearance->at("Code")},{"AI","Npc"},{"npc","1"},{"interact","1"},{"inventory","1"},{"inTown","1"},{"enabled","1"},{"killable","0"},{"Rarity","0"},{"minion1",""},{"minion2",""},{"PartyMin",""},{"PartyMax",""}};
        for(const auto& [column,value]:owned)row[column]=value;
        output=table.Add(output,row);
    }
    return output;
}
std::string MonStats2(const std::string& raw) {
    const Table table(raw,"Id");const auto* donor=table.Find("darkwanderer");const auto* merchant=table.Find("gheed");
    if(!donor||!merchant)Fail("missing Curator graphics donors");
    auto row=*donor;row["Id"]=Model;unsigned count{};for(const auto& r:table.rows)if(!r.at("Id").empty()&&r.at("Id")!="Expansion")++count;
    row["*hcIdx"]=std::to_string(count);const std::set<std::string> fields{"Height","SizeX","SizeY","MeleeRng","restore","isSel","alSel","soft","inert","compositeDeath",
        "mDT","mNU","mWL","mGH","mA1","mA2","mBL","mSC","mS1","mS2","mS3","mS4","mDD","mKB","mSQ","mRN"};
    for(const auto& key:fields)if(merchant->contains(key))row[key]=merchant->at(key);
    if(row.contains("*Creator"))row["*Creator"]="MadMike";
    if(const auto* existing=table.Find(Model)){
        row["*hcIdx"]=existing->at("*hcIdx");if(*existing!=row)Fail("existing Curator graphics row was customized");return raw;
    }
    return table.Add(raw,row);
}
std::uint32_t U32(const std::string& raw,std::size_t offset){if(offset>raw.size()||raw.size()-offset<4)Fail("truncated town preset");std::uint32_t value{};std::memcpy(&value,raw.data()+offset,4);return value;}
using Object=std::array<std::uint32_t,5>;
struct Town {std::size_t offset{};std::vector<Object> objects;unsigned width{},height{},act{};};
Town ReadTown(const std::string& raw) {
    if(U32(raw,0)!=18||U32(raw,16)!=0)Fail("only reviewed version-18, tag-free town presets are supported");
    Town town;town.width=U32(raw,4);town.height=U32(raw,8);town.act=U32(raw,12);
    if(town.width>4096||town.height>4096)Fail("invalid town dimensions");
    const auto files=U32(raw,20);if(files>4096)Fail("invalid town dependency count");std::size_t offset=24;
    for(unsigned i=0;i<files;++i){const auto end=raw.find('\0',offset);if(end==std::string::npos)Fail("truncated town dependency");offset=end+1;}
    const auto walls=U32(raw,offset),floors=U32(raw,offset+4);if(walls>16||floors>16)Fail("unsupported town layers");
    const auto cells=static_cast<std::uint64_t>(town.width+1)*(town.height+1)*4*(2*walls+floors+1);
    if(cells>raw.size()||offset+8+cells>raw.size())Fail("truncated town tile layers");
    town.offset=offset+8+static_cast<std::size_t>(cells);const auto count=U32(raw,town.offset);
    if(static_cast<std::uint64_t>(count)*20>raw.size()-town.offset-4)Fail("truncated town object table");
    for(unsigned i=0;i<count;++i){Object object{};std::memcpy(object.data(),raw.data()+town.offset+4+i*20,20);
        if((object[0]!=1&&object[0]!=2)||object[2]>5*(town.width+1)||object[3]>5*(town.height+1))Fail("invalid town object");town.objects.push_back(object);}
    return town;
}
struct Placement {unsigned act;const char* file;const char* marker;int dx,dy;};
constexpr std::array<Placement,9> Placements{{
    {1,"act1/town/townn1.ds1","navi",8,0},{1,"act1/town/towne1.ds1","navi",8,0},{1,"act1/town/towns1.ds1","navi",8,0},{1,"act1/town/townw1.ds1","navi",8,0},
    {2,"act2/town/lutn.ds1","tyrael1",0,8},{2,"act2/town/lutw.ds1","tyrael1",0,8},{3,"act3/docktown/docktown3.ds1","mephistospirit",0,-8},
    {4,"act4/fort/fortress.ds1","malachai",8,0},{5,"expansion/town/townwest.ds1","tyrael3",8,0}}};
std::string PlaceTown(const std::string& raw,const Placement& placement,const Table& monsters,const Table& objects) {
    auto town=ReadTown(raw);if(town.act!=placement.act-1)Fail("town act does not match its preset");
    unsigned preset{},matches{},index{};for(const auto& row:monsters.rows)if(row.at("Act")==std::to_string(placement.act)){
        if(row.at("Place")==placement.marker){preset=index;++matches;}++index;}
    if(matches!=1)Fail("ambiguous town marker definition");
    std::set<unsigned> banks;for(const auto& row:objects.rows)if(row.at("Act")==std::to_string(placement.act)&&row.at("ObjectClass")=="Bank")banks.insert(static_cast<unsigned>(Number(row.at("Index"))));
    const Object* stash{};for(const auto& object:town.objects)if(object[0]==2&&banks.contains(object[1])){if(stash)Fail("ambiguous town stash");stash=&object;}
    if(!stash)Fail("town stash is missing");const auto x=static_cast<std::int64_t>((*stash)[2])+placement.dx,y=static_cast<std::int64_t>((*stash)[3])+placement.dy;
    if(x<0||y<0||x>5*(town.width+1)||y>5*(town.height+1))Fail("Curator placement is outside the town");
    const Object wanted{1,preset,static_cast<unsigned>(x),static_cast<unsigned>(y),0};std::optional<std::size_t> existing;
    for(std::size_t i=0;i<town.objects.size();++i)if(town.objects[i][0]==1&&town.objects[i][1]==preset){if(existing||town.objects[i]!=wanted)Fail("reserved town marker already belongs to another placement");existing=i;}
    for(std::size_t i=0;i<town.objects.size();++i)if(!existing||*existing!=i){const auto dx=x-town.objects[i][2],dy=y-town.objects[i][3];if(dx*dx+dy*dy<36)Fail("Curator placement overlaps another town object");}
    if(existing)return raw;
    auto result=raw.substr(0,town.offset);const auto count=static_cast<unsigned>(town.objects.size()+1);
    result.append(reinterpret_cast<const char*>(&count),4);for(const auto& object:town.objects)result.append(reinterpret_cast<const char*>(object.data()),20);
    result.append(reinterpret_cast<const char*>(wanted.data()),20);result+=raw.substr(town.offset+4+20*town.objects.size());(void)ReadTown(result);return result;
}
std::vector<Edit> Plan(const Location& location) {
    std::vector<Edit> edits;
    auto put=[&](const fs::path& relative,std::string bytes){Add(edits,location.root,location.package/relative,std::move(bytes));};
    const fs::path excel=L"data/global/excel";
    bool salvage=true,market=true;
    if(const auto active=Read(location.root,RecipeFile)){
        try{const auto text=TownVendor::RecipeFile::Decode(std::span(reinterpret_cast<const unsigned char*>(active->data()),active->size()),location.root/RecipeFile);
            const auto recipe=toml::parse(text);const auto flags=recipe["features"];
            salvage=flags?flags["salvage"].value_or(false):recipe["scrap"].is_table();market=flags?flags["market"].value_or(false):recipe["market"].is_table();
        }catch(const std::exception&){/* Preserve protected/unknown user recipes; prepare the complete standard input set. */}
    }
    const std::array<const char*,12> itemTables{"weapons.txt","armor.txt","misc.txt","itemtypes.txt","uniqueitems.txt","setitems.txt","magicprefix.txt","magicsuffix.txt","itemstatcost.txt","properties.txt","qualityitems.txt","gems.txt"};
    for(unsigned i=0;i<itemTables.size();++i)if(market||(salvage&&i<6)){
        const auto relative=excel/itemTables[i];if(Read(location.root,location.package/relative))continue;
        auto bin=relative;bin.replace_extension(L".bin");if(Read(location.root,location.package/bin))Fail("a compiled-only item table needs its matching mod TXT source before setup: "+relative.generic_string());
        put(relative,Source(location,relative));
    }
    if(market){const auto runes=excel/L"runes.txt";if(!Read(location.root,location.package/runes)){
            auto bin=runes;bin.replace_extension(L".bin");if(Read(location.root,location.package/bin))Fail("compiled-only runewords need their matching mod runes.txt before setup");put(runes,Source(location,runes));}
        const fs::path art=L"data/hd/items/items.json";if(!Read(location.root,location.package/art))put(art,Source(location,art));
    }
    for(const auto* file:{"monstats.txt","monstats2.txt","npc.txt"}){
        const auto relative=excel/file;const auto raw=TableSource(location,relative);std::string updated;
        if(std::string_view(file)=="monstats.txt")updated=MonStats(raw);
        else if(std::string_view(file)=="monstats2.txt")updated=MonStats2(raw);
        else {updated=raw;const Table table(raw,"npc");for(const auto* key:Npcs)if(!table.Find(key))updated=table.Add(updated,{{"npc",key},{"buy mult","512"},{"sell mult","1024"},{"rep mult","128"},{"max buy","5000"},{"max buy (N)","30000"},{"max buy (H)","35000"}});}
        if(updated!=raw||!Read(location.root,location.package/relative)){auto bin=relative;bin.replace_extension(L".bin");Add(edits,location.root,location.package/bin,std::nullopt);}
        put(relative,std::move(updated));
    }
    const fs::path aliases=L"data/hd/character/monsters.json";auto aliasBytes=Source(location,aliases);const auto mapping=ParseJson(aliasBytes);
    if(!mapping.is_object())Fail("monster aliases must be a JSON object");Json additions=Json::object();
    for(const auto& key:std::vector<std::string>{Npcs[0],Npcs[1],Npcs[2],Npcs[3],Npcs[4],Model}){
        if(mapping.contains(key)){if(mapping[key]!=Model)Fail("existing Curator HD alias was customized");}else additions[key]=Model;}
    aliasBytes=AppendObject(aliasBytes,additions,'}');if(ParseJson(aliasBytes)!=[&]{auto expected=mapping;expected.update(additions);return expected;}())Fail("HD alias merge failed verification");put(aliases,std::move(aliasBytes));
    for(const auto* branch:{"npc","enemy"}){
        const auto prefix=fs::path(L"data/hd/character")/branch/Model;
        const std::array<std::pair<fs::path,int>,4> assets{{{prefix.parent_path()/(std::string(Model)+".json"),1110},{prefix/(std::string(Model)+"_state_machine.json"),1111},{prefix/L"animation/combined.animations",1112},{prefix/L"animation/combined.timelines",1113}}};
        for(const auto& [relative,id]:assets){const std::string bytes(Resource(id));const auto existing=Read(location.root,location.package/relative);
            if(existing&&*existing!=bytes)Fail("existing Curator appearance was customized; preserve it before installing default data");put(relative,bytes);}
    }
    const fs::path language=L"data/local/lng/strings",ui=language/L"ui.json";auto strings=Source(location,ui);const auto before=Array(strings);
    Json owned=Json::array();const auto basic=ParseJson(Resource(1114));
    for(const auto* key:{NameKey,"MadMikeVendorScrap","MadMikeVendorScrapAll"}){auto row=basic.at(key);row["Key"]=key;owned.push_back(row);}
    for(const auto& row:Array(Resource(1115)))owned.push_back(row);
    std::set<int> used;std::map<std::string,std::pair<fs::path,fs::path>> files;
    for(const auto& directory:{fs::path(BaseFiles)/L"local/lng/strings",fs::path(BaseFiles)/language,location.package/language}){
        if(Checked(location.root,directory)==Missing)continue;
        for(const auto& file:fs::directory_iterator(Extended(location.root/directory)))if(Same(file.path().extension(),L".json"))files[file.path().filename().string()]={location.root,directory/file.path().filename()};
    }
    for(const auto& [name,path]:files){(void)name;const auto raw=Read(path.first,path.second);if(!raw)Fail("localization changed while planning");
        for(const auto& row:Array(*raw)){
            if(row.contains("id")){if(!row["id"].is_number_integer())Fail("invalid localization ID");const auto id=row["id"].get<std::int64_t>();if(id<0||id>0xffffffffll)Fail("invalid localization ID");if(id<65535)used.insert(static_cast<int>(id));}
            for(const auto& entry:owned)if(row.value("Key","")==entry.at("Key").get<std::string>()&&path.second.filename()!=L"ui.json")Fail("Curator localization key collides in another file");
        }
    }
    auto freeId=[&](bool market){if(market)for(int id=65010;id<65535;++id)if(used.insert(id).second)return id;
        for(int id=65000;id>0;--id)if(used.insert(id).second)return id;Fail("no free localization ID remains");};
    for(auto row:owned){const auto key=row.at("Key").get<std::string>();for(const auto* lang:Languages)if(!row.contains(lang)||!row[lang].is_string()||row[lang].get<std::string>().empty())Fail("bundled Curator translations must cover all 13 languages");
        std::optional<Json> existing;for(const auto& value:before)if(value.value("Key","")==key){if(existing)Fail("duplicate Curator localization key");existing=value;}
        if(existing){if(key==NameKey){for(const auto* lang:Languages)if(!existing->contains(lang)||!(*existing)[lang].is_string())Fail("existing Curator name has incomplete translations");continue;}
            auto updated=*existing;updated.update(row);updated["id"]=existing->at("id");if(updated!=*existing)strings=ReplaceEntry(strings,*existing,updated);
        }else {row["id"]=freeId(key.starts_with("MadMikeMarket"));strings=AppendObject(strings,Json::array({row}),']');}
    }
    const auto after=Array(strings);for(const auto& row:before)if(std::none_of(owned.begin(),owned.end(),[&](const auto& own){return row.value("Key","")==own.at("Key").template get<std::string>();})&&std::find(after.begin(),after.end(),row)==after.end())Fail("localization merge changed an unrelated record");
    put(ui,std::move(strings));
    const Table presets(TableSource(location,excel/L"monpreset.txt"),"Place"),objects(TableSource(location,excel/L"objpreset.txt"),"Index");
    for(const auto& placement:Placements){const auto relative=fs::path(L"data/global/tiles")/placement.file;put(relative,PlaceTown(Source(location,relative),placement,presets,objects));}
    for(const auto* act:{"act1","act2","act3","act4","expansion"})put(fs::path(L"data/global/tiles")/act/L"combined_ds1.bin","");
    auto config=Read(location.root,ConfigFile).value_or("[iht]\nexclude = false\n");const auto document=toml::parse(config);
    if(!document["iht"])config+="\n[iht]\nexclude = false\n";
    else if(!document["iht"]["exclude"].is_boolean())Fail("iht.exclude must be true or false");
    const bool excluded=toml::parse(config)["iht"]["exclude"].value_or(false);Add(edits,location.root,ConfigFile,config);
    const auto game=location.root.parent_path().parent_path();const bool mirrored=Same(location.root.parent_path().filename(),L"mods");
    if(mirrored)Add(edits,game,fs::path(L"d2rloader/I Hate TOMLs")/location.root.filename()/L"madmike-town-vendor.toml",excluded?std::optional<std::string>{}:config);
    if(!Read(location.root,RecipeFile))Add(edits,location.root,RecipeFile,std::string(Resource(1103)));
    const std::string token=std::string("[install]\ndata_version = 1\n\n[iht]\nexclude = ")+(excluded?"true":"false")+"\nplugin_id = \"madmike-town-vendor\"\n";
    if(mirrored)Add(edits,game,fs::path(L"d2rloader/I Hate TOMLs")/location.root.filename()/L"madmike-town-vendor-install.toml",excluded?std::optional<std::string>{}:token);
    Add(edits,location.root,TokenFile,token);return edits;
}
