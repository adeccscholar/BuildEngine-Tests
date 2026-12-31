#pragma once
#include "Assembly.h"
#include <iomanip>
#include <sstream>

namespace videodubb {
/** \brief Measure PCM activity without changing the source timeline.
\details Twenty millisecond frames provide energy statistics, not speech classification.
\param aInput Completed PCM extraction.
\param aOutput New analysis directory.
\throw std::exception On invalid input or persistence failure.
*/
inline void AnalyzeAudio(fs::path const& aInput, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("complete") != true || aManifest.at("sample_rate") != 16000 ||
      aManifest.at("channels") != 1 || aManifest.at("format") != "s16le")
      throw std::runtime_error("Invalid PCM extraction");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const aAudio = ReadSegment(aInput,uId);
      std::size_t uFrames = 0;
      double flMaximum = 0;
      std::size_t uSilent = 0, uQuiet = 0;
      for(std::size_t u = 0; u < aAudio.vecSamples.size(); u += 320) {
         auto const uEnd = std::min(u+320,aAudio.vecSamples.size());
         double flSum = 0, flPeak = 0;
         for(auto v = u; v < uEnd; ++v) {
            double const fl = aAudio.vecSamples[v];
            flSum += fl*fl;
            flPeak = std::max(flPeak,std::abs(fl));
            }
         auto const flRms = std::sqrt(flSum / (uEnd-u));
         bool const bSilent = flPeak == 0;
         bool const bQuiet = flRms < 0.00316227766;
         uSilent += bSilent;
         uQuiet += bQuiet;
         ++uFrames;
         flMaximum = std::max(flMaximum,flPeak);
         }
      Publish(aOutput / ("segment-"+std::to_string(uId)+".json"),
         {{"id",uId},{"frame_count",uFrames},{"peak",flMaximum},{"silent_frames",uSilent},{"quiet_frames",uQuiet}});
      }
   Publish(aOutput / "manifest.json",{{"schemaVersion",1},{"complete",true},
      {"segment_count",uCount},{"extraction",aManifest},{"speech_classification",false}});
   }

/** \brief Reconstruct a review transcript using confirmed terminology only.
\details Model proposals are preserved separately and never silently approved.
\param aInput Completed correction directory.
\param aOutput New reconstruction directory.
\throw std::exception On inconsistent records or persistence failure.
*/
inline void Reconstruct(fs::path const& aInput, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("complete") != true) throw std::runtime_error("Incomplete correction");
   auto const uCount = aManifest.at("assembly").at("segment_count").get<std::size_t>();
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   std::ofstream aText(aOutput / "transcript.txt.partial");
   if(!aText) throw std::runtime_error("Cannot create transcript");
   std::size_t uApplied = 0, uDuplicates = 0;
   json aPrevious = json::array();
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const aRecord = ReadRecord(aInput / ("segment-"+std::to_string(uId)+".json"));
      auto const& aSource = aRecord.at("source");
      auto aSegment = aSource.at("segment");
      if(aRecord.at("id") != uId || aSegment.at("id") != uId)
         throw std::runtime_error("Segment mismatch");
      json aKept = json::array(), aRemoved = json::array();
      for(auto& aSpan : aSegment.at("spans")) {
         auto const strOriginal = aSpan.at("text").get<std::string>();
         auto strText = strOriginal;
         json aApplied = json::array();
         for(auto const& aEvidence : aSource.at("evidence")) {
            if(!aEvidence.value("verified",false) || !aEvidence.contains("heard") ||
               !aEvidence.contains("candidate")) continue;
            auto const strHeard = aEvidence.at("heard").get<std::string>();
            auto const strCandidate = aEvidence.at("candidate").get<std::string>();
            if(strHeard.empty() || strHeard == strCandidate) continue;
            auto Boundary = [](char ch) {
               auto const u = static_cast<unsigned char>(ch);
               return u < 128 && !((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') ||
                  (u >= '0' && u <= '9') || u == '_');
               };
            auto uPos = strText.find(strHeard);
            if(uPos == std::string::npos || strText.find(strHeard,uPos+strHeard.size()) != std::string::npos ||
               (uPos && !Boundary(strText[uPos-1])) ||
               (uPos+strHeard.size() < strText.size() && !Boundary(strText[uPos+strHeard.size()]))) continue;
            strText.replace(uPos,strHeard.size(),strCandidate);
            aApplied.push_back(aEvidence);
            ++uApplied;
            }
         aSpan["original_text"] = strOriginal;
         aSpan["text"] = strText;
         aSpan["applied_terms"] = std::move(aApplied);
         auto const iStart = aSpan.at("start_sample").get<int64_t>();
         auto const iEnd = aSpan.at("end_sample").get<int64_t>();
         auto Duplicate = [&](json const& aPrior) {
            return aPrior.at("text") == strText &&
               aPrior.at("start_sample").get<int64_t>() < iEnd &&
               iStart < aPrior.at("end_sample").get<int64_t>();
            };
         if(std::ranges::any_of(aPrevious,Duplicate) || std::ranges::any_of(aKept,Duplicate)) {
            aRemoved.push_back(aSpan);
            ++uDuplicates;
            }
         else {
            aKept.push_back(aSpan);
            aText << strText << '\n';
            }
         }
      aPrevious = aKept;
      aSegment["spans"] = std::move(aKept);
      Publish(aOutput / ("segment-"+std::to_string(uId)+".json"),
         {{"id",uId},{"removed_overlapping_duplicates",aRemoved},{"segment",aSegment},{"review_proposals",aRecord.at("edits")},
          {"flags",aSource.at("flags")},{"correction_status",aRecord.at("status")}});
      }
   aText.close();
   if(!aText) throw std::runtime_error("Transcript write failed");
   fs::rename(aOutput / "transcript.txt.partial",aOutput / "transcript.txt");
   Publish(aOutput / "manifest.json",{{"schemaVersion",1},{"complete",true},
      {"segment_count",uCount},{"removed_overlapping_duplicates",uDuplicates},{"confirmed_edits",uApplied},{"model_proposals_applied",false},
      {"correction",aManifest}});
   }
}
