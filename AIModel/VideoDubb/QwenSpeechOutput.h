#pragma once
#include "SpeechPlan.h"
#include "../QwenVoice/VoiceProfile.h"
#include "../QwenVoice/WaveWriter.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace videodubb {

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
\throw std::exception On unqualified reference, incomplete coverage or synthesis.
*/
inline void SpeakQwen(fs::path const& aInput,fs::path const& aOutput,
      fs::path const& aModelRoot,fs::path const& aCatalogRoot,
      std::string const& strSpeakerId,std::string const& strDevice) {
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
   std::ofstream aGerman(aOutput/"transcript-de.txt");
   std::ofstream aEnglish(aOutput/"transcript-en.txt");
   if(!aGerman || !aEnglish) throw std::runtime_error("Cannot open voice manuscripts");

   adecc::voice::VoiceSession aSession(
      aModels.aTalker.string(),aModels.aCodec.string(),strDevice);
   std::size_t const uCount=aTranslation.at("segment_count").get<std::size_t>();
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
         auto const vecAudio=aSession.Synthesize(strEnglish,"English","","",
            &aReference);
         auto const strWave=strName+".wav";
         adecc::voice::WriteWave(aOutput/strWave,vecAudio);
         aResult["file"]=strWave;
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
      {"engine","qwentts.cpp"},{"voice_mode","embedding"},{"model_runtime_qualified",false},
      {"voice_profile_sha256",prep::Fingerprint(aProfile)},
      {"speaker_id",strSpeakerId},{"talker_sha256",strTalkerSha},
      {"codec_sha256",strCodecSha},{"device",strDevice}});
}
} // namespace videodubb
