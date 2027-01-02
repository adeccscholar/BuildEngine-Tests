#pragma once
#include "Transcription.h"
#include <cmath>
#include <set>

namespace videodubb {
/** \brief Report framing candidates without inferring posture or scene semantics.
\details Geometry is evaluated against producer-specific thresholds. Ambiguous
or unobserved frames retain unknown shot identity and no synchronization weights.
\param aVisual Visual observations.
\param aProfile Producer configuration.
\param aOutput Output report.
\throw std::exception On invalid configuration or input.
*/
inline void AnalyzeShots(fs::path const& aVisual, fs::path const& aProfile,
                         fs::path const& aOutput) {
   auto const aSource=ReadRecord(aVisual);
   auto const aConfig=ReadRecord(aProfile);
   if(aSource.at("schemaVersion")!=5 || aSource.at("complete")!=true ||
      aConfig.at("schemaVersion")!=1 || aConfig.at("unknown_shot_policy")!="retain_unknown")
      throw std::runtime_error("Incompatible shot analysis input");
   auto const& aGeometry=aConfig.at("geometry");
   double const flInset=aGeometry.at("inset_max_height").get<double>();
   double const flWide=aGeometry.at("wide_max_height").get<double>();
   double const flLarge=aGeometry.at("large_min_height").get<double>();
   if(!(0<flInset && flInset<flWide && flWide<flLarge && flLarge<=1))
      throw std::runtime_error("Invalid framing thresholds");
   std::set<std::string> aIds;
   for(auto const& aShot:aConfig.at("shots"))
      if(!aIds.insert(aShot.at("id").get<std::string>()).second)
         throw std::runtime_error("Duplicate shot identifier");
   json aResults=json::array();
   for(auto const& aFrame:aSource.at("frames")) {
      auto const& aPeople=aFrame.at("person_candidates");
      std::string strFraming="unknown";
      std::string strReason=aSource.at("person_detection_available").get<bool>()?
         "no_person_candidate":"person_detector_unavailable";
      json aCandidates=json::array();
      if(aPeople.size()>1) strReason="multiple_person_candidates";
      else if(aPeople.size()==1) {
         double const flHeight=aPeople[0].at("height").get<double>();
         if(!std::isfinite(flHeight) || flHeight<=0 || flHeight>1)
            throw std::runtime_error("Invalid normalized person height");
         if(flHeight<=flInset) strFraming="small";
         else if(flHeight<=flWide) strFraming="wide";
         else if(flHeight>=flLarge) strFraming="large";
         else strFraming="medium";
         for(auto const& aShot:aConfig.at("shots")) {
            auto const strExpected=aShot.at("person").at("framing").get<std::string>();
            if(strExpected==strFraming || (strFraming=="small" &&
               (strExpected=="inset" || strExpected=="wide")))
               aCandidates.push_back(aShot.at("id"));
            }
         strReason="geometry_only";
         }
      aResults.push_back({{"pts_us",aFrame.at("pts_us")},
         {"scene_change_candidate",aFrame.at("scene_change_candidate")},
         {"framing_candidate",strFraming},{"shot_candidates",aCandidates},
         {"shot_id",nullptr},{"synchronization",nullptr},{"reason",strReason}});
      }
   Publish(aOutput,{{"schemaVersion",1},{"complete",true},
      {"profile_id",aConfig.at("id")},{"geometry",aGeometry},
      {"timeline","video-pts"},{"classification_qualified",false},{"frames",aResults}});
   }
}
