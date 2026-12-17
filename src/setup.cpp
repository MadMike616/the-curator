// Copyright (c) 2026 MadMike. MIT. Native preserving setup for The Curator.
#include "setup.h"
#include "setup_data.h"
#include "mod_paths.h"
#include <windows.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>
#include <cstring>
#include <span>
#include "recipe_file.h"

namespace TownVendor::Setup {
namespace {
namespace fs=std::filesystem;
using namespace Data;
constexpr auto BaseFiles=L"d2rloader/plugins/basefiles-and-backups/basefiles";
constexpr auto BackupFiles=L"d2rloader/plugins/basefiles-and-backups/backups/madmike-town-vendor";
constexpr auto TokenFile=L"d2rloader/config/madmike-town-vendor-install.toml";
constexpr auto ConfigFile=L"d2rloader/config/madmike-town-vendor.toml";
constexpr auto RecipeFile=L"d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator";
constexpr auto Missing=INVALID_FILE_ATTRIBUTES;
[[noreturn]] void WindowsError(const char* operation) {
    throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), operation);
}
auto Extended(fs::path path) -> fs::path {
    const auto name = path.make_preferred().native();
    if (name.starts_with(L"\\\\?\\")) return path;
    if (name.starts_with(L"\\\\")) return L"\\\\?\\UNC\\" + name.substr(2);
    return L"\\\\?\\" + name;
}
auto Attributes(const fs::path& path) -> DWORD {
    const auto result = GetFileAttributesW(Extended(path).c_str());
    if (result != Missing || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND) return result;
    WindowsError("checking setup path");
}
auto Checked(const fs::path& root, const fs::path& relative) -> DWORD {
    if (relative.empty() || relative.has_root_path()) Fail("invalid relative setup path");
    auto path = root;
    for (auto it = relative.begin(); it != relative.end(); ++it) {
        if (*it == L"..") Fail("setup path leaves its root");
        path /= *it;
        const auto attributes = Attributes(path);
        if (attributes == Missing) return Missing;
        if (attributes & FILE_ATTRIBUTE_REPARSE_POINT) Fail("setup paths cannot use links or junctions");
        if (std::next(it) == relative.end()) return attributes;
        if (!(attributes & FILE_ATTRIBUTE_DIRECTORY)) Fail("setup directory is occupied by a file");
    }
    Fail("empty setup path");
}
auto Read(const fs::path& root, const fs::path& relative) -> std::optional<std::string> {
    const auto attributes = Checked(root, relative);
    if (attributes == Missing) return {};
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) Fail("setup file path is occupied by a directory");
    std::ifstream stream(Extended(root / relative), std::ios::binary | std::ios::ate);
    const auto size = stream.tellg();
    if (!stream || size < 0 || size > 64 * 1024 * 1024) Fail("cannot read setup file or file exceeds 64 MiB");
    std::string text(static_cast<std::size_t>(size), '\0');
    stream.seekg(0);
    if (!stream.read(text.data(), static_cast<std::streamsize>(text.size()))) Fail("cannot read complete setup file");
    return text;
}
void Write(const fs::path& root, const fs::path& relative, const std::optional<std::string>& text) {
    Checked(root, relative);
    const auto target = Extended(root / relative);
    if (!text) { if (!DeleteFileW(target.c_str())) WindowsError("invalidating stale BIN file"); return; }
    fs::create_directories(target.parent_path());
    // A private sibling directory provides a new, nonshared staging filename.
    const auto staging = target.parent_path() / (L".curator-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    if (!CreateDirectoryW(staging.c_str(), nullptr)) WindowsError("creating setup staging directory");
    const auto temporary = staging / L"write.tmp";
    try {
        struct Output {HANDLE handle{INVALID_HANDLE_VALUE};~Output(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}} out;
        out.handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out.handle==INVALID_HANDLE_VALUE)WindowsError("opening setup staging file");
        DWORD written{};
        if(text->size()>64*1024*1024||!WriteFile(out.handle,text->data(),static_cast<DWORD>(text->size()),&written,nullptr)||written!=text->size()||!FlushFileBuffers(out.handle))WindowsError("flushing setup staging file");
        CloseHandle(out.handle);out.handle=INVALID_HANDLE_VALUE;
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) WindowsError("committing setup file");
    } catch (...) { DeleteFileW(temporary.c_str()); RemoveDirectoryW(staging.c_str()); throw; }
    RemoveDirectoryW(staging.c_str());
    if (Read(root, relative) != text) Fail("setup file verification failed");
}
class InstallLock {
    HANDLE handle{};
public:
    InstallLock() {
        handle = CreateMutexW(nullptr, FALSE, L"Local\\D2RLoader.ModFirstRunInstall.v1");
        if (!handle) WindowsError("opening shared first-run setup lock");
        const auto result = WaitForSingleObject(handle, 10'000);
        if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) return;
        CloseHandle(handle); Fail("another mod setup is busy; restart D2RLoader to retry");
    }
    ~InstallLock() { ReleaseMutex(handle); CloseHandle(handle); }
    InstallLock(const InstallLock&) = delete;
    InstallLock& operator=(const InstallLock&) = delete;
};
auto Resource(int id) -> std::string_view {
    static const char anchor{};
    HMODULE module{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&anchor), &module)) WindowsError("locating bundled setup resources");
    const auto resource = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!resource) Fail("bundled setup resource is missing");
    const auto* bytes = static_cast<const char*>(LockResource(LoadResource(module, resource)));
    const auto size = SizeofResource(module, resource);
    if (!bytes || !size) Fail("cannot read bundled setup resource");
    return {bytes, size};
}
auto NoticeLocale(LANGID language) -> const char* {
    switch(PRIMARYLANGID(language)) {
    case LANG_CHINESE: return SUBLANGID(language)==SUBLANG_CHINESE_TRADITIONAL||SUBLANGID(language)==SUBLANG_CHINESE_HONGKONG||SUBLANGID(language)==SUBLANG_CHINESE_MACAU?"zhTW":"zhCN";
    case LANG_GERMAN: return "deDE";
    case LANG_SPANISH: return SUBLANGID(language)==SUBLANG_SPANISH_MEXICAN?"esMX":"esES";
    case LANG_FRENCH: return "frFR";
    case LANG_ITALIAN: return "itIT";
    case LANG_KOREAN: return "koKR";
    case LANG_POLISH: return "plPL";
    case LANG_JAPANESE: return "jaJP";
    case LANG_PORTUGUESE: return "ptBR";
    case LANG_RUSSIAN: return "ruRU";
    default: return "enUS";
    }
}
auto NoticeText(std::string_view text) -> std::wstring {
    const auto size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0);
    if(size<=0)Fail("invalid setup notice translation");
    std::wstring result(size,L'\0');
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),result.data(),size)!=size)WindowsError("reading setup notice translation");
    return result;
}

#include "setup_plan.inl"
}

#include "setup_entry.inl"
void ShowInstalledNotice() noexcept {
    try {
        const auto text=Json::parse(Resource(1116));const auto& row=text.at(NoticeLocale(GetUserDefaultUILanguage()));
        const auto title=NoticeText(row.at("title").get<std::string>()),body=NoticeText(row.at("body").get<std::string>());
        MessageBoxW(nullptr,body.c_str(),title.c_str(),MB_OK|MB_ICONINFORMATION);
    }catch(...){MessageBoxW(nullptr,L"The Curator setup is complete. Close and restart D2RLoader before playing.",L"The Curator",MB_OK|MB_ICONINFORMATION);}
}
}
