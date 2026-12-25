#pragma once
// Included inside Market after Payment and Fingerprint. MIT, MadMike.
struct SavedSearch {
    std::uint64_t id{};std::string owner,query;unsigned quality{};
    std::vector<std::uint64_t> seen,pending;
};
struct TradeRecord {
    std::uint64_t id{},origin{};std::int64_t at{};std::string owner,name,condition,event;
    std::uint32_t code{};unsigned quality{2},quantity{1};std::vector<Payment> payment;
    std::string icon;char color{};int graphic{-1};
};
// Legacy testing.5 journal types; no new requests or turn-ins are created.
struct RequestInput {Fingerprint item;unsigned take{};};
struct BuyingRequest {
    std::uint64_t id{};std::string entry,name,condition,status{"open"},owner;
    unsigned quantity{1};std::int64_t created{},expires{},completed{};
    std::vector<Payment> reward;std::vector<RequestInput> inputs;
    std::vector<Fingerprint> outputs;
};
