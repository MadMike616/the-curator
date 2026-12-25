#pragma once
inline unsigned cachedPreviewCalls{};
inline Items::Result __cdecl CachedPreview(const PluginContext*,const Items::ItemPreviewSpec*,char* out,unsigned capacity,unsigned*) noexcept {++cachedPreviewCalls;if(capacity<8)return Items::Result::BufferTooSmall;std::memcpy(out,"Preview",8);return Items::Result::Success;}
inline void SnapshotRegression() {
    using namespace TownVendor;
    auto old=R::offerSnapshots;const auto next=R::nextSnapshot;R::offerSnapshots={};R::nextSnapshot=0;
    Market::Listing listing;listing.id=17;listing.entry="fixture";listing.item={0x20706163,4,8,9,-1,1};
    R::Row row;row.item=Item(1,"cap",Items::ItemContainer::CustomPage,11);row.item.maximumDurability=24;row.item.durability=7;
    row.previewValid=true;row.preview.structSize=Items::ItemPreviewSpecSize;row.preview.code=row.item.code;row.previewStats={{17,0,15}};row.graphic=3;
    R::SaveSnapshot(listing,row);R::Row copied;copied.price="new price";
    Check(R::RestoreSnapshot(listing,copied)&&!copied.item.handle&&copied.item.durability==7&&copied.previewStats[0].value==15&&copied.graphic==3&&copied.price=="new price","unchanged offers reuse exact immutable appearance and wear without a native handle or stale payment");
    ++listing.seed;Check(!R::RestoreSnapshot(listing,copied),"changed native roll identity cannot reuse an old display snapshot");--listing.seed;
    const auto session=R::epoch.load();++R::epoch;Check(!R::RestoreSnapshot(listing,copied),"closed/reopened Market sessions cannot reuse a native snapshot");R::epoch=session;
    for(unsigned i=0;i<80;++i){listing.id=100+i;R::SaveSnapshot(listing,row);}
    listing.id=17;Check(!R::RestoreSnapshot(listing,copied)&&R::offerSnapshots.size()==8,"browsing many pages retains only eight bounded value snapshots");
    const auto sid=stringId;const auto st=stringText;stringId=UiStringId;stringText=UiStringText;
    const auto name=MarketDisplay::Tag('4')+std::string("Example\n")+MarketDisplay::Tag('0')+"Defense: 20";
    const auto formatted=R::DurabilityTooltip(row,name);
    Check(formatted.find("Durability: 7 of 24")!=std::string::npos&&MarketDisplay::Name(formatted)=="Example","durability uses captured current/maximum values while retaining the colored item name");
    Check(formatted.find("Defense: 20")<formatted.find("Durability:"),"durability follows the defense attribute, not the item name");
    const std::vector<std::string> attributes{"Defense: %d","Defense: (%d-%d)","One-Hand Damage: %d to %d","Two-Hand Damage: %d to %d","Chance to Block: %d%%","Smite Damage: %d to %d"};
    const auto white=MarketDisplay::Tag('0'),blue=MarketDisplay::Tag('3'),gold=MarketDisplay::Tag('4');
    const auto armor=gold+"Counterweight (95)\n"+white+"Mirrored Boots\n"+gold+"'SolBerPul'\n"+white+"Defense: "+blue+"214\n"+white+"Required Strength: 163\nRequired Level: 63\n"+blue+"+264% Enhanced Defense";
    const auto armorWear=MarketDisplay::PlaceDurability(armor,"Durability: 16 of 18",attributes,"Durability: %i of %i");
    Check(armorWear.find("214")<armorWear.find("Durability: 16 of 18")&&armorWear.find("Durability: 16 of 18")<armorWear.find("Required Strength"),"runeword durability stays below colored defense and above requirements");
    const auto shield=gold+"Shield\n"+white+"Defense: 40\nChance to Block: 65%\nSmite Damage: 12 to 34\n(Paladin Only)\nRequired Level: 10";
    const auto shieldWear=MarketDisplay::PlaceDurability(shield,"Durability: 2 of 9",attributes,"Durability: %i of %i");
    Check(shieldWear.find("Smite Damage: 12 to 34")<shieldWear.find("Durability: 2 of 9")&&shieldWear.find("Durability: 2 of 9")<shieldWear.find("(Paladin Only)"),"shield durability follows all combat headers and precedes class restrictions");
    const auto weapon=gold+"Sword\n"+white+"One-Hand Damage: 5 to 9\nTwo-Hand Damage: 12 to 30\nRequired Level: 5\n"+blue+"Defense: 99";
    const auto weaponWear=MarketDisplay::PlaceDurability(weapon,"Durability: 4 of 8",attributes,"");
    Check(weaponWear.find("Two-Hand Damage: 12 to 30")<weaponWear.find("Durability: 4 of 8")&&weaponWear.find("Durability: 4 of 8")<weaponWear.find("Required Level"),"weapons place durability after both damage modes and ignore blue properties");
    const auto foreign=gold+"Handschuhe\n"+white+"Verteidigung: 48\nBenötigte Stufe: 18";
    const auto foreignWear=MarketDisplay::PlaceDurability(foreign,"Haltbarkeit: 14 von 14",{"Verteidigung: %1$d"},"Haltbarkeit: %i von %i");
    Check(foreignWear.find("48")<foreignWear.find("Haltbarkeit:")&&foreignWear.find("Haltbarkeit:")<foreignWear.find("Benötigte"),"localized native formats and positional numeric placeholders set attribute order");
    Check(MarketDisplay::PlaceDurability(shieldWear,"Durability: 2 of 9",attributes,"Durability: %i of %i")==shieldWear,"an existing native durability line is not duplicated");
    Check(MarketDisplay::PlaceDurability("Unknown\nLayout","Durability: 1 of 2",attributes,"")=="Unknown\nLayout","unrecognized tooltips are preserved without guessing an attribute position");
    row.item.stateFlags|=Items::ItemStateEthereal;Check(R::DurabilityTooltip(row,name).find("7 of 24")!=std::string::npos,"ethereal equipment retains its real remaining durability");
    row.previewStats.push_back({152,0,1});Check(R::DurabilityTooltip(row,name)==name,"indestructible items do not display a misleading wear counter");row.previewStats.pop_back();
    row.item.maximumDurability=0;Check(R::DurabilityTooltip(row,name)==name,"jewelry and other items without durability gain no fake line");
    row.item.maximumDurability=24;row.randomJewels=true;Check(R::DurabilityTooltip(row,"Random Jewels")=="Random Jewels","Random Jewels hover remains label-only");
    const auto oldItems=R::items;auto priorCache=R::previewCache;ItemService service{};service.getItemPreviewTooltip=CachedPreview;R::items=&service;R::previewCache={};cachedPreviewCalls=0;
    R::OrdinaryTooltip(row,false,0);R::OrdinaryTooltip(row,false,0);Check(cachedPreviewCalls==1,"repeated value tooltips reuse their immutable native formatting");
    R::OrdinaryTooltip(row,true,0);R::OrdinaryTooltip(row,true,0);R::OrdinaryTooltip(row,false,0);Check(cachedPreviewCalls==2,"value and range variants are each formatted only once");
    ++row.previewStats[0].value;R::OrdinaryTooltip(row,false,0);Check(cachedPreviewCalls==3,"a changed captured modifier invalidates the displayed tooltip");R::items=oldItems;R::previewCache=std::move(priorCache);
    stringId=sid;stringText=st;R::offerSnapshots=std::move(old);R::nextSnapshot=next;
}

