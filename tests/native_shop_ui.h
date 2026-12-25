#pragma once
namespace NativeShopUiTest {
using WR=D2RL::Widgets::Result;
inline std::array<std::string,4> labels{"Armor","Weapons","Weapons","Misc"};
inline bool missingPanel{},missingTabs{};
inline unsigned lookups{};
inline std::array<D2RL::Widgets::Rect,2> rects{{{169,1277,110,110},{169,1277,110,110}}};
inline std::array<D2RL::Widgets::State,2> states{{{true,true,false},{true,true,false}}};
inline WR __cdecl Panel(const D2RL::PluginContext*,const char*,D2RL::Widgets::WidgetHandle* out) noexcept {++lookups;if(missingPanel)return WR::NotFound;*out=1;return WR::Success;}
inline WR __cdecl Find(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle,const char* name,D2RL::Widgets::WidgetHandle* out) noexcept {
 const std::string_view t(name);if(t=="tabs"){if(missingTabs)return WR::NotFound;*out=2;}
 else if(t=="button_refresh")*out=20;else if(t=="D2RLoaderRefreshStock")*out=21;
 else if(t.size()==5&&t.starts_with("Text")&&t[4]>='0'&&t[4]<='3')*out=10+unsigned(t[4]-'0');else return WR::NotFound;return WR::Success;
}
inline WR __cdecl Get(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,char* out,unsigned capacity,unsigned*) noexcept {if(id<10||id>13||capacity<=labels[id-10].size())return WR::InvalidArgument;std::memcpy(out,labels[id-10].c_str(),labels[id-10].size()+1);return WR::Success;}
inline WR __cdecl Set(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,const char* text) noexcept {if(id>=10&&id<=13)labels[id-10]=text;return WR::Success;}
inline WR __cdecl Visible(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,bool v) noexcept {if(id>=20&&id<=21)states[id-20].visible=v;return WR::Success;}
inline WR __cdecl Enabled(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,bool v) noexcept {if(id>=20&&id<=21)states[id-20].enabled=v;return WR::Success;}
inline WR __cdecl State(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,D2RL::Widgets::State* out) noexcept {if(id<20||id>21)return WR::NotFound;*out=states[id-20];return WR::Success;}
inline WR __cdecl GetRect(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,D2RL::Widgets::Rect* out) noexcept {if(id<20||id>21)return WR::NotFound;*out=rects[id-20];return WR::Success;}
inline WR __cdecl SetRect(const D2RL::PluginContext*,D2RL::Widgets::WidgetHandle id,const D2RL::Widgets::Rect* v) noexcept {if(id<20||id>21)return WR::NotFound;rects[id-20]=*v;return WR::Success;}
inline void Run(void*) {
 using namespace TownVendor;D2RL::WidgetService service{};service.serviceSize=D2RL::WidgetServiceSize;service.serviceVersion=1;
 service.findPanel=Panel;service.findWidget=Find;service.getText=Get;service.setText=Set;service.getWidgetRect=GetRect;service.setWidgetRect=SetRect;service.setWidgetVisible=Visible;service.setWidgetEnabled=Enabled;service.getWidgetState=State;widgets=&service;originalClass=Class;
 gameActive=true;*At<unsigned*>(0x2a48760)=1;*At<unsigned*>(0x2a486a4)=2;*At<unsigned*>(0x2a4875c)=merchant.id;
 Check(PanelNpcClass(&merchant,"fixture",1)==147&&queued,"owned native shop queues UI configuration");
 missingPanel=true;queued=nullptr;ApplyCaptions(owner,nullptr);Check(queued&&captionsPending.load(),"late panel creation retains one queued retry");missingPanel=false;
 missingTabs=true;queued=nullptr;ApplyCaptions(owner,nullptr);Check(queued&&captionsPending.load(),"late tab creation retains the retry");missingTabs=false;queued(owner,nullptr);
 Check(labels==std::array<std::string,4>{"Runes/Gems","Gear","","Misc"}&&captionsApplied.load(),"configured production categories are shown for the Curator");
 Check(!states[0].visible&&!states[0].enabled&&!states[1].visible&&!states[1].enabled&&rects[0].width==0&&rects[1].height==0,"Curator suppresses native refresh rendering and hitboxes while retaining original dimensions");
 // Simulate the loader restoring visible/active flags after our callback.
 states={{{true,true,false},{true,true,false}}};queued(owner,nullptr);
 Check(rects[0].width==0&&rects[1].height==0&&!states[1].enabled,"loader re-enabling a control cannot revive its hitbox under the stock switch");
 *At<unsigned*>(0x2a486a4)=0;queued=nullptr;ApplyCaptions(owner,nullptr);Check(queued&&captionsPending.load()&&!captionsApplied.load(),"rejected transaction keeps retrying after leaving normal shop mode");
 *At<unsigned*>(0x2a486a4)=2;queued(owner,nullptr);Check(captionsApplied.load()&&labels[0]=="Runes/Gems","categories return without reopening the shop");
 labels={"Armor","Weapons","Weapons","Misc"};*At<unsigned*>(0x2a4875c)=gheed.id;states={{{true,true,false},{false,false,false}}};rects[1]={234,1277,120,0};queued(owner,nullptr);
 Check(labels==std::array<std::string,4>{"Armor","Weapons","Weapons","Misc"}&&!captionsApplied.load(),"other vendors retain their own captions");Check(states[0].visible&&states[1].visible&&rects[0].width==110&&rects[1].height==110&&rects[1].width==120&&rects[1].x==234,"another vendor restores the suppressed control without changing newly configured geometry");
 *At<unsigned*>(0x2a4875c)=merchant.id;states={{{true,true,false},{true,true,false}}};rects={{{169,1277,110,110},{169,1277,110,110}}};ApplyCaptions(owner,nullptr);
 Check(!states[0].visible&&!states[1].enabled,"reopening Curator hides both refresh controls again");
 labels={"Armor","Weapons","","Misc"};*At<unsigned*>(0x2a4875c)=gheed.id;rects[1]={300,1270,120,105};states[1]={true,false,false};const auto foreignLookups=lookups;ApplyCaptions(owner,nullptr);
 Check(states[0].visible&&states[0].enabled&&states[1].visible&&!states[1].enabled&&rects[0].width==110&&rects[1].height==105&&rects[1].width==120,"fresh native geometry and disabled state supersede the Curator snapshot when changing shops");
 Check(lookups>foreignLookups&&labels==std::array<std::string,4>{"Armor","Weapons","","Misc"},"restoring refresh state never rewrites another vendor captions");
 labels={"","Weapons","","Misc"};ApplyCaptions(owner,nullptr);Check(labels==std::array<std::string,4>{"","Weapons","","Misc"},"Akara-style tab captions cannot inherit a Curator or Gheed snapshot");
 gameActive=false;ApplyCaptions(owner,nullptr);Check(!captionsPending.load(),"UI retries end when the game closes");gameActive=true;
 *At<unsigned*>(0x2a4875c)=0;const auto before=lookups;ApplyCaptions(owner,nullptr);Check(lookups==before&&captionsPending.load(),"inactive shop skips SDK widget lookups while maintaining lifecycle retry");
 widgets=nullptr;queued=nullptr;*At<unsigned*>(0x2a4875c)=merchant.id;
}
}
