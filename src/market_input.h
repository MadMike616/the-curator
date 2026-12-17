#pragma once
// Included inside MarketRuntime after the SDK widget helpers. The host already
// gives these inputs native focus, but has no CharacterTyped route. Forward
// translated characters only; native code keeps the caret, selection and edits.
namespace TextInput {
struct Character {std::uint64_t scope{};unsigned target{},repeat{};wchar_t value{};};
struct Modifiers {bool control{},alt{},windows{};};
std::mutex mutex;
std::deque<Character> pending;
std::uint64_t scope{1};unsigned target{};
wchar_t high{};std::uint64_t highScope{};
bool validated{};
void ResetKeys() noexcept;
void Invalidate() noexcept {std::lock_guard lock(mutex);++scope;target=0;pending.clear();ResetKeys();}
const char* Name(unsigned field) {return field==1?"search":"ask";}
bool Focused(unsigned field) {
    bool result=false;
    if(!field||!IsOpen()||(field==2&&mode!=Mode::Sell))return false;
    With(Name(field),[&](auto handle){Widgets::State state{};result=widgets->getWidgetState(owner,handle,&state)==Widgets::Result::Success&&state.visible&&state.enabled&&state.focused;});return result;
}
void* Child(void* parent,std::string_view name,unsigned maximum) noexcept {
    void** children{};std::size_t count{};
    if(!Read(parent,0x58,children)||!Read(parent,0x60,count)||count>maximum)return nullptr;
    void* found{};
    for(std::size_t i=0;i<count;++i){void* child{},*up{};const char* text{};std::size_t length{};
        if(!Read(children,i*sizeof(void*),child)||!Read(child,0x30,up)||up!=parent||!Read(child,8,text)||!Read(child,0x10,length))return nullptr;
        if(length!=name.size())continue;std::array<char,64> buffer{};
        if(length>=buffer.size()||!ReadProcessMemory(GetCurrentProcess(),text,buffer.data(),length,nullptr))return nullptr;
        if(std::string_view(buffer.data(),length)==name){if(found)return nullptr;found=child;}
    }return found;
}
void* NativeInput(unsigned field,std::size_t& available) noexcept {
    void* manager{};if(!Read(At<void*>(0x3440170),0,manager))return nullptr;
    auto* root=Child(manager,"madmike-town-vendor/Market",256);auto* input=Child(root,Name(field),250);
    std::uintptr_t vtable{};unsigned char visible{},enabled{};std::uint32_t a{},b{},maximum{};std::size_t length{};Widgets::Rect rect{};
    if(!Read(input,0,vtable)||vtable!=imageBase+0x1d77a60||!Read(root,0x50,visible)||!visible
        ||!Read(input,0x50,visible)||!visible||!Read(input,0x51,enabled)||!enabled||!Read(input,0x70,rect)||rect.width<=0||rect.height<=0
        ||!Read(input,0x780,maximum)||maximum!=(field==1?64u:256u)||!Read(input,0x560,length)||length>maximum
        ||!Read(input,0x6a8,a)||!Read(input,0x6ac,b)||a>length||b>length)return nullptr;
    available=maximum-(length-(a>b?a-b:b-a));return input;
}
bool InsertNative(void* input,const char* text) noexcept {
    __try {At<void(__fastcall*)(void*,const char*,bool)>(0x887b30)(input,text,true);return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool (*nativeInsert)(void*,const char*) noexcept=InsertNative;
struct InsertionState {std::size_t length{};unsigned start{},end{};bool operator==(const InsertionState&) const=default;};
bool ReadInsertion(void* input,InsertionState& state) noexcept {return Read(input,0x560,state.length)&&Read(input,0x6a8,state.start)&&Read(input,0x6ac,state.end);}
bool Insert(unsigned field,std::string text) {
    if(!validated||!Focused(field))return false;
    std::size_t available{};auto* input=NativeInput(field,available);if(!input)return false;
    if(text.size()>available){auto end=available;while(end&&(static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;text.resize(end);}
    // The native helper returns void and can reject a character without a fault
    // (for example, its wrapped-text size check). Verify an actual field edit.
    InsertionState before{},after{};
    const bool inserted=!text.empty()&&ReadInsertion(input,before)&&nativeInsert(input,text.c_str())&&ReadInsertion(input,after)&&before!=after;
    return inserted;
}
bool (*insert)(unsigned,std::string)=Insert;
std::string Utf8(std::wstring_view wide) {
    if(wide.empty())return {};const auto n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)return {};std::string result(n,'\0');if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),result.data(),n,nullptr,nullptr)!=n)return {};return result;
}
bool Clipboard(std::wstring& text) {
    if(!OpenClipboard(ScrapRuntime::Cursor::inputWindow.load()))return false;
    const auto data=GetClipboardData(CF_UNICODETEXT);const auto size=data?GlobalSize(data):0;const auto* raw=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    if(raw){const auto maximum=std::min<std::size_t>(size/sizeof(wchar_t),1024);std::size_t n=0;while(n<maximum&&raw[n])++n;text.assign(raw,n);GlobalUnlock(data);}CloseClipboard();return raw!=nullptr;
}
bool (*clipboard)(std::wstring&)=Clipboard;
void Drain() {
    std::deque<Character> work;{std::lock_guard lock(mutex);work.swap(pending);}
    for(const auto& ch:work){
        {std::lock_guard lock(mutex);if(ch.scope!=scope||ch.target!=target)continue;}
        if(!Focused(ch.target))continue;
        if(highScope!=ch.scope){high=0;highScope=ch.scope;}
        std::wstring wide;
        if(ch.value==0x16){high=0;if(!clipboard(wide))continue;for(auto& c:wide)if(c==L'\r'||c==L'\n'||c==L'\t')c=L' ';std::erase_if(wide,[](wchar_t c){return c<32||c==127;});}
        else if(ch.value>=0xd800&&ch.value<=0xdbff){high=ch.value;continue;}
        else {if(ch.value>=0xdc00&&ch.value<=0xdfff){if(!high)continue;wide+=high;}high=0;wide+=ch.value;}
        const auto text=Utf8(wide);
        for(unsigned i=0;i<ch.repeat&&!text.empty();++i){
            {std::lock_guard lock(mutex);if(ch.scope!=scope||ch.target!=target)break;}
            if(!insert(ch.target,text))break;
        }
    }
}
bool CharacterKey(WPARAM key,Modifiers mods) noexcept {
    if(mods.windows||(mods.alt&&!mods.control))return false;
    if(mods.control&&!mods.alt)return key=='V';
    return (key>='A'&&key<='Z')||(key>='0'&&key<='9')||key==VK_SPACE||(key>=VK_NUMPAD0&&key<=VK_DIVIDE)
        ||(key>=VK_OEM_1&&key<=VK_OEM_3)||(key>=VK_OEM_4&&key<=VK_OEM_8)||key==VK_OEM_102||key==VK_PACKET;
}
#include "market_keys.h"
BOOL (*translate)(const MSG*)=TranslateMessage;
bool Handle(MSG& message,Modifiers mods) noexcept {
    if(message.message==WM_KILLFOCUS||(message.message==WM_ACTIVATEAPP&&!message.wParam)
        ||message.message==WM_LBUTTONDOWN||message.message==WM_RBUTTONDOWN||message.message==WM_MBUTTONDOWN){Invalidate();return false;}
    unsigned field{};{std::lock_guard lock(mutex);field=target;}if(!field)return false;
    if(sdkKeys){
        // The SDK listener owns ordinary key text. Ignore the corresponding
        // legacy character copy; retain committed IME/packet characters.
        if(message.message==WM_KEYDOWN||message.message==WM_SYSKEYDOWN)return false;
        if((message.message==WM_CHAR||message.message==WM_SYSCHAR)&&!windowComposition&&
            (message.wParam>=32||message.wParam==0x16)){message.message=WM_NULL;return true;}
    }
    if(message.message==WM_KEYDOWN||message.message==WM_SYSKEYDOWN){
        if(CharacterKey(message.wParam,mods)&&translate(&message)){message.message=WM_NULL;return true;}
    }else if(message.message==WM_CHAR||message.message==WM_SYSCHAR){
        if(mods.windows||(mods.alt&&!mods.control))return false;
        if((message.wParam>=32&&message.wParam!=127)||message.wParam==0x16){std::lock_guard lock(mutex);
            if(target&&pending.size()<512){pending.push_back({scope,target,std::clamp<unsigned>(LOWORD(message.lParam),1,256),static_cast<wchar_t>(message.wParam)});message.message=WM_NULL;return true;}}
    }else if(message.message==WM_DEADCHAR||message.message==WM_SYSDEADCHAR){message.message=WM_NULL;return true;}
    return false;
}
bool Message(MSG* message) noexcept {
    if(!message)return false;
    if(!gameActive.load()||!opened.load()){Invalidate();return false;}
    // Thread timers, helper windows and other plugins share WH_GETMESSAGE.
    // They must not erase text already queued for the focused Market field.
    if(message->hwnd==ScrapRuntime::Cursor::inputWindow.load()&&
        (message->message==WM_KILLFOCUS||(message->message==WM_ACTIVATEAPP&&!message->wParam))){Invalidate();return false;}
    const bool keyboard=message->message==WM_KEYDOWN||message->message==WM_SYSKEYDOWN||message->message==WM_CHAR||message->message==WM_SYSCHAR||message->message==WM_DEADCHAR||message->message==WM_SYSDEADCHAR;
    if(message->hwnd){if(!ScrapRuntime::Cursor::acceptInputWindow(message->hwnd))return false;}
    else if(!keyboard||!ScrapRuntime::Cursor::InputWindow(ScrapRuntime::Cursor::inputWindow.load()))return false;
    return Handle(*message,{(GetKeyState(VK_CONTROL)&0x8000)!=0,(GetKeyState(VK_MENU)&0x8000)!=0,
        (GetKeyState(VK_LWIN)&0x8000)!=0||(GetKeyState(VK_RWIN)&0x8000)!=0});
}
void Tick() {
    if(!validated)return;
    unsigned field=Focused(1)?1u:Focused(2)?2u:0u;
    if(field&&(!ScrapRuntime::Cursor::startInput()||!ScrapRuntime::Cursor::InputWindow(ScrapRuntime::Cursor::inputWindow.load())))field=0;
    {std::lock_guard lock(mutex);if(field!=target){++scope;target=field;pending.clear();ResetKeys();}}
    RepeatKeys();
    Drain();
}
}
