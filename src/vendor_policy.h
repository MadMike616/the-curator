#pragma once
#include "version_info.h"
#include <array>
#include <cstdint>
#include <cstring>

namespace TownVendor {
inline constexpr char NpcId[]="madmike_test_merchant";
inline constexpr std::array<const char*,5> NpcIds{NpcId,"madmike_test_merchant_act2","madmike_test_merchant_act3","madmike_test_merchant_act4","madmike_test_merchant_act5"};
inline constexpr char NpcNameKey[]="MadMikeTestMerchantName";
inline constexpr char Version[]=TOWN_VENDOR_VERSION;
struct ServiceRecord {
    std::int16_t npcClass{};
    std::array<unsigned char,26> fields{};
};
static_assert(sizeof(ServiceRecord)==0x1c);
inline ServiceRecord MakeService(int npcClass,bool trade) noexcept {
    ServiceRecord record{};
    record.npcClass=static_cast<std::int16_t>(npcClass);
    auto* bytes=reinterpret_cast<unsigned char*>(&record);
    bytes[8]=trade?1:0; // Proven normal-store permission; all other NPC services remain off.
    bytes[0xa]=0;      // Act I normal-difficulty item level cap.
    const std::int32_t noLegacyVendorColumn=-1;
    std::memcpy(bytes+0x18,&noLegacyVendorColumn,4);
    return record;
}
inline bool SupportedBank(unsigned bank) noexcept { return bank==2||bank==3; }
inline constexpr std::array<unsigned,5> TownLevels{1,40,75,103,109};
inline constexpr std::array<const char*,5> TownMarkers{"navi","tyrael1","mephistospirit","malachai","tyrael3"};
inline constexpr unsigned TownIndex(unsigned level) noexcept {
    for(unsigned i=0;i<TownLevels.size();++i)if(TownLevels[i]==level)return i;
    return static_cast<unsigned>(TownLevels.size());
}
}
