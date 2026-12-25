#pragma once
#include "market_core.h"
#include "recipe_file.h"
#include <chrono>

namespace TownVendor::Market {
inline std::int64_t Now() {return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();}
struct StoreLock {
    HANDLE handle{};bool acquired{};
    explicit StoreLock(const std::filesystem::path& mod) {
        std::uint64_t hash=1469598103934665603ull;for(auto c:mod.lexically_normal().wstring()){if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';hash=(hash^static_cast<unsigned>(c))*1099511628211ull;}
        const auto name=L"Local\\MadMike.Curator.Market."+std::to_wstring(hash);handle=CreateMutexW(nullptr,FALSE,name.c_str());
        if(handle){const auto r=WaitForSingleObject(handle,50);acquired=r==WAIT_OBJECT_0||r==WAIT_ABANDONED;}
        if(!acquired){if(handle)CloseHandle(handle);handle=nullptr;throw std::runtime_error("The Market is busy in another game instance.");}
    }
    ~StoreLock(){if(acquired)ReleaseMutex(handle);if(handle)CloseHandle(handle);}
    StoreLock(const StoreLock&)=delete;StoreLock& operator=(const StoreLock&)=delete;
};
inline State Load(const std::filesystem::path& path,const Catalog& definitions) {
    if(!std::filesystem::exists(path)){State state;std::random_device random;state.seed=(static_cast<std::uint64_t>(random())<<32)^random();return state;}
    const auto bytes=RecipeFile::Bytes(path,MaxStateBytes+40);
    if(bytes.size()<40||std::memcmp(bytes.data(),"CMMKT01\n",8))throw std::runtime_error("Unsupported or damaged Market state. The original file was retained.");
    const auto body=std::span(bytes).subspan(40);const auto hash=RecipeFile::Hash(body);
    if(std::memcmp(hash.data(),bytes.data()+8,32))throw std::runtime_error("Market checksum failed. The original file and previous backup were retained.");
    return ParseState(std::string_view(reinterpret_cast<const char*>(body.data()),body.size()),definitions);
}
inline void Save(const std::filesystem::path& path,const State& state) {
    if(state.listings.size()>MaxListingRecords)throw std::runtime_error("Market record capacity reached; collect payments or return expired listings.");
    const auto text=Serialize(state);if(text.size()>MaxStateBytes)throw std::runtime_error("Market state limit exceeded.");
    const auto body=std::span(reinterpret_cast<const unsigned char*>(text.data()),text.size());const auto hash=RecipeFile::Hash(body);
    std::vector<unsigned char> data(40+text.size());std::memcpy(data.data(),"CMMKT01\n",8);std::memcpy(data.data()+8,hash.data(),32);std::memcpy(data.data()+40,text.data(),text.size());
    std::filesystem::create_directories(path.parent_path());auto temporary=path;temporary+=L".tmp";
    const auto file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Could not stage Market state.");DWORD written{};
    const bool good=WriteFile(file,data.data(),static_cast<DWORD>(data.size()),&written,nullptr)&&written==data.size()&&FlushFileBuffers(file);CloseHandle(file);
    if(!good)throw std::runtime_error("Could not flush Market state; no new trade was authorized.");
    if(std::filesystem::exists(path)){auto previous=path;previous+=L".previous";if(!CopyFileW(path.c_str(),previous.c_str(),FALSE))throw std::runtime_error("Could not back up Market state.");}
    if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Could not commit Market state.");
}
}
