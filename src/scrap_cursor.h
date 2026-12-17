#pragma once
// Included inside ScrapRuntime. Native calls are admitted by CursorGuards.
namespace Cursor {
struct Sprite {void* hd{};void* legacy{};};
static_assert(sizeof(Sprite)==16);
using LoadFn=void(__fastcall*)(Sprite*,const char*,bool) noexcept;
using ReleaseFn=void(__fastcall*)(Sprite*) noexcept;
using FramesFn=int(__fastcall*)(Sprite*) noexcept;
using DrawFn=void(__fastcall*)(Sprite*,const Cell*,const void*,float) noexcept;
using HandFn=void(__fastcall*)(Cell) noexcept;
using ModeFn=int(__fastcall*)() noexcept;
using HeldFn=void*(__fastcall*)() noexcept;
using HdFn=bool(__fastcall*)() noexcept;
std::atomic_bool available{},armed{};
std::atomic_uint64_t ticket{1};
Sprite sprite;
LoadFn load{};ReleaseFn release{};FramesFn frames{};DrawFn draw{};ModeFn mode{};HeldFn held{};HdFn hd{};
std::atomic<HandFn> nextHand{};
thread_local bool painting{};
void Disarm() noexcept {if(armed.exchange(false))ticket.fetch_add(1);}
#include "scrap_input.h"
void Stop() noexcept {Disarm();stopInput();}
void Reset() noexcept {Stop();if(release&&(sprite.hd||sprite.legacy))release(&sprite);sprite={};}
bool Load() noexcept {
    unsigned char hardware{};
    if(!available.load()||!load||!frames||!mode||!held||!hd||!hd()||held()||(mode()!=0&&mode()!=1)
        ||!Read(At<void*>(0x22be170),0,hardware)||hardware>1)return false;
    if(!sprite.hd&&!sprite.legacy)load(&sprite,"PANEL\\d2rloader\\madmike-town-vendor\\scrap_cursor",true);
    return sprite.hd&&frames(&sprite)>0&&startInput();
}
int __fastcall Frames(Sprite* normal) noexcept {return frames?frames(painting?&sprite:normal):0;}
void __fastcall Draw(Sprite* normal,const Cell* point,const void* style,float scale) noexcept {
    if(!draw)return;
    // Anchor the hammer's striking face, rather than its transparent top-left
    // corner, at the real pointer. Only drawing moves; native hit-testing stays.
    if(painting&&point&&std::isfinite(scale)&&scale>0&&scale<=8) {
        const Cell aligned{point->x-static_cast<int>(std::lround(16*scale)),point->y-static_cast<int>(std::lround(42*scale))};
        draw(&sprite,&aligned,style,scale);
    } else draw(painting?&sprite:normal,point,style,scale);
}
void __fastcall Hand(Cell point) noexcept {
    const auto next=nextHand.load();if(!next)return;
    if(armed.load()&&(!hd||!hd()))Disarm(); // No invisible target after switching to legacy graphics.
    unsigned char hardware{};
    if(!armed.load()||!available.load()||!installed.load()||!ready.load()||!open.load()||!gameActive.load()
        ||!offline||!offline()||!held||held()||!mode||(mode()!=0&&mode()!=1)
        ||(!sprite.hd&&!sprite.legacy)||!Read(At<void*>(0x22be170),0,hardware)||hardware>1) {
        next(point);return;
    }
    // Render only: do not change the game's cursor mode, held item or input.
    // Temporarily use the software branch so the private sprite works even
    // when the user normally selects a hardware cursor. Restore on every exit.
    struct Scope {
        unsigned char previous;bool nested;
        Scope(unsigned char p) noexcept:previous(p),nested(painting){painting=true;*At<unsigned char*>(0x22be170)=0;}
        ~Scope(){*At<unsigned char*>(0x22be170)=previous;painting=nested;}
    } scope(hardware);
    next(point);
}
void Bind() noexcept {
    load=At<LoadFn>(0x858990);release=At<ReleaseFn>(0x858a60);frames=At<FramesFn>(0x858760);draw=At<DrawFn>(0x858510);
    mode=At<ModeFn>(0x14f210);held=At<HeldFn>(0x14f1e0);hd=At<HdFn>(0x846210);
}
}
