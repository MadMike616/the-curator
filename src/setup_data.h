#pragma once
#pragma warning(push,0)
#include "../third_party/nlohmann/json.hpp"
#pragma warning(pop)
#pragma warning(push,0)
#include "../third_party/toml.hpp"
#pragma warning(pop)
#include <algorithm>
#include <charconv>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Copyright (c) 2026 MadMike. MIT. Setup primitives adapted from Charge Replenishment.
namespace TownVendor::Setup::Data {
using Json = nlohmann::ordered_json;
using Row = std::map<std::string, std::string>;
[[noreturn]] inline void Fail(const std::string& reason) { throw std::runtime_error(reason); }
inline auto Trim(std::string_view text) -> std::string_view {
    const auto first = text.find_first_not_of(" \t\r\n");
    return first == text.npos ? std::string_view{} : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}
inline auto WithoutBom(std::string_view text) -> std::string_view {
    return text.starts_with("\xEF\xBB\xBF") ? text.substr(3) : text;
}
inline auto Number(std::string_view text) -> int {
    int value{};
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || result.ec != std::errc{} || result.ptr != text.data() + text.size()) Fail("invalid numeric table/configuration value");
    return value;
}
inline auto Newline(std::string_view text) -> std::string { return text.find("\r\n") == text.npos ? "\n" : "\r\n"; }

