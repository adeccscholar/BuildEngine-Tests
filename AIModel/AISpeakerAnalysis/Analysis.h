#pragma once
#include "../VideoDubb/MediaPreparation.h"
#include <cmath>
#include <cstdint>
#include <array>
#include <vector>
#include <string>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <algorithm>

namespace adecc::ai::speaker_analysis {
namespace fs=std::filesystem;
using json=nlohmann::json;

/** \brief Locate acoustic activity in an existing VideoDubb PCM extraction.
\details This is a deterministic energy gate, NOT a neural VAD, voice
diarization model, or a speaker identity decision. Unknown intervals remain
unassigned until an identification model and human qualification are available.
\param aPCM Completed 16-kHz mono signed PCM extraction directory.
\returns Reproducible sample-coordinate observations and provenance.
\throw std::exception On incomplete or invalid source material.
*/
inline json Analyze(fs::path const& aPCM) {
   using videodubb::preparation::Load;
   using videodubb::preparation::Fingerprint;
   auto const aManifest=Load(aPCM/"manifest.json");
   if(aManifest.at("complete")!=true || aManifest.at("sample_rate")!=16000 ||
      aManifest.at("channels")!=1 || aManifest.at("format")!="s16le")
      throw std::runtime_error("Unsupported PCM for acoustic speaker analysis");
   auto const uCount=aManifest.at("segment_count").get<std::size_t>();
   if(!uCount) throw std::runtime_error("Empty source");
   json aIntervals=json::array(),aEvidence=json::array();
   bool bActive=false;
   int64_t iCandidateStart=0,iCandidateEnd=0,iPrevEnd=0;
   std::string strSourcePrefix;
   constexpr int64_t iGapTolerance=3200; // 200 ms
   constexpr int64_t iMinDuration=3200;  // 200 ms
   auto Flush=[&]() {
      if(bActive && iCandidateEnd-iCandidateStart>=iMinDuration) {
         auto strId="acoustic-"+strSourcePrefix+"-"+
            std::to_string(iCandidateStart)+"-"+std::to_string(iCandidateEnd);
         aIntervals.push_back({{"candidate_id",strId},
            {"start_sample",iCandidateStart},{"end_sample",iCandidateEnd},
            {"speaker_id",nullptr},{"speaker_verified",false},
            {"classification","acoustic-activity-only"}});
      }
      bActive=false;
   };
   for(std::size_t u=0;u<uCount;++u) {
      auto const strName="segment-"+std::to_string(u)+".pcm";
      auto const aSegment=Load(aPCM/(strName+".json"));
      auto const iBegin=aSegment.at("start_sample").get<int64_t>();
      auto const iEnd=aSegment.at("end_sample").get<int64_t>();
      auto const aFile=aPCM/strName;
      if(iEnd<=iBegin || !fs::is_regular_file(aFile) ||
         fs::file_size(aFile)!=static_cast<uint64_t>(iEnd-iBegin)*2 ||
         (u>0 && iBegin<iPrevEnd))
         throw std::runtime_error("Invalid source sample timeline");
      auto const strHash=Fingerprint(aFile);
      if(u==0) strSourcePrefix=strHash.substr(0,12);
      aEvidence.push_back({{"file",strName},{"sha256",strHash},
         {"start_sample",iBegin},{"end_sample",iEnd}});
      if(u>0 && iBegin!=iPrevEnd) Flush();
      std::ifstream aInput(aFile,std::ios::binary);
      std::array<int16_t,320> arrSamples{};
      int64_t iOffset=0;
      while(iOffset<iEnd-iBegin) {
         auto const uSamples=static_cast<std::size_t>(
            std::min<int64_t>(arrSamples.size(),iEnd-iBegin-iOffset));
         aInput.read(reinterpret_cast<char*>(arrSamples.data()),
            static_cast<std::streamsize>(uSamples*2));
         if(!aInput) throw std::runtime_error("PCM analysis read failure");
         double flSquare=0;
         for(std::size_t i=0;i<uSamples;++i) {
            double const fl=static_cast<double>(arrSamples[i])/32768.0;
            flSquare+=fl*fl;
         }
         auto const iFrameStart=iBegin+iOffset;
         auto const iFrameEnd=iFrameStart+static_cast<int64_t>(uSamples);
         bool const bSound=std::sqrt(flSquare/uSamples)>=0.00316227766;
         if(bSound) {
            if(bActive && iFrameStart-iCandidateEnd>iGapTolerance) Flush();
            if(!bActive) {
               iCandidateStart=iFrameStart;
               bActive=true;
            }
            iCandidateEnd=iFrameEnd;
         }
         else if(bActive && iFrameEnd-iCandidateEnd>iGapTolerance) Flush();
         iOffset+=static_cast<int64_t>(uSamples);
      }
      iPrevEnd=iEnd;
   }
   Flush();
   return {{"schemaVersion",1},{"complete",true},
      {"algorithm","pcm-acoustic-activity-v1"},
      {"sample_rate",16000},{"threshold_rms",0.00316227766},
      {"speaker_diarization_qualified",false},
      {"speaker_identification_qualified",false},
      {"speech_classification",false},
      {"overlap_detection_qualified",false},
      {"source_segments",aEvidence},{"candidate_intervals",aIntervals}};
}

/** \brief Publish an idempotent acoustic analysis.
\details Existing results are reused only if evidence and intervals remain identical.
\param aPCM Source PCM directory.
\param aOutput Exact analysis JSON destination.
\throw std::exception On invalid or changed source evidence.
*/
inline void AnalyzeTo(fs::path const& aPCM,fs::path const& aOutput) {
   auto const aCurrent=Analyze(aPCM);
   if(fs::exists(aOutput)) {
      if(videodubb::preparation::Load(aOutput)!=aCurrent)
         throw std::runtime_error("Acoustic analysis differs; existing evidence retained");
      return;
   }
   videodubb::preparation::Publish(aOutput,aCurrent);
}
} // namespace adecc::ai::speaker_analysis
