"""Generate reviewed native witnesses from the retained loader 1.4.1 image."""
from pathlib import Path
import argparse
import hashlib
import json

p=argparse.ArgumentParser()
p.add_argument('--capture',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
raw=a.capture.read_bytes()
if hashlib.sha256(raw).hexdigest()!='7a7a887eb7f49d0731030a94963d27d6a8da2043232efeb9e584866cd7ce53ba':
    raise ValueError('Unreviewed native capture')
sites=[('Services',0x3971a0,0x35),('BuildMenu',0x1147a0,0x644),
       ('FillCall',0x540949,0x20),('GenerateItem',0x540ea0,0x542),
       ('FindClient',0x9a5d0,0x30),('GetClass',0x349860,0x2e),('GetBank',0x34a0e0,0x2f),
       ('GetRecord',0x502b70,0xaa),('ReadStat',0x2f5020,0x93),
       ('MenuPosition',0x114e20,0x30),('CreateMenu',0x1e90e0,0x150),
       ('AddMenuEntry',0x1e9030,0xb0),('TradeAction',0x112f30,0xe6),('CancelAction',0x112c30,0x46),
       ('Offline',0x8d4b0,0xb),('MonstatsLayout',0x976e0,0x97),
       ('Session',0x502f60,0x108),('StockRecordLayout',0x53ca24,0x58),
       ('MonsterNameLayout',0x9a412,0x11),('Descriptors',0x3de0e0,0x319),
       ('PresetNodeLayout',0x360bf0,0x8f),('RoomLevel',0x360fc0,0xe),
       ('PresetMapTransfer',0x3de5fa,0xaf),('TradeRegistration',0x36119,0x2b),
       ('ItemStorePage',0x372c10,0x79),('VendorModeClass',0x24125f,0x17),
       ('VendorTabClass',0x2414e0,0x17),('FreeGridEntry',0x3865b0,0x50)]
sites += [('ClearStock',0x502f00,0x5f),('SendShopCommand',0xec730,0x30)]
sites += [('NpcThink',0x5c1e80,0x260),('NpcInteractCount',0x5448b0,0xeb),('NpcIdle',0x4a6d10,0x9e)]
sites += [('PermanentStock',0x38c7d0,0xf2),('PermanentClient',0x240f3a,0x27),('PermanentPurchase',0x53e43a,0x44)]
testing_sites=[('TransactionPrice',0x36f0c0,0x65),('PriceClientBuy',0x10cdf7,0x77),('PriceServerBuy',0x53d983,0x5b)]
scrap_sites=[('GridBindPlayer',0x2aab40,0xa2),('GridWidgetLayout',0x2c344c,0x83),('WidgetIdentityLayout',0x854710,0x8a)]
out=['#pragma once','#include <array>','#include <span>','#include <cstdint>',
     'namespace TownVendor::Native {',
     'constexpr unsigned Digit(char c) { return c<=\'9\'?unsigned(c-\'0\'):unsigned(c-\'a\'+10); }',
     'template<std::size_t N> constexpr auto Hex(const char (&s)[N]) {',
     ' std::array<unsigned char,(N-1)/2> a{}; for(std::size_t i=0;i<a.size();++i) a[i]=static_cast<unsigned char>((Digit(s[2*i])<<4)|Digit(s[2*i+1])); return a; }',
     'struct Guard { std::uintptr_t rva; std::span<const unsigned char> bytes; };']
for name,rva,size in sites+testing_sites+scrap_sites:
    out.append(f'inline constexpr auto {name}=Hex("{raw[rva-0x1000:rva-0x1000+size].hex()}");')
out+=['inline constexpr Guard Guards[]{']+[f' {{0x{r:x},{n}}},' for n,r,_ in sites]+['};',
       'inline constexpr std::uintptr_t ServicesRva=0x3971a0,MenuRva=0x1147a0,StockCallRva=0x540960,TradeActionRva=0x112f30,PageCallRva=0x5411bf;',
       'inline constexpr auto ServiceEntry=Hex("'+raw[0x3971a0-0x1000:0x3971aa-0x1000].hex()+'");',
       'inline constexpr auto MenuEntry=Hex("'+raw[0x1147a0-0x1000:0x1147b7-0x1000].hex()+'");',
       'inline constexpr auto DescriptorEntry=Hex("'+raw[0x3de0e0-0x1000:0x3de0f7-0x1000].hex()+'");',
       'inline constexpr auto StockCall=Hex("'+raw[0x540960-0x1000:0x540965-0x1000].hex()+'");',
       'inline constexpr auto PageCall=Hex("'+raw[0x5411bf-0x1000:0x5411c4-0x1000].hex()+'");','}']
out[-1:-1]=[f'inline constexpr auto {name}=Hex("'+raw[rva-0x1000:rva-0x1000+5].hex()+'");'
    for name,rva in [('ModeClassCall',0x241271),('TabClassCall',0x2414f2),('OverflowCall',0x54128f)]]
out[-1:-1]=['inline constexpr auto SessionEntry=Hex("'+raw[0x502f60-0x1000:0x502f77-0x1000].hex()+'");']
out[-1:-1]=['inline constexpr std::uintptr_t NpcThinkRva=0x5c1e80;',
    'inline constexpr auto NpcThinkEntry=Hex("'+raw[0x5c1e80-0x1000:0x5c1e8a-0x1000].hex()+'");']
out[-1:-1]=['inline constexpr std::uintptr_t PriceRva=0x36f0c0;',
    'inline constexpr auto PriceEntry=Hex("'+raw[0x36f0c0-0x1000:0x36f0d4-0x1000].hex()+'");']
out[-1:-1]=['inline constexpr std::uintptr_t PermanentRva=0x38c7d0;',
    'inline constexpr auto PermanentEntry=Hex("'+raw[0x38c7d0-0x1000:0x38c7df-0x1000].hex()+'");']
out[-1:-1]=['inline constexpr Guard TestingGuards[]{']+[f' {{0x{r:x},{n}}},' for n,r,_ in testing_sites]+['};']
out[-1:-1]=['inline constexpr Guard ScrapGuards[]{']+[f' {{0x{r:x},{n}}},' for n,r,_ in scrap_sites]+['};',
    'inline constexpr std::uintptr_t GridBindRva=0x2aab40,GridVtableRva=0x1cf3800;',
    'inline constexpr auto GridBindEntry=Hex("'+raw[0x2aab40-0x1000:0x2aab4a-0x1000].hex()+'");']
a.output.parent.mkdir(parents=True,exist_ok=True)
a.output.write_text('\n'.join(out)+'\n')
print(json.dumps({'base_witnesses':len(sites),'testing_price_witnesses':len(testing_sites),'scrap_witnesses':len(scrap_sites),'testing_hooks_with_scrap':13,'shipping_hooks_with_scrap':11}))
