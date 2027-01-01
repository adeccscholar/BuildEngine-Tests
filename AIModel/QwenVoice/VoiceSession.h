#pragma once
#include "qwen.h"
#include <memory>
#include <string>
#include <stdexcept>
#include <vector>
#include <span>
#include <cmath>
#include <limits>
#include <cstdint>
#include <filesystem>
#include <fstream>

namespace adecc::voice {
struct VoiceReference {
   std::vector<float> vecEmbedding;
   std::vector<int32_t> vecCodes;
   int iFrames {};
   int iCodebooks {};
   };

class VoiceSession {
   std::unique_ptr<qt_context, decltype(&qt_free)> pContext {nullptr, qt_free};
public:
   VoiceSession(std::string const& strTalker, std::string const& strCodec, std::string const& strDevice) {
      qt_init_params aParams {};
      qt_init_default_params(&aParams);
      aParams.talker_path = strTalker.c_str();
      aParams.codec_path = strCodec.c_str();
      aParams.device = strDevice.c_str();
      pContext.reset(qt_init(&aParams));
      if(!pContext) throw std::runtime_error(qt_last_error());
      }
   std::string ModelType() const { return qt_model_type(pContext.get()); }
   std::vector<std::string> Speakers() const {
      std::vector<std::string> vec;
      for(int i=0;i<qt_n_speakers(pContext.get());++i) vec.emplace_back(qt_speaker_name(pContext.get(),i));
      return vec;
      }
   VoiceReference Extract(std::span<float const> aSamples) {
      if(aSamples.empty() || aSamples.size()>24000u*120u) throw std::runtime_error("Reference must contain up to 120 seconds of mono 24 kHz PCM");
      for(float fl:aSamples) if(!std::isfinite(fl) || std::abs(fl)>1.0f) throw std::runtime_error("Invalid reference sample");
      qt_voice_ref aRef {};
      struct Guard { qt_voice_ref& a; ~Guard(){ qt_voice_ref_free(&a); } } aGuard{aRef};
      if(qt_extract_voice_ref(pContext.get(),aSamples.data(),static_cast<int>(aSamples.size()),&aRef)!=QT_STATUS_OK)
         throw std::runtime_error(qt_last_error());
      if(!aRef.ref_spk_emb || aRef.ref_spk_dim<=0 || aRef.ref_spk_dim>8192 ||
         !aRef.ref_codes || aRef.ref_T<=0 || aRef.ref_T>1500 || aRef.num_codebooks!=qt_num_codebooks(pContext.get()) ||
         aRef.num_codebooks<=0 || aRef.num_codebooks>64) throw std::runtime_error("Invalid voice reference returned");
      VoiceReference a;
      a.vecEmbedding.assign(aRef.ref_spk_emb,aRef.ref_spk_emb+aRef.ref_spk_dim);
      a.vecCodes.assign(aRef.ref_codes,aRef.ref_codes+static_cast<std::size_t>(aRef.ref_T)*aRef.num_codebooks);
      a.iFrames=aRef.ref_T;
      a.iCodebooks=aRef.num_codebooks;
      return a;
      }
   std::vector<float> Synthesize(std::string const& strText,std::string const& strLanguage,
      std::string const& strSpeaker,std::string const& strInstruction,VoiceReference const* pRef=nullptr,
      std::string const& strTranscript={}) {
      qt_tts_params aParams {};
      qt_tts_default_params(&aParams);
      aParams.text=strText.c_str();
      aParams.lang=strLanguage.c_str();
      aParams.speaker=strSpeaker.empty()?nullptr:strSpeaker.c_str();
      aParams.instruct=strInstruction.empty()?nullptr:strInstruction.c_str();
      aParams.seed=42;
      if(pRef) {
         if(pRef->vecEmbedding.empty() || pRef->vecEmbedding.size()>8192) throw std::runtime_error("Invalid embedding");
         aParams.ref_spk_emb=pRef->vecEmbedding.data();
         aParams.ref_spk_dim=static_cast<int>(pRef->vecEmbedding.size());
         if(!strTranscript.empty()) {
            if(pRef->iFrames<=0 || pRef->iCodebooks!=qt_num_codebooks(pContext.get()) ||
               pRef->vecCodes.size()!=static_cast<std::size_t>(pRef->iFrames)*pRef->iCodebooks)
               throw std::runtime_error("Invalid reference codes");
            aParams.ref_codes=pRef->vecCodes.data();
            aParams.ref_T=pRef->iFrames;
            aParams.ref_text=strTranscript.c_str();
            }
         }
      qt_audio aAudio {};
      struct Guard { qt_audio& a; ~Guard(){ qt_audio_free(&a); } } aGuard{aAudio};
      if(qt_synthesize(pContext.get(),&aParams,&aAudio)!=QT_STATUS_OK) throw std::runtime_error(qt_last_error());
      if(!aAudio.samples || aAudio.n_samples<=0 || aAudio.sample_rate!=24000 || aAudio.channels!=1)
         throw std::runtime_error("Invalid synthesized audio");
      return {aAudio.samples,aAudio.samples+aAudio.n_samples};
      }
   };
}
