#pragma once
#include "SpeechPlan.h"
#include "Prosody.h"
#include <algorithm>
#include <cmath>
#include <ranges>
#include <iostream>
#include "../QwenVoice/VoiceProfile.h"
#include "../QwenVoice/WaveWriter.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace videodubb {

/** \brief Transfer bounded relative source dynamics to synthesized speech.
\details Uses coarse active-energy quantiles in normalized speech time,
not German phoneme timing. Silence and unvoiced target samples are preserved.
\param vecAudio Synthesized mono 24 kHz samples.
\param vecEnergy Active source RMS observations in chronological order.
\returns Applied processing metadata.
*/
inline json ApplyVoiceDynamics(std::vector<float>& vecAudio,
      std::vector<double> const& vecEnergy) {
   if(vecEnergy.size()<10 || vecAudio.size()<2400)
      return {{"applied",false},{"reason","insufficient observations"}};
   constexpr std::size_t uBins=8;
   std::vector<double> vecGain(uBins,1.0);
   auto vecSorted=vecEnergy;
   std::sort(vecSorted.begin(),vecSorted.end());
   double const flMedian=vecSorted[vecSorted.size()/2];
   if(flMedian<=0 || !std::isfinite(flMedian))
      return {{"applied",false},{"reason","invalid energy"}};
   for(std::size_t u=0;u<uBins;++u) {
      auto const uFirst=u*vecEnergy.size()/uBins;
      auto const uLast=(u+1)*vecEnergy.size()/uBins;
      double flSum=0;
      for(auto v=uFirst;v<uLast;++v) flSum+=vecEnergy[v];
      vecGain[u]=std::clamp(std::sqrt(flSum/(uLast-uFirst)/flMedian),0.75,1.25);
      }
   double flPeak=0;
   for(std::size_t u=0;u<vecAudio.size();++u) {
      double const flPosition=static_cast<double>(u)*(uBins-1)/(vecAudio.size()-1);
      auto const v=static_cast<std::size_t>(flPosition);
      double const flGain=std::lerp(vecGain[v],vecGain[std::min(v+1,uBins-1)],flPosition-v);
      vecAudio[u]=static_cast<float>(vecAudio[u]*flGain);
      flPeak=std::max(flPeak,std::abs(static_cast<double>(vecAudio[u])));
      }
   if(flPeak>0.98)
      for(auto& fl:vecAudio) fl=static_cast<float>(fl*0.98/flPeak);
   return {{"applied",true},{"gain",vecGain},{"peak_before_limit",flPeak}};
   }


