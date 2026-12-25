#pragma once
#include "transmog_service.h"

namespace TownVendor::TransmogMenu {
using Lease=D2RL::PluginCommunication::ServiceLease<TransmogService::Panel>;
struct Offer {std::uint64_t game{},session{};unsigned npc{};};
Offer offered;

bool Acquire(Lease& lease) noexcept {
    const D2RL::PluginCommunicationService* service{};
    return owner->QueryService(&service)==D2RL::ServiceQueryResult::Success
        &&D2RL::HasPluginCommunicationServiceField(service,D2RL::PluginCommunicationServiceRequiredSize)
        &&service->acquireService&&service->releaseService
        &&D2RL::PluginCommunication::Acquire(owner,service,TransmogService::Provider,TransmogService::Name,
            TransmogService::Version,sizeof(TransmogService::Panel),&lease)==D2RL::PluginCommunication::Result::Success
        &&lease&&lease.Version()>=TransmogService::Version&&lease.Size()>=sizeof(TransmogService::Panel)
        &&lease->availableSession&&lease->requestOpen;
}

bool __fastcall Open() noexcept {
    if(!offered.session||offered.game!=generation.load()||!*At<unsigned*>(0x2a48760)
        ||*At<unsigned*>(0x2a4875c)!=offered.npc)return true;
    auto* npc=clientUnit(offered.npc,1);
    if(!IsMerchant(npc)||!Enabled(unitBank(npc)))return true;
    Lease lease;
    if(!Acquire(lease)||lease.Get()->availableSession()!=offered.session)return true;
    const auto session=offered.session;offered={};
    cancelAction(); // Finish native conversation cleanup before the provider's UI dispatch.
    if(!lease.Get()->requestOpen(session))owner->LogWarn("The Curator: Transmog could not queue its panel; reopen the conversation and try again.");
    return true;
}

void Add(void* menu,unsigned bank,unsigned npc) noexcept {
    offered={};
    if(!Enabled(bank))return;
    Lease lease;
    if(!Acquire(lease))return;
    if(const auto session=lease.Get()->availableSession()) {
        offered={generation.load(),session,npc};
        addEntry(menu,"Transmog",0,1,Open,1); // Plugin name, as in Transmog's own panel and Controls.
    }
}
}
