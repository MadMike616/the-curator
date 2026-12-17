// Copyright (c) 2026 MadMike. MIT.
#pragma once
#include <D2RLPlugin/api.h>
#include <string>
namespace TownVendor::Setup {
enum class Result {Ready,Installed,Failed};
// First-run disk setup only. Installed requires a complete loader restart.
Result Ensure(const D2RL::PluginContext* context,std::string& error) noexcept;
// First-run notice follows the Windows UI language (game data is not loaded yet).
void ShowInstalledNotice() noexcept;
}
