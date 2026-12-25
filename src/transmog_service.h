// Optional Transmog panel service, by MadMike. MIT licensed.
#pragma once
#include <cstdint>

namespace TransmogService {
inline constexpr char Provider[]="transmog",Name[]="panel";
inline constexpr std::uint32_t Version=1;

// Published through D2RL PluginCommunication. Call on the client UI thread.
// Zero means unavailable (disabled, outside gameplay, or unsupported preview).
// requestOpen queues an idempotent open in the provider's UI scope and checks
// expectedSession again there. It never simulates input or changes equipment.
struct Panel {
    std::uint64_t (__cdecl* availableSession)() noexcept;
    bool (__cdecl* requestOpen)(std::uint64_t expectedSession) noexcept;
};
}
