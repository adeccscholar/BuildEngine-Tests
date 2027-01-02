#pragma once
#include "Prosody.h"
#include <algorithm>
#include <cmath>

namespace videodubb {
/** \brief Associate measured source prosody with reconstructed German sentences.
\details Uses frame centers on the canonical audio sample timeline. Invalid sentence
intervals are retained but not measured. No emotion or speaker identity is inferred.
\param aGerman Reconstructed German workspace.
\param aProsody Source prosody workspace.
\param aOutput Diagnostic report path.
\throw std::exception On invalid input or persistence failure.
*/
inline void AnalyzeSentenceProsody(fs::path const& aGerman, fs::path const& aProsody,
                                   fs::path const& aOutput) {
   auto const aTranscript=ReadRecord(aGerman/"transcript-de.json");
   auto const aManifest=ReadRecord(aProsody/"manifest.json");
   if(aTranscript.at("sample_rate")!=16000 || aManifest.at("sample_rate")!=16000 ||
      aTranscript.at("timeline")!="canonical-trimmed-audio" || aManifest.at("complete")!=true)
      throw std::runtime_error("Incompatible sentence prosody timelines");
   struct Observation {
      int64_t iStart=0,iEnd=0;
      bool bValid=false;
      std::size_t uFrames=0,uQuiet=0;
      std::vector<double> vecRms,vecPitch;
      json aCurve=json::array();
      };
   std::vector<Observation> vecObservations;
   auto const& aSentences=aTranscript.at("sentences");
   int64_t iPreviousEnd=0;
   for(auto const& aSentence:aSentences) {
      Observation a;
      a.iStart=aSentence.at("start_sample").get<int64_t>();
      a.iEnd=aSentence.at("end_sample").get<int64_t>();
      a.bValid=a.iStart>=iPreviousEnd && a.iEnd>a.iStart;
      iPreviousEnd=std::max(iPreviousEnd,a.iEnd);
      vecObservations.push_back(std::move(a));
      }
   std::size_t uSentence=0;
   int64_t iPreviousCenter=-1;
   auto const uCount=aManifest.at("segment_count").get<std::size_t>();
   for(std::size_t u=0;u<uCount;++u) {
      auto const aRecord=ReadRecord(aProsody/("segment-"+std::to_string(u)+".json"));
      for(auto const& aFrame:aRecord.at("frames")) {
         auto const iStart=aFrame.at("start_sample").get<int64_t>();
         auto const iEnd=aFrame.at("end_sample").get<int64_t>();
         if(iStart<0 || iEnd<=iStart) throw std::runtime_error("Invalid prosody frame");
         auto const iCenter=iStart+(iEnd-iStart)/2;
         if(iCenter<=iPreviousCenter) throw std::runtime_error("Unordered prosody frames");
         iPreviousCenter=iCenter;
         while(uSentence<vecObservations.size() &&
               (!vecObservations[uSentence].bValid || iCenter>=vecObservations[uSentence].iEnd))
            ++uSentence;
         if(uSentence==vecObservations.size()) break;
         auto& a=vecObservations[uSentence];
         if(iCenter<a.iStart) continue;
         ++a.uFrames;
         a.aCurve.push_back({{"center_sample",iCenter},
            {"relative_sample",iCenter-a.iStart},
            {"relative_position",double(iCenter-a.iStart)/double(a.iEnd-a.iStart)},
            {"rms",aFrame.at("rms")},{"quiet",aFrame.at("quiet")},
            {"f0_hz",aFrame.at("f0_hz")},{"periodicity",aFrame.at("periodicity")}});
         if(aFrame.at("quiet").get<bool>()) ++a.uQuiet;
         else a.vecRms.push_back(aFrame.at("rms").get<double>());
         if(!aFrame.at("f0_hz").is_null()) a.vecPitch.push_back(aFrame.at("f0_hz").get<double>());
         }
      if(uSentence==vecObservations.size()) break;
      }
   auto Quantiles=[](std::vector<double>& vec) -> json {
      if(vec.empty()) return nullptr;
      std::sort(vec.begin(),vec.end());
      return {{"p10",vec[(vec.size()-1)/10]},{"median",vec[(vec.size()-1)/2]},
              {"p90",vec[(vec.size()-1)*9/10]}};
      };
   json aResults=json::array();
   for(std::size_t u=0;u<vecObservations.size();++u) {
      auto& a=vecObservations[u];
      aResults.push_back({{"sentence_id",aSentences[u].at("id")},
         {"start_sample",a.iStart},{"end_sample",a.iEnd},{"interval_valid",a.bValid},
         {"frames",a.uFrames},{"quiet_fraction",a.uFrames?json(double(a.uQuiet)/a.uFrames):json(nullptr)},
         {"periodic_frames",a.vecPitch.size()},{"active_rms",Quantiles(a.vecRms)},
         {"f0_hz",Quantiles(a.vecPitch)},{"curve",std::move(a.aCurve)}});
      }
   Publish(aOutput,{{"schemaVersion",2},{"complete",true},{"sample_rate",16000},
      {"timeline","canonical-trimmed-audio"},{"assignment","frame-center"},
      {"emotion_qualified",false},{"speaker_qualified",false},
      {"source_timing_valid",aTranscript.at("timing_valid")},{"source_issues",aTranscript.at("issues")},
      {"sentences",aResults}});
   }
}
