#pragma once
// Included inside MarketRuntime on the UI side. No input interception or focus changes.
namespace HoverHelp {
bool nativeReady{};
void Initialize(const PluginContext* context) {
    nativeReady=true;for(const auto& guard:Native::MarketHoverGuards)
        if(!context->CheckExpectedBytes(guard.rva,guard.bytes.data(),static_cast<unsigned>(guard.bytes.size())))nativeReady=false;
    if(!nativeReady)context->LogWarn("Curator Market: hover help is unavailable because its native mouse-target witnesses do not match this host.");
}
bool Collect(void* hit,void* root,std::vector<std::string>& names) {
    names.clear();if(!root)return false;std::set<void*> visited;
    for(unsigned depth=0;hit&&depth<32;++depth){
        if(!visited.insert(hit).second)return false;
        unsigned char visible{};const char* text{};std::size_t length{};
        if(!Read(hit,0x50,visible)||!visible||!Read(hit,8,text)||!text||!Read(hit,0x10,length)||length>=128)return false;
        std::array<char,128> value{};if(length&&!ReadProcessMemory(GetCurrentProcess(),text,value.data(),length,nullptr))return false;
        names.emplace_back(value.data(),length);if(hit==root)return true;
        void* parent{};if(!Read(hit,0x30,parent))return false;hit=parent;
    }return false;
}
bool NativePath(void* container,std::vector<std::string>& names) {
    void* routing{};void* hit{};
    if(!container||!Read(container,0xd0,routing)||!routing||!Read(routing,0x178,hit)||!hit)return false;
    auto* root=TextInput::Child(container,"madmike-town-vendor/Market",256);
    // The global is the panel container; its +D0 is the focus manager.
    // +178 follows the mouse, while +190 retains the keyboard input target.
    return Collect(hit,root,names);
}
bool ReadPath(std::vector<std::string>& names) {
    if(!nativeReady)return false;
    void* container{};
    return Read(At<void*>(0x3440170),0,container)&&NativePath(container,names);
}
bool (*readPath)(std::vector<std::string>&)=ReadPath;
const char* ModeHelp() {
    return mode==Mode::Buy?"HelpBuy":mode==Mode::Sell?"HelpSell":mode==Mode::Own?"HelpOwn":mode==Mode::History?"HelpHistory":"HelpWatch";
}
const char* Key(std::string_view name) {
    if(name=="buy")return "HelpBuy";if(name=="sell")return "HelpSell";if(name=="own")return "HelpOwn";if(name=="history")return "HelpHistory";if(name=="watch")return "HelpWatch";
    if(name=="search"||name=="search_frame")return "HelpSearch";if(name=="quality")return "HelpFilter";
    if(name=="ask"||name=="payment"||name=="ask_frame"||name=="ask_label")return mode==Mode::Sell?"HelpAsk":mode==Mode::Own?"HelpReceivePayment":mode==Mode::History?"HelpHistory":mode==Mode::Watch?"HelpWatch":"HelpPayment";
    if(name=="previous"||name=="next"||name=="page")return "HelpNavigate";if(name=="close")return "HelpClose";
    if(name=="secondary")return mode==Mode::Watch?"HelpRemove":"HelpSave";
    if(name=="action")return mode==Mode::Buy?"HelpBuyAction":mode==Mode::Sell?"HelpListAction":mode==Mode::Watch?"HelpApply":mode==Mode::History?"HelpHistory":!hasSelection?"HelpOwn":(selected.status=="sold"||selected.status=="claiming")?"HelpCollect":"HelpReturn";
    return ModeHelp();
}
const char* Resolve(const std::vector<std::string>& names,unsigned rows) {
    for(const auto& raw:names){
        std::string_view name=raw;
        for(const auto* suffix:{"_label","_border","_fill","_active"})if(name.ends_with(suffix)){name.remove_suffix(std::string_view(suffix).size());break;}
        for(const auto* control:{"close","buy","sell","own","history","watch","search","search_frame","quality","ask","payment","ask_frame","action","secondary","previous","next","page"})if(name==control)return Key(name);
        for(const auto* prefix:{"row","name","icon","condition","price","state","edge","fill","selected"}){
            const std::string_view part=prefix;if(!name.starts_with(part)||name.size()<=part.size())continue;
            const auto digit=name[part.size()];if(digit<'0'||digit>'7')continue;
            if(name.size()!=part.size()+1&&name[part.size()+1]!='_')continue;
            return static_cast<unsigned>(digit-'0')<std::min(8u,rows)?ModeHelp():"Hint";
        }
    }return "Hint";
}
std::string lastKey;std::uint64_t lastEpoch{};ULONGLONG nextCheck{};
void Update(bool force=false) {
    if(!IsOpen())return;
    const auto now=GetTickCount64();if(!force&&lastEpoch==epoch.load()&&now<nextCheck)return;nextCheck=now+25;
    unsigned rows{};{std::lock_guard lock(viewMutex);const auto first=static_cast<std::size_t>(view.page)*8;if(first<view.rows.size())rows=static_cast<unsigned>(std::min<std::size_t>(8,view.rows.size()-first));}
    std::vector<std::string> names;const std::string key=readPath(names)?Resolve(names,rows):"Hint";
    if(force||lastEpoch!=epoch.load()||lastKey!=key){SetText("hint",L(key));lastKey=key;lastEpoch=epoch.load();}
}
}
