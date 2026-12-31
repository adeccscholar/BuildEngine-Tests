#pragma once
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <stdexcept>

namespace adecc::knowledge {
using json = nlohmann::json;
namespace fs = std::filesystem;

/** \brief Load a knowledge snapshot.
\param aPath Snapshot path.
\returns Parsed JSON.
\throw std::exception On invalid input.
*/
inline json Load(fs::path const& aPath) {
   std::ifstream aFile(aPath);
   if(!aFile) throw std::runtime_error("Cannot open knowledge snapshot");
   auto aData = json::parse(aFile);
   if(aData.at("schemaVersion") != 1) throw std::runtime_error("Unsupported knowledge schema");
   return aData;
   }

/** \brief Normalize ASCII case and separators, preserving UTF-8 bytes.
\param svText Input text.
\returns Normalized text.
\note Unicode case folding is not implemented.
*/
inline std::string Normalize(std::string_view svText) {
   std::string strResult;
   for(unsigned char ch : svText) {
      if(ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
      if(ch < 128 && !((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')))
         ch = ' ';
      if(ch != ' ' || (!strResult.empty() && strResult.back() != ' '))
         strResult += static_cast<char>(ch);
      }
   if(!strResult.empty() && strResult.back() == ' ') strResult.pop_back();
   return strResult;
   }

/** \brief Select bounded, ranked evidence from both seed formats.
\details Exact normalized phrase matches seed retrieval; one relation hop adds context.
The byte budget bounds serialized evidence, not model tokens.
\param aShared Shared technical snapshot.
\param aInitial Initial catalog snapshot.
\param svQuery Transcript or topic.
\param svDomain Optional domain filter.
\param uLimit Maximum evidence records.
\param uBytes Maximum serialized evidence bytes.
\returns Evidence JSON array with source and approval status.
\throw std::exception On malformed snapshots.
*/
inline json Select(json const& aShared, json const& aInitial, std::string_view svQuery,
                   std::string_view svDomain, std::size_t uLimit, std::size_t uBytes) {
   struct Entry {
      json aRecord;
      int iScore = 0;
      };
   std::map<std::string, Entry> mpEntries;
   auto const strQuery = " " + Normalize(svQuery) + " ";
   auto Match = [&](std::string const& strLabel) {
      auto const strNorm = Normalize(strLabel);
      return !strNorm.empty() && strQuery.find(" " + strNorm + " ") != std::string::npos;
      };
   auto Add = [&](std::string const& strId, json aRecord, int iScore) {
      if(!mpEntries.emplace(strId, Entry{std::move(aRecord), iScore}).second)
         throw std::runtime_error("Duplicate knowledge ID: " + strId);
      };
   for(auto const& aTerm : aShared.at("terms")) {
      auto const strId = aTerm.at("id").get<std::string>();
      auto const strDomain = aTerm.at("domain").get<std::string>();
      if(!svDomain.empty() && strDomain != svDomain) continue;
      int iScore = Match(aTerm.at("canonical").get<std::string>()) ? 100 : 0;
      for(auto const& aLabel : aTerm.at("labels"))
         if(Match(aLabel.get<std::string>())) iScore = std::max(iScore, 90);
      Add(strId, aTerm, iScore);
      }
   for(auto const& aForm : aShared.at("phonetics")) {
      auto it = mpEntries.find(aForm.at("term").get<std::string>());
      if(it != mpEntries.end() && Match(aForm.at("form").get<std::string>())) {
         it->second.iScore = std::max(it->second.iScore, 70);
         it->second.aRecord["matched_phonetic_candidate"] = aForm;
         }
      }
   std::set<std::string> aDirect;
   for(auto const& [strId, aEntry] : mpEntries)
      if(aEntry.iScore > 0) aDirect.insert(strId);
   for(auto const& aRelation : aShared.at("relations")) {
      auto const strFrom = aRelation.at("from").get<std::string>();
      auto const strTo = aRelation.at("to").get<std::string>();
      if(!mpEntries.contains(strFrom) || !mpEntries.contains(strTo)) continue;
      if(aDirect.contains(strFrom) || aDirect.contains(strTo)) {
         for(auto const& strId : {strFrom, strTo}) {
            auto& aEntry = mpEntries.at(strId);
            aEntry.iScore = std::max(aEntry.iScore, 20);
            aEntry.aRecord["matched_relations"].push_back(aRelation);
            }
         }
      }
   if(svDomain.empty() || svDomain == "buildengine") {
      for(auto const& aSource : aInitial.at("sources")) {
         auto const strSource = aSource.at("source").get<std::string>();
         for(auto aTerm : aSource.at("terms")) {
            auto const strLabel = aTerm.at("canonical").get<std::string>();
            if(!Match(strLabel)) continue;
            auto const strId = "catalog:" + strSource + ":" + strLabel;
            aTerm["id"] = strId;
            aTerm["source"] = strSource;
            aTerm["revision"] = aSource.at("revision");
            Add(strId, std::move(aTerm), 110);
            }
         }
      }
   if(svDomain.empty() || svDomain == "cpp" || svDomain == "architecture" || svDomain == "math") {
      auto const& aBook = aInitial.at("book");
      for(auto aTerm : aBook.at("terms")) {
         auto const strLabel = aTerm.at("canonical").get<std::string>();
         if(!Match(strLabel)) continue;
         auto const strId = "book:" + strLabel;
         aTerm["id"] = strId;
         aTerm["source"] = aBook.at("source");
         aTerm["scope"] = aBook.at("scope");
         Add(strId, std::move(aTerm), 100);
         }
      }
   if(svDomain.empty() || svDomain == "buildengine") {
      for(auto aObservation : aInitial.at("observations")) {
         auto const strHeard = aObservation.at("heard").get<std::string>();
         if(!Match(strHeard)) continue;
         auto const strId = "observation:" + strHeard;
         aObservation["id"] = strId;
         aObservation["source"] = "initial-terminology.json";
         Add(strId, std::move(aObservation), 80);
         }
      }
   std::vector<Entry const*> vecRanked;
   for(auto const& [strId, aEntry] : mpEntries)
      if(aEntry.iScore > 0) vecRanked.push_back(&aEntry);
   std::stable_sort(vecRanked.begin(), vecRanked.end(), [](Entry const* pLeft, Entry const* pRight) {
      return pLeft->iScore > pRight->iScore;
      });
   json aResult = json::array();
   if(uBytes < 2) throw std::runtime_error("Evidence budget too small");
   std::size_t uUsed = 2;
   for(auto const* pEntry : vecRanked) {
      if(aResult.size() >= uLimit) break;
      auto aRecord = pEntry->aRecord;
      aRecord["retrieval_score"] = pEntry->iScore;
      auto const uSize = aRecord.dump().size() + (aResult.empty() ? 0 : 1);
      if(uSize > uBytes - uUsed) continue;
      uUsed += uSize;
      aResult.push_back(std::move(aRecord));
      }
   return aResult;
   }
}
