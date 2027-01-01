#pragma once
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <cstdint>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace adecc::ai::speaker {
namespace fs = std::filesystem;
using json = nlohmann::json;

/** \brief Write a JSON document atomically.
\details Existing documents are never overwritten in place.
\param aPath Destination file.
\param aValue Complete JSON document.
\throw std::runtime_error On an I/O failure.
*/
inline void Store(fs::path const& aPath, json const& aValue) {
   fs::create_directories(aPath.parent_path());
   auto aTemporary = aPath;
   aTemporary += ".partial";
   if(fs::exists(aTemporary)) throw std::runtime_error("Incomplete write exists: " + aTemporary.string());
   {
      std::ofstream aFile(aTemporary, std::ios::binary);
      aFile << aValue.dump(2) << '\n';
      aFile.flush();
      if(!aFile) throw std::runtime_error("Cannot write " + aTemporary.string());
   }
   fs::rename(aTemporary, aPath);
}

/** \brief Load a persisted speaker catalog.
\details The format is deliberately independent of any embedding model.
\param aRoot Catalog directory.
\returns Catalog with stable speaker identities.
\throw std::runtime_error On malformed catalog data.
*/
inline json Load(fs::path const& aRoot) {
   auto const aPath = aRoot / "speakers.json";
   if(!fs::exists(aPath))
      return {{"schemaVersion",1},{"speakers",json::array()},{"observations",json::array()}};
   std::ifstream aFile(aPath, std::ios::binary);
   json aCatalog = json::parse(aFile);
   if(aCatalog.at("schemaVersion") != 1 || !aCatalog.at("speakers").is_array() ||
      !aCatalog.at("observations").is_array())
      throw std::runtime_error("Invalid speaker catalog");
   return aCatalog;
}

/** \brief Replace a catalog after a validated modification.
\details A backup is retained until the new document is published.
\param aRoot Catalog directory.
\param aCatalog New catalog document.
\throw std::runtime_error On an I/O error.
*/
inline void Save(fs::path const& aRoot, json const& aCatalog) {
   auto const aFile = aRoot / "speakers.json";
   auto const aBackup = aRoot / "speakers.json.previous";
   if(fs::exists(aBackup)) throw std::runtime_error("Unresolved catalog backup");
   if(fs::exists(aFile)) fs::rename(aFile, aBackup);
   try {
      Store(aFile, aCatalog);
   }
   catch(...) {
      if(fs::exists(aBackup)) fs::rename(aBackup, aFile);
      throw;
   }
   if(fs::exists(aBackup)) fs::remove(aBackup);
}

/** \brief Register a stable speaker identity.
\details Repeated registration with the same ID and name is a no-op.
\param aCatalog Mutable catalog.
\param strId Stable caller supplied identifier.
\param strName Confirmed display name, or empty for unknown speakers.
\throw std::runtime_error On conflicting identity data.
*/
inline void Register(json& aCatalog, std::string const& strId, std::string const& strName) {
   if(strId.empty()) throw std::runtime_error("Speaker ID must not be empty");
   for(auto& aSpeaker : aCatalog.at("speakers")) {
      if(aSpeaker.at("id") != strId) continue;
      if(aSpeaker.value("name",std::string{}) == strName) return;
      throw std::runtime_error("Speaker already exists; use qualify");
   }
   aCatalog["speakers"].push_back({{"id",strId},{"name",strName},
      {"qualified",!strName.empty()}});
}

/** \brief Resolve a stable speaker ID through qualified aliases.
\details Alias cycles and missing targets are rejected instead of silently
creating an alternative speaker identity.
\param aCatalog Speaker catalog.
\param strId Existing ID or alias.
\returns Canonical non-aliased speaker ID.
\throw std::runtime_error On unknown identity or an alias cycle.
*/
inline std::string Canonical(json const& aCatalog,std::string const& strId) {
   auto strCurrent=strId;
   auto const uLimit=aCatalog.at("speakers").size();
   for(std::size_t uDepth=0;uDepth<=uLimit;++uDepth) {
      bool bFound=false;
      for(auto const& aSpeaker:aCatalog.at("speakers")) {
         if(aSpeaker.at("id")!=strCurrent) continue;
         bFound=true;
         if(!aSpeaker.contains("aliasOf")) return strCurrent;
         strCurrent=aSpeaker.at("aliasOf").get<std::string>();
         if(strCurrent.empty()) throw std::runtime_error("Empty speaker alias");
         break;
      }
      if(!bFound) throw std::runtime_error("Unknown speaker ID or broken alias");
   }
   throw std::runtime_error("Cyclic speaker aliases");
}

/** \brief Confirm or correct a speaker's display name.
\details Stable IDs and accumulated observations remain unchanged.
\param aCatalog Mutable catalog.
\param strId Existing speaker identifier.
\param strName Nonempty verified display name.
\throw std::runtime_error On invalid input or missing identity.
*/
inline void Qualify(json& aCatalog, std::string const& strId, std::string const& strName) {
   if(strName.empty()) throw std::runtime_error("Qualified name must not be empty");
   auto const strCanonical=Canonical(aCatalog,strId);
   for(auto& aSpeaker : aCatalog.at("speakers")) {
      if(aSpeaker.at("id") != strCanonical) continue;
      aSpeaker["name"] = strName;
      aSpeaker["qualified"] = true;
      return;
   }
   throw std::runtime_error("Unknown speaker ID");
}

/** \brief Record a model-specific observation at most once.
\details No embedding is fabricated: observations can be qualified before enrollment.
\param aCatalog Mutable catalog.
\param strId Existing speaker ID.
\param strSourceHash Source media content fingerprint.
\param strRange Stable source sample range identifier.
\param strModel Exact identification model identity.
\returns True if a new observation was inserted.
\throw std::runtime_error On invalid identifiers.
*/
inline bool Observe(json& aCatalog, std::string const& strId,
                    std::string const& strSourceHash, std::string const& strRange,
                    std::string const& strModel) {
   if(strSourceHash.empty() || strRange.empty() || strModel.empty())
      throw std::runtime_error("Observation provenance is incomplete");
   auto const strCanonical=Canonical(aCatalog,strId);
   for(auto const& aObservation : aCatalog.at("observations"))
      if(aObservation.at("source") == strSourceHash &&
         aObservation.at("range") == strRange &&
         aObservation.at("model") == strModel) {
         if(aObservation.at("speaker") != strCanonical)
            throw std::runtime_error("Observation already belongs to another speaker");
         return false;
      }
   aCatalog["observations"].push_back({{"speaker",strCanonical},{"source",strSourceHash},
      {"range",strRange},{"model",strModel},{"qualified",false}});
   return true;
}

/** \brief Resolve an unknown speaker into an existing identity.
\details The source ID is preserved as an alias; every observation is reassigned
without adding duplicate evidence.
\param aCatalog Mutable catalog.
\param strSource Existing candidate ID.
\param strTarget Existing confirmed speaker ID.
\throw std::runtime_error On missing or identical IDs.
*/
inline void Merge(json& aCatalog, std::string const& strSource, std::string const& strTarget) {
   if(strSource == strTarget) throw std::runtime_error("Speaker IDs must differ");
   if(Canonical(aCatalog,strTarget)!=strTarget)
      throw std::runtime_error("Merge target must be canonical");
   auto const strResolvedSource=Canonical(aCatalog,strSource);
   if(strResolvedSource==strTarget) return;
   if(strResolvedSource!=strSource)
      throw std::runtime_error("Source already merged into another speaker");
   bool bTarget=false;
   for(auto const& aSpeaker:aCatalog.at("speakers"))
      if(aSpeaker.at("id")==strTarget && aSpeaker.value("qualified",false)) bTarget=true;
   if(!bTarget) throw std::runtime_error("Merge target must be qualified");
   for(auto& aSpeaker : aCatalog.at("speakers"))
      if(aSpeaker.at("id") == strSource) aSpeaker["aliasOf"] = strTarget;
   for(auto& aObservation : aCatalog.at("observations"))
      if(aObservation.at("speaker") == strSource) aObservation["speaker"] = strTarget;
}
} // namespace adecc::ai::speaker
