#pragma once
#include <D2RLPlugin/context.h>
#include <filesystem>

namespace TownVendor {
inline std::filesystem::path SupportDirectory(const D2RL::PluginContext* context) {
    if(!context)return {};
    if(const auto* support=D2RL::GetModSupportDirectory(context);support&&*support)return std::filesystem::path(support).lexically_normal();
    if(context->pluginConfigPath&&*context->pluginConfigPath) {
        const auto config=std::filesystem::path(context->pluginConfigPath).parent_path();
        if(config.filename()==L"config"&&config.parent_path().filename()==L"d2rloader")return config.parent_path();
    }
    if(!context->modDirectory||!*context->modDirectory)return {};
    auto root=std::filesystem::path(context->modDirectory);
    if(root.extension()==L".mpq")root=root.parent_path();
    return root/L"d2rloader";
}
inline std::filesystem::path DataDirectory(const D2RL::PluginContext* context) {
    const auto support=SupportDirectory(context);return support.empty()?support:support/L"config/custom-town-merchant-salvager";
}
}
