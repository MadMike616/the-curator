#pragma once

// Execute the selected captured callback in this test process only. Native
// dependencies are replaced by test doubles; no game process is opened.
namespace NativeTradeTest {
inline unsigned opcode{},action{},npcId{},panel{},panelFlag{};
inline void __fastcall Send(unsigned char op,unsigned mode,unsigned id) noexcept {
    opcode=op;action=mode;npcId=id;
}
inline void __fastcall Open(unsigned id,unsigned flag) noexcept {panel=id;panelFlag=flag;}
inline void* __fastcall Inventory(void*,const char*,unsigned) noexcept {return &player;}
inline unsigned __fastcall PlayerId() noexcept {return player.id;}
inline void* __fastcall Player(unsigned) noexcept {return &player;}

inline void Run() {
    using namespace TownVendor;
    constexpr std::size_t size=0x2a49000;
    auto* memory=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    Check(memory!=nullptr,"allocate isolated native callback fixture");
    const auto previousBase=imageBase;
    imageBase=reinterpret_cast<std::uintptr_t>(memory);
    std::memcpy(memory+Native::TradeActionRva,Native::TradeAction.data(),Native::TradeAction.size());
    auto executable=[&](std::uintptr_t rva) {
        DWORD old{};
        Check(VirtualProtect(memory+(rva&~std::uintptr_t{0xfff}),0x1000,PAGE_EXECUTE_READ,&old)!=0,"protect synthetic native code");
    };
    auto stub=[&](std::uintptr_t rva,auto target) {
        unsigned char code[]{0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
        const auto address=reinterpret_cast<std::uintptr_t>(target);
        std::memcpy(code+2,&address,sizeof(address));std::memcpy(memory+rva,code,sizeof(code));
    };
    stub(0x9a5d0,Unit);stub(0x34a360,Inventory);stub(0xcd7c0,Open);
    stub(0xec730,Send);stub(0x8b2d0,PlayerId);stub(0x9a480,Player);
    for(auto rva:{0x9a5d0u,0x34a360u,0xcd7c0u,0xec730u,0x8b2d0u})executable(rva);
    executable(Native::TradeActionRva);
    Check(FlushInstructionCache(GetCurrentProcess(),memory,size)!=0,"flush synthetic native callback code");
    *At<unsigned*>(0x2a4875c)=merchant.id;
    *At<unsigned*>(0x2a48808)=1; // Verify normal Trade clears gambling mode.
    Check(At<ActionFn>(Native::TradeActionRva)(),"captured native Trade callback succeeds");
    Check(opcode==0x38&&action==1&&npcId==merchant.id,"native Trade sends normal-store action, never gamble action 2");
    Check(panel==0xb&&panelFlag==0&&*At<unsigned*>(0x2a48808)==0,"native Trade opens the normal shop with gambling mode off");
    Check(*At<void**>(0x2a48828)==&player,"native Trade preserves player inventory setup");
    imageBase=previousBase;
    Check(VirtualFree(memory,0,MEM_RELEASE)!=0,"release synthetic callback fixture");
}
}
