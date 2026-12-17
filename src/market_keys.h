#pragma once
// Included inside TextInput. Public SDK key events are the primary character
// source; window character messages are retained only for composition input.
const InputService* keyService{};Input::KeyListenerHandle keyListener{};
bool sdkKeys{},windowComposition{};std::array<bool,256> downKeys{},ownedKeys{};
unsigned repeatKey{},repeatDelay{500},repeatInterval{33};ULONGLONG repeatAt{};
wchar_t deadKey{};
void ResetKeys() noexcept {downKeys.fill(false);ownedKeys.fill(false);repeatKey=0;repeatAt=0;deadKey=0;windowComposition=false;}
bool QueueWide(std::wstring_view text) {
    std::lock_guard lock(mutex);if(!target||text.empty()||text.size()>512-pending.size())return false;
    for(const auto ch:text)pending.push_back({scope,target,1,ch});
    return true;
}
Modifiers CurrentModifiers() noexcept {
    return {downKeys[VK_CONTROL]||(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0,
        downKeys[VK_MENU]||(GetAsyncKeyState(VK_MENU)&0x8000)!=0,
        (GetAsyncKeyState(VK_LWIN)&0x8000)!=0||(GetAsyncKeyState(VK_RWIN)&0x8000)!=0};
}
std::wstring TranslateLayout(unsigned key,Modifiers mods) {
    std::array<BYTE,256> state{};if(!GetKeyboardState(state.data()))return {};
    state[key]|=0x80;
    state[VK_SHIFT]=(downKeys[VK_SHIFT]||(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0)?0x80:0;
    state[VK_CONTROL]=mods.control?0x80:0;state[VK_MENU]=mods.alt?0x80:0;
    state[VK_CAPITAL]=static_cast<BYTE>(GetKeyState(VK_CAPITAL)&1);
    const auto layout=GetKeyboardLayout(0);std::array<wchar_t,16> buffer{};
    // Flag 4 keeps the OS/other controls' dead-key state untouched. Compose this
    // field's dead accent locally using the Windows Unicode normalization API.
    const auto n=ToUnicodeEx(key,MapVirtualKeyExW(key,MAPVK_VK_TO_VSC,layout),state.data(),buffer.data(),static_cast<int>(buffer.size()),4,layout);
    if(n<0){deadKey=buffer[0];return {};}
    if(!n)return {};std::wstring result(buffer.data(),std::min(n,static_cast<int>(buffer.size())));
    if(deadKey){const auto accent=std::exchange(deadKey,wchar_t{});
        if(result==L" "||result==std::wstring(1,accent))return std::wstring(1,accent);
        wchar_t combining=accent==L'\''||accent==L'\x00b4'?L'\x0301':accent==L'`'?L'\x0300':accent==L'^'?L'\x0302':accent==L'~'?L'\x0303':accent==L'"'||accent==L'\x00a8'?L'\x0308':accent==L'\x00b0'?L'\x030a':0;
        if(combining){const wchar_t source[]{result[0],combining};std::array<wchar_t,8> composed{};const auto count=FoldStringW(MAP_PRECOMPOSED,source,2,composed.data(),static_cast<int>(composed.size()));
            if(count>0)return std::wstring(composed.data(),count)+result.substr(1);}
        result.insert(result.begin(),accent);
    }return result;
}
std::wstring (*keyText)(unsigned,Modifiers)=TranslateLayout;
bool KeyWindow() noexcept {return gameActive.load()&&opened.load()&&ScrapRuntime::Cursor::InputWindow(ScrapRuntime::Cursor::inputWindow.load());}
bool (*keyWindow)() noexcept=KeyWindow;
bool KeyDown(unsigned key,Modifiers mods) {
    if(!CharacterKey(key,mods))return false;
    if(mods.control&&!mods.alt&&key=='V')return QueueWide(L"\x16");
    const auto text=keyText(key,mods);windowComposition=text.empty()&&!deadKey;
    if(!text.empty())return QueueWide(text);
    return deadKey!=0;
}
Input::KeyEventResult __cdecl Key(const PluginContext*,const Input::KeyEvent* event,void*) noexcept {
    using Result=Input::KeyEventResult;
    if(!event||event->structSize<Input::KeyEventSize||event->virtualKey>=256)return Result::Continue;
    const auto key=event->virtualKey;const bool pressed=event->kind==Input::KeyEventKind::Down;
    if(!pressed){downKeys[key]=false;const bool owned=std::exchange(ownedKeys[key],false);if(repeatKey==key)repeatKey=0;return owned?Result::Block:Result::Continue;}
    if(!keyWindow())return Result::Continue;
    try {const unsigned field=Focused(1)?1u:Focused(2)?2u:0u;if(!field)return Result::Continue;
        {std::lock_guard lock(mutex);if(target!=field){++scope;target=field;pending.clear();ResetKeys();}}
        downKeys[key]=true;
        if(key==VK_PROCESSKEY||key==VK_PACKET){windowComposition=true;return Result::Continue;}
        if(!KeyDown(key,CurrentModifiers()))return Result::Continue;
        ownedKeys[key]=true;repeatKey=key;repeatAt=GetTickCount64()+repeatDelay;return Result::Block;
    }catch(...){return Result::Continue;}
}
void RepeatKeys() {
    if(!sdkKeys||!repeatKey||!target||!keyWindow()||GetTickCount64()<repeatAt)return;
    if(!downKeys[repeatKey]||(GetAsyncKeyState(static_cast<int>(repeatKey))&0x8000)==0){repeatKey=0;return;}
    KeyDown(repeatKey,CurrentModifiers());repeatAt=GetTickCount64()+repeatInterval;
}
bool RegisterKeys(const PluginContext* context) {
    if(context->QueryService(&keyService)!=ServiceQueryResult::Success||!HasInputServiceField(keyService,InputServiceRegisterKeyListenerFieldEnd)||!keyService->registerKeyListener)return false;
    const Input::KeyListenerRegistration registration{.structSize=Input::KeyListenerRegistrationSize,.callback=Key};
    sdkKeys=keyService->registerKeyListener(context,&registration,&keyListener)==Input::Result::Success;
    UINT delay{},speed{};if(SystemParametersInfoW(SPI_GETKEYBOARDDELAY,0,&delay,0))repeatDelay=250*(std::min(delay,3u)+1);
    if(SystemParametersInfoW(SPI_GETKEYBOARDSPEED,0,&speed,0))repeatInterval=static_cast<unsigned>(1000.0/(2.5+27.5*std::min(speed,31u)/31.0));
    return sdkKeys;
}