struct Table {
    std::vector<std::string> header;
    std::vector<Row> rows;
    std::string key;
    Table(std::string_view input, std::string keyColumn) : key(std::move(keyColumn)) {
        const auto text = WithoutBom(input);
        std::vector<std::vector<std::string>> records;
        std::vector<std::string> record;
        std::string value;
        bool quoted{}, closed{}, cellStart{true};
        for (std::size_t i = 0; i < text.size(); ++i) {
            const char ch = text[i];
            if (quoted) {
                if (ch != '"') value += ch;
                else if (i + 1 < text.size() && text[i + 1] == '"') { value += '"'; ++i; }
                else { quoted = false; closed = true; }
                continue;
            }
            if (ch == '\t' || ch == '\r' || ch == '\n') {
                record.push_back(std::move(value)); value.clear(); closed = false; cellStart = true;
                if (ch != '\t') {
                    records.push_back(std::move(record)); record.clear();
                    if (ch == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
                }
            } else {
                if (closed) Fail("unexpected text after a quoted TSV cell");
                if (cellStart && ch == '"') quoted = true;
                else value += ch;
                cellStart = false;
            }
        }
        if (quoted) Fail("unterminated quoted TSV cell");
        if (!record.empty() || !value.empty() || closed) { record.push_back(std::move(value)); records.push_back(std::move(record)); }
        if (records.empty()) Fail("empty table");
        header = std::move(records.front());
        std::set<std::string> names;
        for (const auto& column : header) if (column.empty() || !names.insert(column).second) Fail("table column names must be unique and nonempty");
        if (!names.contains(key)) Fail("table is missing required key column " + key);

        for (std::size_t i = 1; i < records.size(); ++i) {
            auto& values = records[i];
            bool any{}; for (const auto& cell : values) any |= !cell.empty();
            if (!any) continue;
            if (values.size() > header.size()) Fail("table row has too many columns");
            Row row;
            for (std::size_t j = 0; j < header.size(); ++j) row[header[j]] = j < values.size() ? values[j] : "";

            rows.push_back(std::move(row));
        }
    }
    auto Find(const std::string& name) const -> const Row* {
        const Row* found{};for (const auto& row : rows) if (row.at(key) == name) {if(found)Fail("ambiguous table key: "+name);found=&row;}
        return found;
    }
    auto NextId(const std::string& column, int limit) const -> int {
        if (std::find(header.begin(), header.end(), column) == header.end()) Fail("missing table ID column " + column);
        int count{};
        for (const auto& row : rows) {
            if (key == "code" && row.at(key) == "Expansion" && row.at(column).empty()) continue;
            if (Number(row.at(column)) != count++) Fail("table IDs must match physical row order; existing rows will not be renumbered");
        }
        if (count > limit) Fail("no safe appended table ID remains");
        return count;
    }
    auto Add(std::string_view original, const Row& source) const -> std::string {
        for (const auto& [name, value] : source) {
            if (!value.empty() && name != "*Creator" && std::find(header.begin(), header.end(), name) == header.end())
                Fail("missing column with a nonempty source value: " + name);
        }
        if (const auto* existing = Find(source.at(key))) {
            for (const auto& [name, value] : *existing) {
                if (name.starts_with('*')) continue;
                const auto found = source.find(name);
                if ((found != source.end() && value != found->second) || (found == source.end() && value != "" && value != "0"))
                    Fail("existing " + source.at(key) + " has incompatible behavior");
            }
            return std::string(original);
        }
        auto output = std::string(original);
        const auto newline = Newline(original);
        if (!output.empty() && output.back() != '\r' && output.back() != '\n') output += newline;
        bool first{true};
        for (const auto& column : header) {
            if (!first) output += '\t'; first = false;
            const auto found = source.find(column);
            const auto value = column == "*Creator" ? std::string("MadMike") : found == source.end() ? std::string{} : found->second;
            if (value.find_first_of("\t\r\n\"") == value.npos) output += value;
            else { output += '"'; for (const char ch : value) { output += ch; if (ch == '"') output += ch; } output += '"'; }
        }
        return output + newline;
    }
};

// Mask comments and trailing commas for reading, retaining byte offsets so only
// the plugin-owned object is inserted/rebound in the original localization file.
inline auto CleanJson(std::string_view text, bool removeTrailingCommas = true) -> std::string {
    auto clean = std::string(text);
    bool quoted{};
    std::size_t last = std::string::npos;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        if (quoted) {
            if (ch == '\\' && i + 1 < text.size()) ++i;
            else if (ch == '"') { quoted = false; last = i; }
            continue;
        }
        if (ch == '/' && i + 1 < text.size() && (text[i + 1] == '/' || text[i + 1] == '*')) {
            const bool line = text[i + 1] == '/';
            auto end = line ? text.find_first_of("\r\n", i + 2) : text.find("*/", i + 2);
            if (end == text.npos) { if (!line) Fail("unterminated JSON comment"); end = text.size(); }
            else if (!line) end += 2;
            for (auto j = i; j < end; ++j) if (clean[j] != '\r' && clean[j] != '\n') clean[j] = ' ';
            i = end - 1; continue;
        }
        if (removeTrailingCommas && (ch == '}' || ch == ']') && last != text.npos && clean[last] == ',') clean[last] = ' ';
        if (ch == '"') quoted = true;
        if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') last = i;
    }
    return clean;
}
inline auto ParseJson(std::string_view text) -> Json {
    std::vector<std::set<std::string>> keys;
    return Json::parse(CleanJson(WithoutBom(text)),[&](int,Json::parse_event_t event,Json& value){
        if(event==Json::parse_event_t::object_start)keys.emplace_back();
        else if(event==Json::parse_event_t::key&&!keys.back().insert(value.get<std::string>()).second)Fail("duplicate JSON object key");
        else if(event==Json::parse_event_t::object_end)keys.pop_back();return true;
    });
}
inline auto Array(std::string_view text) -> Json {
    auto array = ParseJson(text);
    if (!array.is_array()) Fail("localization file must contain a JSON array");
    for (const auto& entry : array) if (!entry.is_object()) Fail("localization array contains a non-object");
    return array;
}
inline auto Formatted(const Json& entry, const std::string& newline) -> std::string {
    std::string output = "  ";
    for (const auto ch : entry.dump(2, ' ', false)) output += ch == '\n' ? newline + "  " : std::string(1, ch);
    return output;
}

}
