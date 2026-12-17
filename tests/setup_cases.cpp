// Copyright (c) 2026 MadMike. MIT. Synthetic setup/rollback tests; no game launched.
#define CURATOR_SETUP_TESTING
#include "../src/setup.cpp"
#include <iostream>
#include <cstdlib>
using namespace TownVendor::Setup;
namespace {
unsigned checks{};
void Check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
void Put(const fs::path& path,const std::string& value){fs::create_directories(path.parent_path());std::ofstream out(path,std::ios::binary);out.write(value.data(),static_cast<std::streamsize>(value.size()));if(!out)throw std::runtime_error("fixture write failed");}
std::string Get(const fs::path& path){std::ifstream input(path,std::ios::binary);return {std::istreambuf_iterator<char>(input),{}};}
std::string Tab(const std::vector<std::string>& header,const std::vector<Data::Row>& rows){std::string result;for(const auto& key:header){if(!result.empty())result+='\t';result+=key;}result+="\r\n";
    for(const auto& row:rows){bool first=true;for(const auto& key:header){if(!first)result+='\t';first=false;if(row.contains(key))result+=row.at(key);}result+="\r\n";}return result;}
std::string TownBytes(unsigned act){std::string value;auto add=[&](unsigned n){value.append(reinterpret_cast<const char*>(&n),4);};
    for(unsigned n:{18u,20u,20u,act-1,0u,0u,1u,1u})add(n);value.append(21*21*4*4,'\0');add(2);
    for(const Object object:{Object{2,1,50,50,0},Object{2,2,5,5,0}})value.append(reinterpret_cast<const char*>(object.data()),20);
    return value+"UNRELATED TOWN TAIL";}
struct Fixture {
    fs::path game,mod,base,package;D2RL::PluginApi api{};D2RL::PluginContext context{};std::wstring supportPath,configPath;std::string name="Example";
    explicit Fixture(const fs::path& folder):game(fs::absolute(folder)),mod(game/L"mods/Example"),base(mod/BaseFiles),package(mod/L"Example.mpq"){
        fs::create_directories(package);fs::create_directories(base);
        const std::vector<std::string> columns{"Id","*hcIdx","BaseId","NextInClass","NameStr","MonStatsEx","Code","AI","npc","interact","inventory","inTown","enabled","killable","Rarity","minion1","minion2","PartyMin","PartyMax","*Creator"};
        std::vector<Data::Row> monsters;
        for(const auto* key:{"gheed","darkwanderer","navi","tyrael1","mephistospirit","malachai","tyrael3"})monsters.push_back({{"Id",key},{"*hcIdx",std::to_string(monsters.size())},{"BaseId",key},{"NameStr",key},{"MonStatsEx",key},{"Code","GH"},{"AI","Npc"},{"npc","1"},{"interact","1"},{"inventory","1"},{"inTown","1"},{"*Creator","Original"}});
        Put(base/L"data/global/excel/monstats.txt",Tab(columns,monsters));
        Put(base/L"data/global/excel/monstats2.txt",Tab({"Id","*hcIdx","Height","SizeX","SizeY","inert","isSel","mNU","dNU","TR","TotalPieces","*Creator"},
            {{{"Id","gheed"},{"*hcIdx","0"},{"SizeX","1"},{"SizeY","1"},{"isSel","1"},{"mNU","1"},{"*Creator","Original"}},{{"Id","darkwanderer"},{"*hcIdx","1"},{"SizeX","2"},{"SizeY","2"},{"*Creator","Original"}}}));
        Put(base/L"data/global/excel/npc.txt",Tab({"npc","buy mult","sell mult","rep mult","max buy","max buy (N)","max buy (H)","*Creator"},{{{"npc","gheed"},{"buy mult","1"},{"*Creator","Original"}}}));
        std::vector<Data::Row> presets,objects;for(unsigned act=1;act<=5;++act){presets.push_back({{"Act",std::to_string(act)},{"Place",Placements[act==1?0:act==2?4:act==3?6:act==4?7:8].marker}});objects.push_back({{"Act",std::to_string(act)},{"Index","1"},{"ObjectClass","Bank"}});}
        Put(base/L"data/global/excel/monpreset.txt",Tab({"Act","Place"},presets));Put(base/L"data/global/excel/objpreset.txt",Tab({"Act","Index","ObjectClass"},objects));
        for(const auto& placement:Placements)Put(base/L"data/global/tiles"/placement.file,TownBytes(placement.act));
        Put(base/L"data/hd/character/monsters.json","{\n // Keep this comment and formatting\n \"darkwanderer\": \"darkwanderer\",\n \"unrelated\": \"keep\",\n}\n");
        Put(base/L"data/local/lng/strings/ui.json","[\n // Keep unrelated text\n {\"id\":65010,\"Key\":\"UNRELATED\",\"enUS\":\"Keep me\"},\n]\n");
        Put(base/L"data/local/lng/strings/another.json","[{\"id\":65000,\"Key\":\"OTHER\",\"enUS\":\"Keep\"}]");
        for(const auto* file:{"weapons.txt","armor.txt","misc.txt","itemtypes.txt","uniqueitems.txt","setitems.txt","magicprefix.txt","magicsuffix.txt","itemstatcost.txt","properties.txt","qualityitems.txt","gems.txt","runes.txt"})Put(base/L"data/global/excel"/file,"code\tname\r\nexample\tKeep table bytes\r\n");
        Put(base/L"data/hd/items/items.json","{\"keep\":{\"asset\":\"original\"}}");
        supportPath=(mod/L"d2rloader").native();configPath=(mod/ConfigFile).native();api.apiSize=D2RL::PluginApiSize;
        context.contextSize=sizeof(context);context.abiVersion=D2RL_PLUGIN_ABI_VERSION;context.api=&api;context.loadScope=D2RL::LoadScope::Mod;
        context.activeMod=name.c_str();context.modSupportDirectory=supportPath.c_str();context.pluginConfigPath=configPath.c_str();
    }
    Location location()const{return {mod,L"Example.mpq"};}
};
std::map<fs::path,std::string> Snapshot(const fs::path& root){std::map<fs::path,std::string> result;for(const auto& file:fs::recursive_directory_iterator(root))if(file.is_regular_file()&&file.path().native().find(L"basefiles-and-backups\\backups") == std::wstring::npos)result[file.path()]=Get(file.path());return result;}
void Fault(const Edit& edit,std::size_t index,bool after){if(after&&(index==3||edit.relative==TokenFile))throw std::runtime_error("injected file write failure");}
void AtToken(const Edit& edit,std::size_t,bool after){if(after&&edit.relative==TokenFile)throw std::runtime_error("injected completion write failure");}
}
int wmain(int argc,wchar_t** argv){
    try {
        const auto notices=Json::parse(Resource(1116));Check(notices.size()==Languages.size(),"setup notice covers every supported language");
        for(const auto* language:Languages)for(const auto* key:{"title","body"})Check(!NoticeText(notices.at(language).at(key).get<std::string>()).empty(),"setup notice is valid translated UTF-8");
        Check(std::string_view(NoticeLocale(MAKELANGID(LANG_CHINESE,SUBLANG_CHINESE_TRADITIONAL)))=="zhTW"&&std::string_view(NoticeLocale(MAKELANGID(LANG_CHINESE,SUBLANG_CHINESE_SIMPLIFIED)))=="zhCN","setup notice selects Chinese variants");
        Check(std::string_view(NoticeLocale(MAKELANGID(LANG_SPANISH,SUBLANG_SPANISH_MEXICAN)))=="esMX"&&std::string_view(NoticeLocale(MAKELANGID(LANG_SWEDISH,SUBLANG_DEFAULT)))=="enUS","setup notice selects supported Windows locale or English fallback");
        if(argc==3&&(std::wstring_view(argv[1])==L"--plan"||std::wstring_view(argv[1])==L"--apply-fixture")){
            const auto mod=fs::canonical(argv[2]);const auto location=Location{mod,mod.filename().native()+L".mpq"};const auto plan=Plan(location);
            if(std::wstring_view(argv[1])==L"--apply-fixture"){
                const auto parent=fs::weakly_canonical(fs::current_path()/L"setup-fixtures");const auto relative=mod.lexically_relative(parent);
                if(relative.empty()||relative.has_root_path()||*relative.begin()==L"..")throw std::runtime_error("fixture application must stay inside this build's setup-fixtures folder");Apply(location,plan);
            }
            Json result=Json::array();for(const auto& edit:plan)result.push_back({{"path",edit.relative.generic_string()},{"deleted",!edit.after}});std::cout<<result.dump(2)<<'\n';return 0;
        }
        // Keep synthetic paths short even when a source ZIP is built in a deeply nested folder.
        const auto parent=fs::absolute(fs::temp_directory_path()/L"curator-setup-tests");const auto root=parent/(std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));fs::create_directories(root);
        {
            Fixture f(root/L"preserving");const auto original=Get(f.base/L"data/global/excel/monstats.txt");Put(f.mod/ConfigFile,"[unrelated]\nkeep=17\n[iht]\nexclude=true\n");Put(f.mod/RecipeFile,"PRESERVE CUSTOM RECIPE BYTES");
            Put(f.game/L"d2rloader/I Hate TOMLs/Example/madmike-town-vendor.toml","OLD MIRROR");Put(f.package/L"data/global/excel/monstats.txt",original);Put(f.package/L"data/global/excel/monstats.bin","STALE TABLE");
            const auto plan=Plan(f.location());Check(!plan.empty()&&plan.back().relative==TokenFile,"completion is committed last");Apply(f.location(),plan);
            Check(Complete(f.mod),"completion token is explicit");Check(Get(f.package/L"data/global/excel/monstats.txt").starts_with(original),"original table bytes and row order preserved");
            Check(Get(f.mod/RecipeFile)=="PRESERVE CUSTOM RECIPE BYTES","custom recipe retained");Check(Get(f.mod/ConfigFile)=="[unrelated]\nkeep=17\n[iht]\nexclude=true\n","unrelated config and IHT exclusion preserved");
            Check(!fs::exists(f.game/L"d2rloader/I Hate TOMLs/Example/madmike-town-vendor.toml"),"excluded plugin remains out of IHT");
            Check(!fs::exists(f.game/L"d2rloader/I Hate TOMLs/Example/madmike-town-vendor-install.toml")&&toml::parse(Get(f.mod/TokenFile))["iht"]["exclude"].value_or(false),"completion metadata also preserves the IHT exclusion choice");
            Check(!fs::exists(f.package/L"data/global/excel/monstats.bin"),"stale compiled table invalidated with backup");
            const auto ui=Get(f.package/L"data/local/lng/strings/ui.json");Check(ui.find("// Keep unrelated text")!=std::string::npos&&ui.find("\"enUS\":\"Keep me\"")!=std::string::npos,"unrelated localization bytes preserved");
            std::set<int> ids;for(const auto& row:Data::Array(ui))Check(ids.insert(row.at("id").get<int>()).second,"new localization IDs are unique");Check(!ids.contains(65000),"IDs in other string files reserved");
            for(const auto& placement:Placements){const auto bytes=Get(f.package/L"data/global/tiles"/placement.file);Check(bytes.ends_with("UNRELATED TOWN TAIL"),"town tail preserved");Check(ReadTown(bytes).objects.size()==3,"one owned NPC marker added beside each stash");}
            for(const auto& row:Data::Table(Get(f.package/L"data/global/excel/monstats.txt"),"Id").rows)if(row.at("Id").starts_with("madmike_"))Check(row.at("*Creator")=="MadMike","appended row author set");
            std::string error;Check(Ensure(&f.context,error)==Result::Ready,"completed setup skips reinstallation");const auto state=Snapshot(f.game);Check(Ensure(&f.context,error)==Result::Ready&&Snapshot(f.game)==state,"subsequent launch is read-only");
            fs::rename(f.base,f.base.parent_path()/L"excluded-install-inputs");const auto prepared=Snapshot(f.game);
            Check(Ensure(&f.context,error)==Result::Ready&&Snapshot(f.game)==prepared,"prepared mod with its genuine completion marker needs no extraction folder or reinstall");
        }
        for(unsigned mode=0;mode<2;++mode){Fixture f(root/(mode?L"token-rollback":L"write-rollback"));Put(f.mod/ConfigFile,"[iht]\nexclude=false\n");const auto before=Snapshot(f.game);const auto plan=Plan(f.location());WriteHook=mode?AtToken:Fault;
            bool failed=false;try{Apply(f.location(),plan);}catch(...){failed=true;}WriteHook=nullptr;Check(failed,"injected commit failure observed");Check(Snapshot(f.game)==before&&!Complete(f.mod),"failure restores all originals, config, mirrors and token");
            Apply(f.location(),Plan(f.location()));Check(Complete(f.mod),"failed setup remains retryable");Check(Get(f.mod/RecipeFile)==Resource(1103),"missing active curator is created automatically from the embedded example");}
        {
            Fixture f(root/L"conflict");auto bad=Get(f.base/L"data/global/tiles/act1/town/townn1.ds1");bad[0]=17;Put(f.base/L"data/global/tiles/act1/town/townn1.ds1",bad);const auto before=Snapshot(f.game);
            std::string error;Check(Ensure(&f.context,error)==Result::Failed&&Snapshot(f.game)==before&&!Complete(f.mod),"unsupported town preset fails before any write");
        }
        for(const auto* name:{"monstats.bin","monstats2.bin","npc.bin","monpreset.bin","objpreset.bin"}){
            Fixture f(root/fs::path(name));Put(f.package/L"data/global/excel"/name,"CUSTOM COMPILED MOD TABLE");const auto before=Snapshot(f.game);
            std::string error;Check(Ensure(&f.context,error)==Result::Failed&&Snapshot(f.game)==before&&!Complete(f.mod),"compiled-only NPC and preset definitions are preserved until matching mod TXT is supplied");
        }
        {
            Fixture f(root/L"stale");const auto plan=Plan(f.location());Put(f.mod/ConfigFile,"[other]\nnew=1\n");const auto before=Snapshot(f.game);bool failed=false;try{Apply(f.location(),plan);}catch(...){failed=true;}
            Check(failed&&Snapshot(f.game)==before,"stale plan refuses to overwrite a concurrent edit");
            bool refused=false;try{(void)Read(f.mod,L"../outside");}catch(...){refused=true;}Check(refused,"parent traversal rejected");
        }
        const auto resolved=fs::weakly_canonical(root);const auto relative=resolved.lexically_relative(fs::weakly_canonical(parent));Check(!relative.empty()&&!relative.has_root_path()&&*relative.begin()!=L"..","fixture deletion stays within its created parent");fs::remove_all(resolved);
        std::cout<<checks<<" native setup preservation/rollback checks passed\n";return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