/** \brief Synthesize translated segments with a confirmed local Qwen voice.
\details Consumes unchanged translation records and produces the existing
09-synthesis file and manifest contract. The caller must qualify the exact
talker/codec pair and enroll a voice profile before using this opt-in backend.
All speaker references are loaded once, not extracted for each segment.
Only the speaker embedding conditions cross-language synthesis; reference
codec frames and transcript are not passed to the synthesizer.
\param aInput Complete translated text directory.
\param aOutput New synthesis directory.
\param aModelRoot AIModelComposer managed model directory.
\param aCatalogRoot Local speaker identity catalog.
\param strSpeakerId Canonical confirmed speaker ID.
\param strDevice GGML backend (for example Vulkan1).
\param aProsody Completed source acoustic observations.
\throw std::exception On unqualified reference, incomplete coverage or synthesis.
*/
inline void SpeakQwen(fs::path const& aInput,fs::path const& aOutput,
      fs::path const& aModelRoot,fs::path const& aCatalogRoot,
      std::string const& strSpeakerId,std::string const& strDevice,
      fs::path const& aProsody) {
   namespace prep=videodubb::preparation;
   auto const aTranslation=ReadRecord(aInput/"manifest.json");
   if(aTranslation.at("complete")!=true ||
      !aTranslation.value("coverage_complete",false))
      throw std::runtime_error("Qwen synthesis requires complete translation coverage");
   auto const aModels=adecc::voice::profiles::ResolveModelPair(aModelRoot);
   auto const strTalkerSha=prep::Fingerprint(aModels.aTalker);
   auto const strCodecSha=prep::Fingerprint(aModels.aCodec);
   auto const aProfile=adecc::voice::profiles::Path(aCatalogRoot,strSpeakerId);
   std::string strReferenceText;
   auto const aReference=adecc::voice::profiles::Load(aCatalogRoot,strSpeakerId,
      strTalkerSha,strCodecSha,strReferenceText);
   if(!fs::create_directory(aOutput))
      throw std::runtime_error("Qwen synthesis output already exists");
   // Checkpoints live outside the stage directory, which the pipeline archives
   // on interruption. Exact input and output fingerprints govern reuse.
   auto const aCache=aOutput.parent_path()/"voice-checkpoints";
   fs::create_directories(aCache);
   json const aContract={{"revision",1},{"profile",prep::Fingerprint(aProfile)},
      {"talker",strTalkerSha},{"codec",strCodecSha},{"device",strDevice},
      {"abi",std::string(qt_version())},{"mode","embedding-relative-dynamics-v1"},
      {"prosody",prep::Fingerprint(aProsody/"manifest.json")}};
   std::ofstream aGerman(aOutput/"transcript-de.txt");
   std::ofstream aEnglish(aOutput/"transcript-en.txt");
   if(!aGerman || !aEnglish) throw std::runtime_error("Cannot open voice manuscripts");

   adecc::voice::VoiceSession aSession(
      aModels.aTalker.string(),aModels.aCodec.string(),strDevice);
   std::size_t const uCount=aTranslation.at("segment_count").get<std::size_t>();
   auto const aProsodyManifest=ReadRecord(aProsody/"manifest.json");
   if(aProsodyManifest.at("complete")!=true || aProsodyManifest.at("sample_rate")!=16000)
      throw std::runtime_error("Invalid source prosody manifest");
   std::vector<std::pair<int64_t,double>> vecSourceEnergy;
   for(std::size_t u=0;u<aProsodyManifest.at("segment_count").get<std::size_t>();++u) {
      auto const aFrames=ReadRecord(aProsody/("segment-"+std::to_string(u)+".json"));
      for(auto const& aFrame:aFrames.at("frames"))
         if(!aFrame.at("quiet").get<bool>())
            vecSourceEnergy.emplace_back(aFrame.at("start_sample").get<int64_t>(),aFrame.at("rms").get<double>());
      }
   std::sort(vecSourceEnergy.begin(),vecSourceEnergy.end());
   std::size_t uSpoken=0,uBlocked=0;
   for(std::size_t u=0;u<uCount;++u) {
      auto const strName="segment-"+std::to_string(u);
      auto const aRecord=ReadRecord(aInput/(strName+".json"));
      if(aRecord.at("id")!=u) throw std::runtime_error("Translation segment ID mismatch");
      auto const strGerman=aRecord.at("source_text").get<std::string>();
      auto const strEnglish=aRecord.at("target_text").get<std::string>();
      auto const strStatus=aRecord.at("status").get<std::string>();
      if(!strGerman.empty()) aGerman<<strGerman<<"\n\n";
      if(strStatus=="review") aEnglish<<strEnglish<<"\n\n";
      else if(strStatus!="empty") aEnglish<<"[Untranslated segment "<<u<<"]\n\n";
      json aResult={{"id",u},{"start_sample",aRecord.at("start_sample")},
         {"end_sample",aRecord.at("end_sample")},{"status",strStatus},
         {"speaker_id",strSpeakerId}};
      if(strStatus=="review" && !strEnglish.empty()) {
         auto const aKey=json{{"contract",aContract},{"translation",prep::Fingerprint(aInput/(strName+".json"))}};
         auto const aCachedRecord=aCache/(strName+".json");
         auto const aCachedWave=aCache/(strName+".wav");
         auto const aWave=aOutput/(strName+".wav");
         bool bReuse=false;
         if(fs::is_regular_file(aCachedRecord) && fs::is_regular_file(aCachedWave)) {
            try {
               auto const aCached=ReadRecord(aCachedRecord);
               if(aCached.at("key")==aKey &&
                  aCached.at("wav_sha256")==prep::Fingerprint(aCachedWave) &&
                  fs::file_size(aCachedWave)>44) {
                  fs::copy_file(aCachedWave,aWave);
                  aResult["dynamics"]=aCached.at("dynamics");
                  bReuse=true;
                  }
               }
            catch(std::exception const&) {
               if(fs::exists(aWave)) fs::remove(aWave);
               }
            }
         std::cerr<<"Qwen synthesis "<<u+1<<"/"<<uCount<<(bReuse?" reuse":" generate")<<'\n';
         if(!bReuse) {
         auto vecAudio=aSession.Synthesize(strEnglish,"English","","",
            &aReference);
         std::vector<double> vecEnergy;
         auto const iStart=aRecord.at("start_sample").get<int64_t>();
         auto const iEnd=aRecord.at("end_sample").get<int64_t>();
         auto aIt=std::lower_bound(vecSourceEnergy.begin(),vecSourceEnergy.end(),iStart,
            [](auto const& aValue,int64_t iSample){ return aValue.first<iSample; });
         for(;aIt!=vecSourceEnergy.end() && aIt->first<iEnd;++aIt)
            vecEnergy.push_back(aIt->second);
         aResult["dynamics"]=ApplyVoiceDynamics(vecAudio,vecEnergy);
         auto const strWave=strName+".wav";
         if(vecAudio.empty() || !std::ranges::all_of(vecAudio,[](float fl){return std::isfinite(fl);}) ||
            std::ranges::none_of(vecAudio,[](float fl){return std::abs(fl)>0.001f;}))
            throw std::runtime_error("Invalid or silent Qwen output: "+strName);
         adecc::voice::WriteWave(aOutput/strWave,vecAudio);
         if(fs::exists(aCachedRecord)) fs::remove(aCachedRecord);
         fs::copy_file(aWave,aCachedWave,fs::copy_options::overwrite_existing);
         Publish(aCachedRecord,{{"key",aKey},{"wav_sha256",prep::Fingerprint(aCachedWave)},
            {"dynamics",aResult.at("dynamics")}});
         }
         aResult["file"]=strName+".wav";
         ++uSpoken;
      }
      else if(strStatus!="empty") ++uBlocked;
      Publish(aOutput/(strName+".json"),aResult);
   }
   aGerman.close();
   aEnglish.close();
   if(!aGerman || !aEnglish) throw std::runtime_error("Qwen voice manuscript write failed");
   Publish(aOutput/"manifest.json",{{"schemaVersion",1},{"complete",true},
      {"segment_count",uCount},{"spoken_segments",uSpoken},
      {"blocked_segments",uBlocked},{"synchronized",false},
      {"engine","qwentts.cpp"},{"voice_mode","embedding"},{"prosody_mode","relative-dynamics-v1"},{"model_runtime_qualified",false},
      {"voice_profile_sha256",prep::Fingerprint(aProfile)},
      {"speaker_id",strSpeakerId},{"talker_sha256",strTalkerSha},
      {"codec_sha256",strCodecSha},{"device",strDevice}});
}
} // namespace videodubb
