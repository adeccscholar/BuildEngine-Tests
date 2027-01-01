#pragma once
#include "Transcription.h"
#include <numeric>

namespace videodubb {
/** \brief Measure candidate fundamental frequency and energy.
\details Normalized autocorrelation on decimated, mean-centered PCM.
\param aAudio Source segment at 16 kHz.
\returns Time-indexed acoustic observations, not speaker identification.
*/
inline json MeasureProsody(AudioSegment const& aAudio) {
   json aFrames=json::array();
   for(std::size_t u=0;u+640<=aAudio.vecSamples.size();u+=320) {
      double flEnergy=0,flMean=0;
      for(std::size_t v=0;v<640;++v) {
         double const fl=aAudio.vecSamples[u+v];
         flEnergy+=fl*fl;
         flMean+=fl;
         }
      flMean/=640;
      double const flRms=std::sqrt(flEnergy/640);
      std::vector<double> vecCorrelation(116,0);
      if(flRms>=0.00316227766) {
         for(std::size_t l=8;l<vecCorrelation.size();++l) {
            double flCross=0,flLeft=0,flRight=0;
            for(std::size_t v=0;v<320-l;++v) {
               double const x=aAudio.vecSamples[u+2*v]-flMean;
               double const y=aAudio.vecSamples[u+2*(v+l)]-flMean;
               flCross+=x*y; flLeft+=x*x; flRight+=y*y;
               }
            if(flLeft>0 && flRight>0) vecCorrelation[l]=flCross/std::sqrt(flLeft*flRight);
            }
         }
      double flBest=0;
      for(std::size_t l=16;l<115;++l)
         if(vecCorrelation[l]>=vecCorrelation[l-1] && vecCorrelation[l]>=vecCorrelation[l+1])
            flBest=std::max(flBest,vecCorrelation[l]);
      std::size_t uLag=0;
      if(flBest>=0.65)
         for(std::size_t l=16;l<115;++l)
            if(vecCorrelation[l]>=vecCorrelation[l-1] && vecCorrelation[l]>=vecCorrelation[l+1] &&
               vecCorrelation[l]>=std::max(0.65,0.9*flBest)) { uLag=l; break; }
      aFrames.push_back({{"start_sample",aAudio.iStart+static_cast<int64_t>(u)},
         {"end_sample",aAudio.iStart+static_cast<int64_t>(u+640)},
         {"rms",flRms},{"quiet",flRms<0.00316227766},
         {"f0_hz",uLag?json(8000.0/uLag):json(nullptr)},
         {"periodicity",uLag?vecCorrelation[uLag]:0.0}});
      }
   return aFrames;
   }

/** \brief Persist source prosody and an acoustic profile candidate.
\details Reuses completed segment measurements when PCM size and modification time match.
No speaker isolation or neural voice cloning is claimed.
\param aInput Completed PCM extraction.
\param aOutput Dedicated prosody workspace.
\throw std::exception On invalid input or persistence failure.
*/
inline void AnalyzeProsody(fs::path const& aInput,fs::path const& aOutput) {
   auto const aManifest=ReadRecord(aInput/"manifest.json");
   if(aManifest.at("complete")!=true || aManifest.at("sample_rate")!=16000 ||
      aManifest.at("channels")!=1 || aManifest.at("format")!="s16le")
      throw std::runtime_error("Invalid prosody source");
   fs::create_directories(aOutput);
   auto const aIdentityPath=aOutput/"source.json";
   json const aIdentity={{"revision",1},{"extraction",aManifest}};
   if(fs::exists(aIdentityPath)) {
      if(ReadRecord(aIdentityPath)!=aIdentity) throw std::runtime_error("Prosody source changed");
      }
   else {
      if(!fs::is_empty(aOutput)) throw std::runtime_error("Unknown prosody workspace");
      Publish(aIdentityPath,aIdentity);
      }
   std::vector<double> vecPitch,vecEnergy;
   std::size_t uFrames=0,uQuiet=0;
   auto const uCount=aManifest.at("segment_count").get<std::size_t>();
   for(std::size_t uId=0;uId<uCount;++uId) {
      auto const aAudio=ReadSegment(aInput,uId);
      auto const aPath=aOutput/("segment-"+std::to_string(uId)+".json");
      auto const aPCM=aInput/("segment-"+std::to_string(uId)+".pcm");
      json const aKey={{"id",uId},{"start_sample",aAudio.iStart},{"end_sample",aAudio.iEnd},
         {"size",fs::file_size(aPCM)},{"write_time",fs::last_write_time(aPCM).time_since_epoch().count()}};
      json aRecord;
      if(fs::exists(aPath)) {
         aRecord=ReadRecord(aPath);
         if(aRecord.at("key")!=aKey) throw std::runtime_error("Prosody PCM changed");
         }
      else {
         aRecord={{"key",aKey},{"frames",MeasureProsody(aAudio)}};
         Publish(aPath,aRecord);
         }
      for(auto const& aFrame:aRecord.at("frames")) {
         ++uFrames;
         if(aFrame.at("quiet").get<bool>()) ++uQuiet;
         else vecEnergy.push_back(aFrame.at("rms").get<double>());
         if(!aFrame.at("f0_hz").is_null()) vecPitch.push_back(aFrame.at("f0_hz").get<double>());
         }
      std::cerr << "Prosody " << uId+1 << "/" << uCount << '\n';
      }
   auto Quantiles=[](std::vector<double>& vec) -> json {
      if(vec.empty()) return nullptr;
      std::sort(vec.begin(),vec.end());
      return {{"p10",vec[(vec.size()-1)/10]},{"median",vec[(vec.size()-1)/2]},
         {"p90",vec[(vec.size()-1)*9/10]}};
      };
   json const aProfile={{"schemaVersion",1},{"complete",true},{"segment_count",uCount},
      {"status","acoustic-profile-candidate"},{"speaker_verified",false},{"frame_samples",640},
      {"hop_samples",320},{"sample_rate",16000},{"frames",uFrames},{"quiet_frames",uQuiet},
      {"periodic_frames",vecPitch.size()},{"f0_hz",Quantiles(vecPitch)},{"active_rms",Quantiles(vecEnergy)}};
   auto const aProfilePath=aOutput/"manifest.json";
   if(fs::exists(aProfilePath)) {
      if(ReadRecord(aProfilePath)!=aProfile) throw std::runtime_error("Prosody profile changed");
      }
   else Publish(aProfilePath,aProfile);
   }
}
