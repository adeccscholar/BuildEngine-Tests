#pragma once
#include <zip.h>
#include <openssl/evp.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <array>
#include <memory>
#include <set>
#include <stop_token>
#include <stdexcept>
#include <string>
namespace adecc::knowledge {
namespace fs = std::filesystem;
using json = nlohmann::json;

/** \brief Calculate the SHA256 digest of a corpus file.
\details Reads the file in bounded blocks.
\param aPath File to hash.
\returns Lowercase hexadecimal digest.
\throw std::runtime_error On read or digest failure.
*/
inline std::string CorpusHash(fs::path const& aPath) {
   std::ifstream aFile(aPath,std::ios::binary);
   std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> p(EVP_MD_CTX_new(),EVP_MD_CTX_free);
   if(!aFile || !p || EVP_DigestInit_ex(p.get(),EVP_sha256(),nullptr)!=1)
      throw std::runtime_error("Corpus hash initialization failed");
   std::array<char,65536> arr{};
   while(aFile.read(arr.data(),arr.size()) || aFile.gcount())
      if(EVP_DigestUpdate(p.get(),arr.data(),static_cast<std::size_t>(aFile.gcount()))!=1)
         throw std::runtime_error("Corpus hash update failed");
   if(aFile.bad() || !aFile.eof()) throw std::runtime_error("Corpus read failed");
   std::array<unsigned char,EVP_MAX_MD_SIZE> arrDigest{};
   unsigned uSize{};
   if(EVP_DigestFinal_ex(p.get(),arrDigest.data(),&uSize)!=1 || uSize!=32)
      throw std::runtime_error("Corpus hash finalization failed");
   std::string str;
   for(unsigned u=0;u<uSize;++u) {
      str += "0123456789abcdef"[arrDigest[u]>>4];
      str += "0123456789abcdef"[arrDigest[u]&15];
      }
   return str;
   }

/** \brief Import a private corpus into an immutable local directory.
\details Extracts only the known corpus layout, verifies manifest hashes,
record counts and unique IDs before publishing. Does not approve training.
\param aArchive Local ZIP file.
\param aStop Cooperative cancellation token.
\returns Number of validated JSONL records.
\throw std::exception On invalid archive, cancellation or persistence failure.
*/
inline std::size_t ImportCorpus(fs::path const& aArchive,std::stop_token aStop) {
   auto const aTarget=aArchive.parent_path()/aArchive.stem();
   auto aStage=aTarget;
   aStage += L".partial";
   if(fs::exists(aTarget) || !fs::create_directory(aStage))
      throw std::runtime_error("Corpus target or staging directory already exists");
   try {
      auto const svPath=aArchive.u8string();
      std::string const strPath(svPath.begin(),svPath.end());
      int iError{};
      std::unique_ptr<zip_t,decltype(&zip_discard)> pZip(zip_open(strPath.c_str(),ZIP_RDONLY,&iError),zip_discard);
      if(!pZip) throw std::runtime_error("Cannot open corpus ZIP");
      std::set<std::string> aNames;
      std::uint64_t uTotal{};
      auto const iCount=zip_get_num_entries(pZip.get(),0);
      if(iCount<1 || iCount>1000) throw std::runtime_error("Invalid corpus entry count");
      for(zip_uint64_t u=0;u<static_cast<zip_uint64_t>(iCount);++u) {
         if(aStop.stop_requested()) throw std::runtime_error("Corpus import cancelled");
         zip_stat_t aStat{};
         zip_stat_init(&aStat);
         if(zip_stat_index(pZip.get(),u,0,&aStat)!=0 || !aStat.name ||
            !(aStat.valid & ZIP_STAT_SIZE)) throw std::runtime_error("Invalid ZIP entry");
         std::string const strName=aStat.name;
         auto const uSlash=strName.find('/');
         bool const bRoot=strName=="manifest.json" || strName=="sources.json" || strName=="README.md";
         bool const bRecord=uSlash!=std::string::npos &&
            (strName.substr(0,uSlash)=="knowledge" || strName.substr(0,uSlash)=="training" ||
             strName.substr(0,uSlash)=="evaluation") &&
            strName.find('/',uSlash+1)==std::string::npos && strName.ends_with(".jsonl");
         if(!bRoot && !bRecord) throw std::runtime_error("Unexpected corpus entry");
         for(unsigned char ch:strName)
            if(!((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||
               ch=='/'||ch=='-'||ch=='_'||ch=='.')) throw std::runtime_error("Unsafe corpus name");
         if(strName.find("..")!=std::string::npos || !aNames.insert(strName).second ||
            aStat.size>128ULL*1024*1024 || uTotal+aStat.size>512ULL*1024*1024)
            throw std::runtime_error("Unsafe or oversized corpus entry");
         uTotal+=aStat.size;
         auto const aFile=aStage/fs::path(strName);
         fs::create_directories(aFile.parent_path());
         if(fs::exists(aFile)) throw std::runtime_error("Duplicate corpus path");
         std::unique_ptr<zip_file_t,decltype(&zip_fclose)> pFile(zip_fopen_index(pZip.get(),u,0),zip_fclose);
         std::ofstream aOut(aFile,std::ios::binary);
         if(!pFile || !aOut) throw std::runtime_error("Cannot extract corpus entry");
         std::array<char,65536> arr{};
         zip_uint64_t uRead{};
         for(;;) {
            if(aStop.stop_requested()) throw std::runtime_error("Corpus import cancelled");
            auto const iRead=zip_fread(pFile.get(),arr.data(),arr.size());
            if(iRead<0) throw std::runtime_error("ZIP read failed");
            if(!iRead) break;
            uRead+=static_cast<zip_uint64_t>(iRead);
            if(uRead>aStat.size) throw std::runtime_error("ZIP size mismatch");
            aOut.write(arr.data(),static_cast<std::streamsize>(iRead));
            if(!aOut) throw std::runtime_error("Corpus write failed");
            }
         aOut.close();
         if(!aOut || uRead!=aStat.size || zip_fclose(pFile.release())!=0)
            throw std::runtime_error("ZIP entry verification failed");
         }
      std::ifstream aManifestFile(aStage/"manifest.json");
      auto const aManifest=json::parse(aManifestFile);
      aManifestFile.close();
      if(aManifest.at("schemaVersion")!=1 || aManifest.at("visibility")!="private")
         throw std::runtime_error("Unsupported corpus manifest");
      auto const& aFiles=aManifest.at("files");
      auto const& aCounts=aManifest.at("counts");
      if(!aFiles.is_object() || !aCounts.is_object() || aFiles.size()+1!=aNames.size())
         throw std::runtime_error("Manifest inventory mismatch");
      std::set<std::string> aIds;
      std::size_t uRecords{};
      for(auto const& [strName,aHash]:aFiles.items()) {
         if(aStop.stop_requested()) throw std::runtime_error("Corpus import cancelled");
         if(strName=="manifest.json" || !aNames.contains(strName) ||
            CorpusHash(aStage/fs::path(strName))!=aHash.get<std::string>())
            throw std::runtime_error("Corpus manifest hash mismatch");
         if(!strName.ends_with(".jsonl")) continue;
         std::ifstream aInput(aStage/fs::path(strName));
         std::string strLine;
         std::size_t uCount{};
         while(std::getline(aInput,strLine)) {
            if(aStop.stop_requested()) throw std::runtime_error("Corpus import cancelled");
            auto const aRecord=json::parse(strLine);
            auto const strId=aRecord.at("id").get<std::string>();
            if(strId.empty() || !aIds.insert(strId).second)
               throw std::runtime_error("Duplicate or empty corpus record ID");
            ++uCount;
            }
         if(aInput.bad() || !aInput.eof() || aCounts.at(strName)!=uCount)
            throw std::runtime_error("Corpus record count mismatch");
         uRecords+=uCount;
         }
      for(auto const& [strName,aCount]:aCounts.items())
         if(!aFiles.contains(strName) || !strName.ends_with(".jsonl"))
            throw std::runtime_error("Unexpected corpus count");
      if(aStop.stop_requested()) throw std::runtime_error("Corpus import cancelled");
      std::ofstream aVerified(aStage/"import-verified.json");
      aVerified << json{{"schemaVersion",1},{"records",uRecords},{"manifest_sha256",CorpusHash(aStage/"manifest.json")}}.dump(2);
      aVerified.close();
      if(!aVerified) throw std::runtime_error("Cannot write import verification");
      pZip.reset();
      fs::rename(aStage,aTarget);
      return uRecords;
      }
   catch(...) {
      std::error_code aError;
      fs::remove_all(aStage,aError);
      throw;
      }
   }
}
