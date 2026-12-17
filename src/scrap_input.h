#pragma once
// Included inside Cursor. Own only the cancelling press/release, on the SDK
// UI callback's foreground game-window thread. Always preserve the hook chain.
std::atomic<HHOOK> inputHook{};
std::atomic<HWND> inputWindow{};
std::atomic<DWORD> inputThread{};
std::atomic_bool cancellingRight{};
bool InputWindow(HWND window) noexcept {
    const auto host=inputWindow.load();DWORD process{};
    return host&&window&&IsWindow(host)&&IsWindowVisible(host)
        &&GetAncestor(window,GA_ROOT)==host&&GetAncestor(GetForegroundWindow(),GA_ROOT)==host
        &&GetWindowThreadProcessId(host,&process)==inputThread.load()&&process==GetCurrentProcessId();
}
bool (*acceptInputWindow)(HWND) noexcept=InputWindow;
bool ConsumeRight(MSG* message) noexcept {
    if(message&&message->hwnd==inputWindow.load()
        &&(message->message==WM_KILLFOCUS||(message->message==WM_ACTIVATEAPP&&!message->wParam))) {
        Disarm();cancellingRight.store(false);return false;
    }
    if(!message||!acceptInputWindow(message->hwnd))return false;
    const bool down=message->message==WM_RBUTTONDOWN||message->message==WM_RBUTTONDBLCLK;
    const bool up=message->message==WM_RBUTTONUP;
    if(down) {
        if(!cancellingRight.load()&&(!armed.load()||!installed.load()||!ready.load()||!open.load()
            ||!gameActive.load()||!offline||!offline()))return false;
        Disarm();cancellingRight.store(true);
    } else if(!up||!cancellingRight.exchange(false))return false;
    message->message=WM_NULL;message->wParam=0;message->lParam=0;return true;
}
bool InterceptRight(int code,WPARAM removed,MSG* message) noexcept {
    return code==HC_ACTION&&removed==PM_REMOVE&&ConsumeRight(message);
}
// Optional owned Market text routing shares this hook and preserves its chain.
bool (*marketTextMessage)(MSG*) noexcept{};
LRESULT CALLBACK InputMessages(int code,WPARAM removed,LPARAM pointer) noexcept {
    InterceptRight(code,removed,reinterpret_cast<MSG*>(pointer));
    if(code==HC_ACTION&&removed==PM_REMOVE&&pointer&&marketTextMessage)marketTextMessage(reinterpret_cast<MSG*>(pointer));
    return CallNextHookEx(inputHook.load(),code,removed,pointer);
}
void CloseInput() noexcept {
    if(const auto hook=inputHook.exchange(nullptr))UnhookWindowsHookEx(hook);
    inputWindow.store(nullptr);inputThread.store(0);cancellingRight.store(false);
}
bool OpenInput() noexcept {
    const auto window=GetAncestor(GetForegroundWindow(),GA_ROOT);DWORD process{};
    const auto thread=GetWindowThreadProcessId(window,&process);
    if(!window||!IsWindowVisible(window)||process!=GetCurrentProcessId()||thread!=GetCurrentThreadId())return false;
    if(inputHook.load())return inputWindow.load()==window&&inputThread.load()==thread;
    inputWindow.store(window);inputThread.store(thread);cancellingRight.store(false);
    const auto hook=SetWindowsHookExW(WH_GETMESSAGE,InputMessages,nullptr,thread);
    if(!hook){CloseInput();return false;}
    inputHook.store(hook);return true;
}
bool (*startInput)() noexcept=OpenInput;
void (*stopInput)() noexcept=CloseInput;