inline unsigned repairCalls{},repairFault{};
inline Items::Result __cdecl RepairEdit(const PluginContext*,PlayerHandle,ItemHandle handle,const Items::ItemEdit* edit) noexcept {
    ++repairCalls;Check(edit->structSize==Items::ItemEditSize&&edit->fields==static_cast<unsigned>(Items::EditField::Durability)&&!edit->flags&&!edit->stateFlags&&!edit->quantity&&!edit->itemLevel&&!edit->socketCount,"offer repair requests only current durability through the public SDK");
    if(repairFault==1)return Items::Result::Busy;
    for(auto& item:world)if(item.handle==handle){item.durability=static_cast<int>(edit->durability);if(repairFault==2)--item.durability;if(repairFault==3)++item.maximumDurability;if(repairFault==4)++item.itemSeed;return Items::Result::Success;}
    return Items::Result::StaleHandle;
}
inline void RepairRegression() {
    using namespace TownVendor;const auto prior=R::items;const auto priorIndex=R::stockIndex.load();auto priorWorld=world;R::stockIndex=11;
    ItemService service{};service.editItem=RepairEdit;service.getItemInfo=Get;R::items=&service;repairCalls=repairFault=0;
    auto item=Item(1,"cap",Items::ItemContainer::CustomPage,11);item.maximumDurability=24;item.durability=7;item.socketCount=3;item.stateFlags=Items::ItemStateIdentified|Items::ItemStateEthereal;world={item};
    const auto fixed=R::FullyRepaired(1,item);
    Check(fixed.durability==24&&fixed.maximumDurability==24&&R::Fingerprint(fixed)==R::Fingerprint(item)&&fixed.stateFlags==item.stateFlags&&fixed.socketCount==3&&repairCalls==1,"ethereal socketed offers are repaired without altering maximum wear, seeds, quality, state or sockets");
    Check(R::FullyRepaired(1,fixed).durability==24&&repairCalls==1,"already repaired offers require no repeated native edit");
    item.durability=0;world={item};Check(R::FullyRepaired(1,item).durability==24,"broken generated offers receive full current durability");
    for(unsigned fault=1;fault<=4;++fault){repairFault=fault;world={item};bool refused=false;try{R::FullyRepaired(1,item);}catch(const std::runtime_error&){refused=true;}Check(refused,"failed, partial, maximum-changing or identity-changing edits reject the offer before purchase");}
    repairFault=0;const auto calls=repairCalls;item.maximumDurability=0;item.durability=0;world={item};Check(R::FullyRepaired(1,item).maximumDurability==0&&repairCalls==calls,"items without durability acquire no invented wear stat or edit");
    item.maximumDurability=24;item.durability=7;
    for(const auto container:{Items::ItemContainer::Inventory,Items::ItemContainer::Equipment}){item.container=container;world={item};bool refused=false;try{R::FullyRepaired(1,item);}catch(...){refused=true;}Check(refused&&repairCalls==calls,"player inventory/equipped items cannot be repaired through the offer path");}
    item.container=Items::ItemContainer::CustomPage;item.inventoryPage=12;world={item};bool refused=false;try{R::FullyRepaired(1,item);}catch(...){refused=true;}Check(refused&&repairCalls==calls,"sale escrow and foreign pages cannot be repaired through the offer path");
    item.inventoryPage=11;item.durability=25;world={item};refused=false;try{R::FullyRepaired(1,item);}catch(...){refused=true;}Check(refused&&repairCalls==calls,"invalid wear values reject before editing");
    R::items=prior;R::stockIndex=priorIndex;world=std::move(priorWorld);
}
