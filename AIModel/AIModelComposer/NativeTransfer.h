#pragma once
#include <curl/curl.h>
#include <openssl/evp.h>
#include <filesystem>
#include <fstream>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <iostream>
#include <chrono>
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
   std::array<char, CURL_ERROR_SIZE> arrError {};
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
#ifdef _WIN32
   Set(CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
#endif
   Set(CURLOPT_ERRORBUFFER, arrError.data());
   struct Progress {
      std::chrono::steady_clock::time_point aLast = std::chrono::steady_clock::now();
      } aProgress;
   Set(CURLOPT_NOPROGRESS, 0L);
   Set(CURLOPT_XFERINFODATA, &aProgress);
   Set(CURLOPT_XFERINFOFUNCTION, +[](void* pUser, curl_off_t iTotal, curl_off_t iNow,
                                    curl_off_t, curl_off_t) -> int {
      auto& a = *static_cast<Progress*>(pUser);
      auto const aNow = std::chrono::steady_clock::now();
      if(aNow - a.aLast >= std::chrono::seconds(10)) {
         std::cerr << "Download: " << iNow / 1048576 << " MiB";
         if(iTotal > 0) std::cerr << " / " << iTotal / 1048576 << " MiB";
         std::cerr << '\n';
         a.aLast = aNow;
         }
      return 0;
      });
   Set(CURLOPT_WRITEFUNCTION, +[](char* pData, std::size_t uSize, std::size_t uCount, void* pUser) -> std::size_t {
      auto& a = *static_cast<std::ofstream*>(pUser);
      auto const uBytes = uSize*uCount;
      a.write(pData, static_cast<std::streamsize>(uBytes));
      return a ? uBytes : 0;
      });
   Set(CURLOPT_WRITEDATA, &aFile);
   auto const aResult = curl_easy_perform(p.get());
   if(aResult != CURLE_OK) {
      long iVerify {};
      auto const aVerify = curl_easy_getinfo(p.get(), CURLINFO_SSL_VERIFYRESULT, &iVerify);
      char* szEffective = nullptr;
      std::string strHost;
      if(curl_easy_getinfo(p.get(), CURLINFO_EFFECTIVE_URL, &szEffective) == CURLE_OK && szEffective) {
         std::unique_ptr<CURLU, decltype(&curl_url_cleanup)> pUrl(curl_url(), curl_url_cleanup);
         if(pUrl && curl_url_set(pUrl.get(), CURLUPART_URL, szEffective, 0) == CURLUE_OK) {
            char* szHost = nullptr;
            if(curl_url_get(pUrl.get(), CURLUPART_HOST, &szHost, 0) == CURLUE_OK) {
               std::unique_ptr<char, decltype(&curl_free)> pHost(szHost, curl_free);
               strHost = pHost.get();
               }
            }
         }
      std::string strMessage = curl_easy_strerror(aResult);
      strMessage += " (curl " + std::to_string(static_cast<int>(aResult)) + ")";
      if(!strHost.empty()) strMessage += "; host: " + strHost;
      if(aVerify == CURLE_OK) strMessage += "; TLS verify result: " + std::to_string(iVerify);
      // Avoid exposing signed redirect URLs in generic transfer diagnostics.
      if(aResult == CURLE_PEER_FAILED_VERIFICATION && arrError[0] &&
         std::string_view(arrError.data()).find("://") == std::string_view::npos)
         strMessage += "; " + std::string(arrError.data());
      throw std::runtime_error(strMessage);
      }
   long iStatus {};
   if(curl_easy_getinfo(p.get(), CURLINFO_RESPONSE_CODE, &iStatus) != CURLE_OK) throw std::runtime_error("HTTP status unavailable");
   aFile.close();
   if(!aFile) throw std::runtime_error("Artifact write failed");
   return iStatus;
   }
}
