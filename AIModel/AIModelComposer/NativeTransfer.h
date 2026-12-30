#pragma once
#include <curl/curl.h>
#include <openssl/evp.h>
#include <filesystem>
#include <fstream>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>
namespace adecc::models {
inline std::string Sha256File(std::filesystem::path const& theFile) {
   std::ifstream aFile(theFile, std::ios::binary);
   if(!aFile) throw std::runtime_error("Cannot open artifact");
   std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> p(EVP_MD_CTX_new(), EVP_MD_CTX_free);
   if(!p || EVP_DigestInit_ex(p.get(), EVP_sha256(), nullptr) != 1) throw std::runtime_error("SHA256 init failed");
   std::array<char, 65536> arr {};
   while(aFile.read(arr.data(), arr.size()) || aFile.gcount()) {
      if(EVP_DigestUpdate(p.get(), arr.data(), static_cast<std::size_t>(aFile.gcount())) != 1)
         throw std::runtime_error("SHA256 update failed");
      }
   if(!aFile.eof() || aFile.bad()) throw std::runtime_error("Artifact read failed");
   std::array<unsigned char, EVP_MAX_MD_SIZE> arrDigest {};
   unsigned uSize {};
   if(EVP_DigestFinal_ex(p.get(), arrDigest.data(), &uSize) != 1 || uSize != 32)
      throw std::runtime_error("SHA256 final failed");
   std::string str;
   for(unsigned u=0; u<uSize; ++u) {
      str += "0123456789abcdef"[arrDigest[u] >> 4];
      str += "0123456789abcdef"[arrDigest[u] & 15];
      }
   return str;
   }
inline long Download(std::string const& strUrl, std::filesystem::path const& theFile) {
   struct CurlGlobal {
      CurlGlobal() { if(curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) throw std::runtime_error("curl init failed"); }
      ~CurlGlobal() { curl_global_cleanup(); }
      } aGlobal;
   std::ofstream aFile(theFile, std::ios::binary | std::ios::trunc);
   if(!aFile) throw std::runtime_error("Cannot create artifact");
   std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> p(curl_easy_init(), curl_easy_cleanup);
   if(!p) throw std::runtime_error("curl handle failed");
   auto Set = [&](CURLoption aOption, auto aValue) {
      if(curl_easy_setopt(p.get(), aOption, aValue) != CURLE_OK) throw std::runtime_error("curl option failed");
      };
   Set(CURLOPT_URL, strUrl.c_str());
   Set(CURLOPT_PROTOCOLS_STR, "https");
   Set(CURLOPT_REDIR_PROTOCOLS_STR, "https");
   Set(CURLOPT_FOLLOWLOCATION, 1L);
   Set(CURLOPT_MAXREDIRS, 10L);
   Set(CURLOPT_CONNECTTIMEOUT, 30L);
   Set(CURLOPT_LOW_SPEED_LIMIT, 1L);
   Set(CURLOPT_LOW_SPEED_TIME, 120L);
   Set(CURLOPT_SSL_VERIFYPEER, 1L);
   Set(CURLOPT_SSL_VERIFYHOST, 2L);
   Set(CURLOPT_WRITEFUNCTION, +[](char* pData, std::size_t uSize, std::size_t uCount, void* pUser) -> std::size_t {
      auto& a = *static_cast<std::ofstream*>(pUser);
      auto const uBytes = uSize*uCount;
      a.write(pData, static_cast<std::streamsize>(uBytes));
      return a ? uBytes : 0;
      });
   Set(CURLOPT_WRITEDATA, &aFile);
   auto const aResult = curl_easy_perform(p.get());
   if(aResult != CURLE_OK) throw std::runtime_error(curl_easy_strerror(aResult));
   long iStatus {};
   if(curl_easy_getinfo(p.get(), CURLINFO_RESPONSE_CODE, &iStatus) != CURLE_OK) throw std::runtime_error("HTTP status unavailable");
   aFile.close();
   if(!aFile) throw std::runtime_error("Artifact write failed");
   return iStatus;
   }
}
