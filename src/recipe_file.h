#pragma once
#include <bcrypt.h>
#include <wincrypt.h>
#include <compressapi.h>
#include <fstream>
#include <vector>
#include <filesystem>
#include <cstring>
namespace TownVendor::RecipeFile {
inline constexpr std::size_t MaxFile=8*1024*1024,MaxPlain=16*1024*1024;
#pragma pack(push,1)
struct Header {char magic[8];unsigned char version,flags;unsigned short reserved;unsigned rounds;unsigned char salt[16],nonce[12];unsigned length;};
#pragma pack(pop)
static_assert(sizeof(Header)==48);
inline std::vector<unsigned char> Bytes(const std::filesystem::path& path,std::size_t maximum) {
    const auto size=std::filesystem::file_size(path);if(!size||size>maximum)throw std::runtime_error("Invalid recipe file size.");
    std::vector<unsigned char> data(static_cast<std::size_t>(size));std::ifstream input(path,std::ios::binary);
    if(!input.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(size)))throw std::runtime_error("Cannot read recipe file.");return data;
}
inline std::array<unsigned char,32> Hash(std::span<const unsigned char> data) {
    BCRYPT_ALG_HANDLE algorithm{};std::array<unsigned char,32> result{};
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("SHA256 is unavailable.");
    const auto status=BCryptHash(algorithm,nullptr,0,const_cast<PUCHAR>(data.data()),static_cast<ULONG>(data.size()),result.data(),32);
    BCryptCloseAlgorithmProvider(algorithm,0);if(status<0)throw std::runtime_error("Cannot verify recipe file.");return result;
}
inline std::string Inflate(std::span<const unsigned char> compressed) {
    DECOMPRESSOR_HANDLE handle{};
    if(!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&handle))throw std::runtime_error("Windows decompression unavailable.");
    struct Close {DECOMPRESSOR_HANDLE handle;~Close(){CloseDecompressor(handle);}} close{handle};SIZE_T required{};
    Decompress(handle,compressed.data(),compressed.size(),nullptr,0,&required);
    if(!required||required>MaxPlain)throw std::runtime_error("Invalid decompressed Curator section size.");
    std::string text(required,'\0');SIZE_T count{};
    if(!Decompress(handle,compressed.data(),compressed.size(),text.data(),text.size(),&count)||count!=required)throw std::runtime_error("Damaged compressed Curator section.");
    return text;
}
inline std::string Decode(std::span<const unsigned char> bytes,const std::filesystem::path& path={},std::vector<unsigned char>* market=nullptr) {
    if(bytes.size()>MaxFile)throw std::runtime_error("Recipe file is too large.");
    Header header{};
    if(bytes.size()<sizeof(header)+16)throw std::runtime_error("Invalid recipe file header.");
    std::memcpy(&header,bytes.data(),sizeof(header));const auto tagSize=header.flags?16u:32u;
    if(std::memcmp(header.magic,"CURATOR1",8)||header.version!=1||header.flags>1||header.reserved
        ||header.rounds!=(header.flags?600000u:0u)||!header.length
        ||bytes.size()!=sizeof(header)+static_cast<std::size_t>(header.length)+tagSize)throw std::runtime_error("Unsupported or damaged recipe file.");
    std::vector<unsigned char> compressed(bytes.begin()+sizeof(header),bytes.end()-tagSize);
    if(header.flags) {
        const auto keyPath=std::filesystem::path(path.native()+L".key");
        if(!std::filesystem::is_regular_file(keyPath))throw std::runtime_error("Unlock this protected recipe file using Recipe Files on this Windows account.");
        const auto cache=Bytes(keyPath,65536);const auto hash=Hash(bytes);
        if(cache.size()<=40||std::memcmp(cache.data(),"CTMSKEY1",8)||std::memcmp(cache.data()+8,hash.data(),32))throw std::runtime_error("Unlock this recipe file using the creator on this Windows account.");
        DATA_BLOB input{static_cast<DWORD>(cache.size()-40),const_cast<BYTE*>(cache.data()+40)},secret{};
        if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&secret))throw std::runtime_error("Unlock the recipe file in the creator on this Windows account.");
        struct ClearSecret {DATA_BLOB& value;~ClearSecret(){if(value.pbData){SecureZeroMemory(value.pbData,value.cbData);LocalFree(value.pbData);}}} clear{secret};
        if(secret.cbData!=32)throw std::runtime_error("Invalid local recipe key.");
        struct Cipher {BCRYPT_ALG_HANDLE algorithm{};BCRYPT_KEY_HANDLE key{};~Cipher(){if(key)BCryptDestroyKey(key);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}} cipher;
        if(BCryptOpenAlgorithmProvider(&cipher.algorithm,BCRYPT_AES_ALGORITHM,nullptr,0)<0
            ||BCryptSetProperty(cipher.algorithm,BCRYPT_CHAINING_MODE,reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),sizeof(BCRYPT_CHAIN_MODE_GCM),0)<0
            ||BCryptGenerateSymmetricKey(cipher.algorithm,&cipher.key,nullptr,0,secret.pbData,32,0)<0)throw std::runtime_error("AES-GCM is unavailable.");
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth;BCRYPT_INIT_AUTH_MODE_INFO(auth);
        auth.pbNonce=header.nonce;auth.cbNonce=12;auth.pbAuthData=const_cast<PUCHAR>(bytes.data());auth.cbAuthData=sizeof(header);
        auth.pbTag=const_cast<PUCHAR>(bytes.data()+bytes.size()-16);auth.cbTag=16;
        std::vector<unsigned char> decrypted(header.length);ULONG count{};
        if(BCryptDecrypt(cipher.key,compressed.data(),header.length,&auth,nullptr,0,decrypted.data(),header.length,&count,0)<0||count!=header.length)throw std::runtime_error("Cannot authenticate encrypted recipe file; unlock it again.");
        compressed=std::move(decrypted);
    } else {
        const std::array<unsigned char,16> emptySalt{};const std::array<unsigned char,12> emptyNonce{};
        const auto hash=Hash(std::span(bytes).first(bytes.size()-32));
        if(std::memcmp(header.salt,emptySalt.data(),16)||std::memcmp(header.nonce,emptyNonce.data(),12)||std::memcmp(hash.data(),bytes.data()+bytes.size()-32,32))throw std::runtime_error("Damaged recipe file.");
    }
    std::uint32_t shopSize{},marketSize{};
    if(compressed.size()<16||std::memcmp(compressed.data(),"CURPART1",8))throw std::runtime_error("Missing Curator section directory.");
    std::memcpy(&shopSize,compressed.data()+8,4);std::memcpy(&marketSize,compressed.data()+12,4);
    if(!shopSize||16ull+shopSize+marketSize!=compressed.size())throw std::runtime_error("Invalid Curator section lengths.");
    if(market)market->assign(compressed.begin()+16+shopSize,compressed.end());
    return Inflate(std::span(compressed).subspan(16,shopSize));
}
inline std::string Read(const std::filesystem::path& path,std::vector<unsigned char>* market=nullptr) {return Decode(Bytes(path,MaxFile),path,market);}
inline bool Resolve(const std::filesystem::path& mod,std::string& text,std::string& error,std::span<const unsigned char> fallback={},std::vector<unsigned char>* market=nullptr) noexcept {
    try {
        const auto file=mod/L"d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator";
        if(std::filesystem::exists(file))text=Read(file,market);
        else if(!fallback.empty())text=Decode(fallback,{},market);
        return true;
    }catch(const std::exception& e){error=std::string("Shop/Scrap file in config/custom-town-merchant-salvager: ")+e.what();return false;}
}
}
