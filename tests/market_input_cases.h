#pragma once
namespace T=TownVendor::MarketRuntime::TextInput;
unsigned translated{};std::string entered;unsigned enteredField{};
BOOL TranslateTest(const MSG*) {++translated;return TRUE;}
bool InsertTest(unsigned field,std::string text) {enteredField=field;entered+=text;return true;}
bool PasteTest(std::wstring& text) {text=L"2 Ist\r\n3 Mal";return true;}
bool OtherWindow(HWND) noexcept {return false;}
bool NativeRejectTest(void*,const char*) noexcept {return true;}
bool NativeAcceptTest(void* input,const char*) noexcept {std::size_t length{};std::memcpy(&length,static_cast<unsigned char*>(input)+0x560,sizeof(length));++length;std::memcpy(static_cast<unsigned char*>(input)+0x560,&length,sizeof(length));return true;}
bool KeyWindowTest() noexcept {return true;}
std::wstring KeyTextTest(unsigned key,T::Modifiers) {return key=='A'?L"a":key=='B'?L"ö":key==VK_OEM_7?L"":L"3";}
void InputCases() {
    auto oldInsert=T::insert;auto oldTranslate=T::translate;auto oldClipboard=T::clipboard;
    T::insert=InsertTest;T::translate=TranslateTest;T::clipboard=PasteTest;T::Invalidate();
    R::mode=R::Mode::Buy;focusedField=1;T::target=1;entered.clear();translated=0;
    MSG key{};key.message=WM_KEYDOWN;key.wParam='W';
    Check(T::Handle(key,{})&&key.message==WM_NULL&&translated==1,"printable focused keys are translated once and cannot trigger a game hotkey");
    const auto character=[](wchar_t ch,unsigned repeat=1){MSG m{};m.message=WM_CHAR;m.wParam=ch;m.lParam=repeat;return T::Handle(m,{});};
    Check(character(L'W')&&character(L'ö',2),"translated characters and repeat counts are captured");T::Drain();
    Check(entered=="Wöö"&&enteredField==1,"Unicode text and repeats reach the focused native Search field");
    entered.clear();character(L'k');MSG unrelated{};unrelated.message=WM_TIMER;
    Check(!T::Message(&unrelated),"thread timers pass through the shared message hook");
    const auto oldWindow=TownVendor::ScrapRuntime::Cursor::acceptInputWindow;TownVendor::ScrapRuntime::Cursor::acceptInputWindow=OtherWindow;
    unrelated.hwnd=reinterpret_cast<HWND>(1);Check(!T::Message(&unrelated),"other native windows pass through the shared hook");TownVendor::ScrapRuntime::Cursor::acceptInputWindow=oldWindow;T::Drain();
    Check(entered=="k","unrelated window traffic cannot erase queued Market text before its UI callback");
    key.message=WM_KEYDOWN;key.wParam=VK_LEFT;Check(!T::Handle(key,{}),"native caret navigation passes through");
    key.message=WM_KEYDOWN;key.wParam=VK_BACK;Check(!T::Handle(key,{}),"native deletion passes through");
    Check(!character(127),"Ctrl+Backspace cannot insert a DEL control character into the field");
    key.message=WM_KEYDOWN;key.wParam='A';Check(!T::Handle(key,{true,false,false}),"native Ctrl+A selection passes through");
    key.message=WM_KEYDOWN;key.wParam='V';Check(T::Handle(key,{true,false,false})&&translated==2,"paste key is translated once rather than invoking a game action");
    entered.clear();character(0x16);T::Drain();Check(entered=="2 Ist  3 Mal","Unicode clipboard text uses native insertion with single-line normalization");
    entered.clear();character(0xd83d);T::Drain();Check(entered.empty(),"a lone high surrogate cannot corrupt native UTF-8");character(0xde00);T::Drain();
    Check(entered=="\xf0\x9f\x98\x80","a composed UTF-16 surrogate pair reaches the input as valid UTF-8");
    entered.clear();character(L'x');T::Invalidate();T::target=2;R::mode=R::Mode::Sell;focusedField=2;T::Drain();
    Check(entered.empty(),"queued Search text cannot leak into Asking Price after a tab/focus transition");
    character(L'2');T::Drain();Check(entered=="2"&&enteredField==2,"Asking Price receives characters only in Sell");
    entered.clear();character(L'3');R::mode=R::Mode::Own;T::Drain();Check(entered.empty(),"a disabled payment field cannot receive previously queued Sell characters");
    R::mode=R::Mode::Sell;focusedField=0;character(L'4');T::Drain();Check(entered.empty(),"native focus is rechecked at delivery");
    key.message=WM_KEYDOWN;key.wParam='F';Check(!T::Handle(key,{false,true,false}),"Alt shortcuts remain outside character routing");
    T::Invalidate();character(L'Z');T::Drain();Check(entered.empty(),"closing or invalidating Market disarms capture");
    {const auto oldKeyWindow=T::keyWindow;const auto oldKeyText=T::keyText;const auto oldSdkKeys=T::sdkKeys;
    T::keyWindow=KeyWindowTest;T::keyText=KeyTextTest;T::sdkKeys=true;T::Invalidate();entered.clear();R::mode=R::Mode::Buy;focusedField=1;
    const auto keyEvent=[](unsigned vk,bool down){Input::KeyEvent event{};event.structSize=Input::KeyEventSize;event.virtualKey=vk;event.kind=down?Input::KeyEventKind::Down:Input::KeyEventKind::Up;return T::Key(TownVendor::owner,&event,nullptr);};
    Check(keyEvent('A',true)==Input::KeyEventResult::Block,"SDK key delivery captures printable input after resolving native focus");
    Check(character(L'a'),"the corresponding legacy WM_CHAR copy is consumed");T::Drain();Check(entered=="a","SDK plus window traffic inserts a character exactly once");
    Check(keyEvent('A',false)==Input::KeyEventResult::Block&&!T::repeatKey,"owned key release clears repeat and cannot trigger a game binding");
    keyEvent('B',true);T::Drain();keyEvent('B',false);Check(entered=="aö","SDK layout text preserves Unicode");
    keyEvent(VK_CONTROL,true);keyEvent('V',true);T::Drain();keyEvent('V',false);keyEvent(VK_CONTROL,false);Check(entered=="aö2 Ist  3 Mal","SDK Ctrl+V delivers normalized Unicode clipboard text");
    Check(keyEvent(VK_LEFT,true)==Input::KeyEventResult::Continue,"SDK listener leaves native navigation available");
    keyEvent('A',true);focusedField=2;R::mode=R::Mode::Sell;keyEvent('B',true);T::Drain();Check(entered=="aö2 Ist  3 Malö"&&enteredField==2,"focus changes discard pending text and reset repeat before routing the new field");
    T::Invalidate();Check(!T::repeatKey&&!T::deadKey&&std::none_of(T::ownedKeys.begin(),T::ownedKeys.end(),[](bool v){return v;}),"closing resets composition and keyboard ownership");
    T::keyWindow=oldKeyWindow;T::keyText=oldKeyText;T::sdkKeys=oldSdkKeys;}
    // Exercise the real read-only tree/layout resolver against bounded fixtures.
    std::vector<unsigned char> hostImage(0x3440180);const auto previousBase=TownVendor::imageBase;TownVendor::imageBase=reinterpret_cast<std::uintptr_t>(hostImage.data());
    std::array<unsigned char,0x90> manager{},root{};std::array<unsigned char,0x800> input{};
    void* roots[]{root.data()};void* inputs[]{input.data()};
    const auto put=[](auto& object,std::size_t offset,const auto& value){std::memcpy(object.data()+offset,&value,sizeof(value));};
    const char* panelName="madmike-town-vendor/Market";const char* fieldName="search";
    void* managerPointer=manager.data();void* rootPointer=root.data();auto* rootArray=roots;auto* inputArray=inputs;const std::size_t one=1;
    put(manager,0x58,rootArray);put(manager,0x60,one);put(root,0x30,managerPointer);put(root,8,panelName);put(root,0x10,std::strlen(panelName));root[0x50]=1;
    put(root,0x58,inputArray);put(root,0x60,one);put(input,0x30,rootPointer);put(input,8,fieldName);put(input,0x10,std::strlen(fieldName));
    const auto vtable=TownVendor::imageBase+0x1d77a60;put(input,0,vtable);input[0x50]=input[0x51]=1;
    const Widgets::Rect bounds{125,273,1345,65};put(input,0x70,bounds);const unsigned maximum=64,a=1,b=3;const std::size_t length=5;
    put(input,0x780,maximum);put(input,0x560,length);put(input,0x6a8,a);put(input,0x6ac,b);
    auto** slot=TownVendor::At<void**>(0x3440170);void* previous=*slot;*slot=manager.data();std::size_t available{};
    Check(T::NativeInput(1,available)==input.data()&&available==61,"native insertion validates the named owned input and accounts for selected bytes");
    {const auto oldNative=T::nativeInsert;const auto oldValidated=T::validated;T::validated=true;focusedField=1;R::mode=R::Mode::Buy;
    T::nativeInsert=NativeRejectTest;Check(!T::Insert(1,"a"),"a native helper that returns without editing the field is reported as rejected input");
    T::nativeInsert=NativeAcceptTest;Check(T::Insert(1,"a"),"accepted native insertion is confirmed by a real text-length change");
    T::nativeInsert=oldNative;T::validated=oldValidated;put(input,0x560,length);}
    input[0x51]=0;Check(!T::NativeInput(1,available),"disabled native inputs fail closed");input[0x51]=1;
    const unsigned invalid=6;put(input,0x6ac,invalid);Check(!T::NativeInput(1,available),"out-of-bounds native selections fail closed");put(input,0x6ac,b);
    void* foreign=nullptr;put(input,0x30,foreign);Check(!T::NativeInput(1,available),"a child with a foreign parent cannot be edited");
    *slot=previous;TownVendor::imageBase=previousBase;T::insert=oldInsert;T::translate=oldTranslate;T::clipboard=oldClipboard;T::Invalidate();focusedField=0;R::mode=R::Mode::Buy;
}
