#include "VoiceSession.h"
#include "VoiceProfile.h"
#include <iostream>
#include <algorithm>
#include <bit>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
extern "C" {
#include <libswresample/swresample.h>
#include <libavutil/channel_layout.h>
#include <libavutil/samplefmt.h>
}
using namespace adecc::voice;

void WriteWave(std::filesystem::path const& aPath,std::span<float const> aSamples) {
   if(aSamples.size()>(UINT32_MAX-36u)/2u) throw std::runtime_error("WAV too large");
   if(std::filesystem::exists(aPath)) throw std::runtime_error("Output already exists");
   auto aTemp=aPath; aTemp += ".partial";
   std::ofstream aOut(aTemp,std::ios::binary|std::ios::trunc);
   auto Write=[&](auto a){ aOut.write(reinterpret_cast<char const*>(&a),sizeof(a)); };
   static_assert(std::endian::native==std::endian::little);
   auto const uBytes=static_cast<uint32_t>(aSamples.size()*2);
   aOut.write("RIFF",4); Write(uint32_t{36}+uBytes); aOut.write("WAVEfmt ",8);
   Write(uint32_t{16}); Write(uint16_t{1}); Write(uint16_t{1}); Write(uint32_t{24000});
   Write(uint32_t{48000}); Write(uint16_t{2}); Write(uint16_t{16});
   aOut.write("data",4); Write(uBytes);
   for(float fl:aSamples) {
      if(!std::isfinite(fl)) throw std::runtime_error("Non-finite audio sample");
      Write(static_cast<int16_t>(std::lround(std::clamp(fl,-1.0f,1.0f)*32767.0f)));
      }
   aOut.close();
   if(!aOut) throw std::runtime_error("WAV write failed");
   std::filesystem::rename(aTemp,aPath);
   }


namespace {
namespace fs=std::filesystem;

/** \brief Locate one pinned GGUF artifact in the managed model store.
\details Only canonical BuildEngine AIModelComposer layout is accepted.
An ambiguous set of installed revisions is rejected, never selected by
filesystem ordering.
\param aRoot AIModelsRoot directory.
\param svId Explicit managed model catalog identifier.
\param svFilename Exact managed artifact filename.
\returns Verified existing file path (not a cryptographic integrity check).
\throw std::runtime_error On absence, ambiguity or invalid layout.
*/
[[nodiscard]] fs::path FindModel(fs::path const& aRoot,
      std::string_view svId,std::string_view svFilename) {
   auto const aDirectory=aRoot/std::string(svId);
   if(!fs::is_directory(aDirectory))
      throw std::runtime_error("Missing installed model: "+aDirectory.string()+
         " (use AIModelComposer install)");
   std::vector<fs::path> vecMatches;
   for(auto const& aRevision:fs::directory_iterator(aDirectory)) {
      if(!aRevision.is_directory() || aRevision.is_symlink() ||
         aRevision.path().filename().string().ends_with(".partial")) continue;
      auto const aPath=aRevision.path()/std::string(svFilename);
      if(fs::is_regular_file(aPath) && !fs::is_symlink(aPath))
         vecMatches.push_back(aPath);
   }
   if(vecMatches.size()!=1)
      throw std::runtime_error("Expected exactly one installed revision for "+
         std::string(svId)+"; found "+std::to_string(vecMatches.size()));
   return vecMatches.front();
}

struct ModelFiles {
   fs::path aTalker;
   fs::path aCodec;
};

/** \brief Resolve a native Qwen3-TTS Base 0.6B test pair.
\details Resolves the managed catalog model IDs. The codec and talker
must both exist; upstream tensor/ABI qualification is still mandatory.
\param aRoot AIModelsRoot.
\returns One unambiguous GGUF talker and codec pair.
\throw std::exception On invalid or ambiguous model installation.
*/
[[nodiscard]] ModelFiles ResolveModelPair(fs::path const& aRoot) {
   return {
      FindModel(aRoot,"qwen3-tts-0.6b-base-q8-0","qwen-talker-0.6b-base-Q8_0.gguf"),
      FindModel(aRoot,"qwen3-tts-tokenizer-q8-0","qwen-tokenizer-12hz-Q8_0.gguf")
   };
}

[[nodiscard]] std::uint16_t Read16(std::istream& aInput) {
   std::array<unsigned char,2> a{};
   aInput.read(reinterpret_cast<char*>(a.data()),a.size());
   if(!aInput) throw std::runtime_error("Truncated WAV metadata");
   return static_cast<std::uint16_t>(a[0]|(static_cast<unsigned>(a[1])<<8));
}

[[nodiscard]] std::uint32_t Read32(std::istream& aInput) {
   auto const uLow=Read16(aInput);
   auto const uHigh=Read16(aInput);
   return static_cast<std::uint32_t>(uLow)|(static_cast<std::uint32_t>(uHigh)<<16);
}

/** \brief Load bounded 24 kHz mono PCM16 reference audio.
\details Refuses a wrong sample rate instead of silently resampling.
The next integrated video stage will use FFmpeg's managed resampler.
\param aPath Reference WAV.
\returns Normalized floating point mono reference samples.
\throw std::exception On invalid format, size or sample data.
*/
[[nodiscard]] std::vector<float> ReadReference(fs::path const& aPath,
      int iStartSeconds=0,int iDurationSeconds=0) {
   std::ifstream aInput(aPath,std::ios::binary);
   if(!aInput) throw std::runtime_error("Cannot open reference WAV");
   char aHeader[4]{};
   aInput.read(aHeader,4);
   if(std::string_view(aHeader,4)!="RIFF") throw std::runtime_error("Expected RIFF WAV");
   (void)Read32(aInput);
   aInput.read(aHeader,4);
   if(std::string_view(aHeader,4)!="WAVE") throw std::runtime_error("Expected WAV format");
   bool bFormat=false,bData=false;
   std::uint32_t uReferenceRate=0;
   std::vector<float> vecSamples;
   while(aInput && !bData) {
      aInput.read(aHeader,4);
      if(aInput.eof()) break;
      if(!aInput) throw std::runtime_error("Truncated WAV chunk");
      auto const uSize=Read32(aInput);
      auto const strName=std::string_view(aHeader,4);
      if(strName=="fmt ") {
         if(uSize<16 || uSize>1024) throw std::runtime_error("Invalid WAV format chunk");
         auto const uCodec=Read16(aInput);
         auto const uChannels=Read16(aInput);
         auto const uRate=Read32(aInput);
         auto const uByteRate=Read32(aInput);
         auto const uBlockAlign=Read16(aInput);
         auto const uBits=Read16(aInput);
         if(uCodec!=1 || uChannels!=1 ||
            (uRate!=16000 && uRate!=24000) ||
            uByteRate!=uRate*2 || uBlockAlign!=2 || uBits!=16)
            throw std::runtime_error("Voice reference must be 16 or 24 kHz mono PCM16");
         uReferenceRate=uRate;
         aInput.seekg(static_cast<std::streamoff>(uSize-16),std::ios::cur);
         bFormat=true;
      }
      else if(strName=="data") {
         if(!bFormat) throw std::runtime_error("WAV data encountered before format");
         if(uSize%2 || uSize<uReferenceRate)
            throw std::runtime_error("Invalid mono PCM reference WAV length");
         if(iStartSeconds<0 || iDurationSeconds<0 || iDurationSeconds>120)
            throw std::runtime_error("Invalid reference excerpt seconds");
         auto const uAvailable=static_cast<std::uint64_t>(uSize)/2;
         auto const uFirst=static_cast<std::uint64_t>(iStartSeconds)*uReferenceRate;
         if(uFirst>=uAvailable)
            throw std::runtime_error("Reference excerpt begins beyond WAV duration");
         auto const uRequested=iDurationSeconds==0 ? uAvailable-uFirst :
            std::min<std::uint64_t>(static_cast<std::uint64_t>(iDurationSeconds)*uReferenceRate,uAvailable-uFirst);
         if(uRequested<uReferenceRate/2 || uRequested>120ull*uReferenceRate)
            throw std::runtime_error("Choose a reference interval between 0.5 and 120 seconds");
         aInput.seekg(static_cast<std::streamoff>(uFirst*2),std::ios::cur);
         if(!aInput) throw std::runtime_error("Cannot seek reference excerpt");
         vecSamples.reserve(static_cast<std::size_t>(uRequested));
         for(std::uint64_t u=0;u<uRequested;++u) {
            auto const uValue=Read16(aInput);
            vecSamples.push_back(static_cast<float>(
               static_cast<std::int16_t>(uValue))/32768.0f);
         }
         bData=true;
      }
      else {
         aInput.seekg(static_cast<std::streamoff>(uSize),std::ios::cur);
      }
      if(uSize%2) aInput.seekg(1,std::ios::cur);
      if(!aInput) throw std::runtime_error("Invalid WAV chunk size");
   }
   if(!bFormat || !bData) throw std::runtime_error("Reference WAV missing format or audio");
   if(uReferenceRate==24000) return vecSamples;

   // Native FFmpeg resampling: 16k VideoDubb WAV -> 24k Qwen reference.
   // No external ffmpeg process and no intermediate WAV are necessary.
   SwrContext* pRaw=nullptr;
   AVChannelLayout aMono=AV_CHANNEL_LAYOUT_MONO;
   if(swr_alloc_set_opts2(&pRaw,&aMono,AV_SAMPLE_FMT_FLT,24000,
      &aMono,AV_SAMPLE_FMT_FLT,static_cast<int>(uReferenceRate),0,nullptr)<0 || !pRaw)
      throw std::runtime_error("Cannot allocate reference audio resampler");
   struct SwrDeleter {
      void operator()(SwrContext* pValue) const noexcept { swr_free(&pValue); }
   };
   std::unique_ptr<SwrContext,SwrDeleter> upSwr(pRaw);
   if(swr_init(upSwr.get())<0) throw std::runtime_error("Cannot initialize reference resampler");
   auto const iCapacity=swr_get_out_samples(upSwr.get(),static_cast<int>(vecSamples.size()));
   if(iCapacity<=0) throw std::runtime_error("Invalid reference resample capacity");
   std::vector<float> vec24k(static_cast<std::size_t>(iCapacity));
   auto const* pInput=reinterpret_cast<std::uint8_t const*>(vecSamples.data());
   auto* pOutput=reinterpret_cast<std::uint8_t*>(vec24k.data());
   int const iWritten=swr_convert(upSwr.get(),&pOutput,iCapacity,
      &pInput,static_cast<int>(vecSamples.size()));
   if(iWritten<=0) throw std::runtime_error("Reference resampling failed");
   vec24k.resize(static_cast<std::size_t>(iWritten));
   std::array<float,256> arrTail{};
   auto* pTail=reinterpret_cast<std::uint8_t*>(arrTail.data());
   for(;;) {
      auto const iRemaining=swr_convert(upSwr.get(),&pTail,
         static_cast<int>(arrTail.size()),nullptr,0);
      if(iRemaining<0) throw std::runtime_error("Reference resampler flush failed");
      if(iRemaining==0) break;
      vec24k.insert(vec24k.end(),arrTail.begin(),arrTail.begin()+iRemaining);
   }
   if(vec24k.size()>24000u*120u)
      throw std::runtime_error("Resampled reference exceeds 120 seconds");
   return vec24k;
}

/** \brief Run a model qualification or reference-voice qualification smoke.
\details No model status is changed by a local smoke. The produced WAV
must be reviewed before runtime eligibility is altered.
\param aRoot Managed AIModelsRoot.
\param strDevice Exact GGML backend name such as Vulkan1.
\param aOutput New sample WAV destination.
\param aReference Optional existing 24k mono PCM16 voice WAV.
\param strReferenceText Exact spoken reference words for cloning.
\throw std::exception On model or audio failure.
*/
void Smoke(fs::path const& aRoot,std::string const& strDevice,
           fs::path const& aOutput,
           std::optional<fs::path> const& aReference,
           std::string const& strReferenceText,
           int iStartSeconds=0,int iDurationSeconds=0) {
   auto const aModels=ResolveModelPair(aRoot);
   std::cout << "Talker: "<<aModels.aTalker.string()<<'\n'
             << "Codec: "<<aModels.aCodec.string()<<'\n';
   VoiceSession aSession(aModels.aTalker.string(),aModels.aCodec.string(),strDevice);
   std::cout<<"Loaded: "<<aSession.ModelType()<<" | "<<qt_version()<<'\n';
   std::optional<VoiceReference> aVoice;
   if(aReference) {
      auto const vecSamples=ReadReference(*aReference,iStartSeconds,iDurationSeconds);
      aVoice=aSession.Extract(vecSamples);
      std::cout<<"Extracted reference embedding: "<<aVoice->vecEmbedding.size()
               <<" dimensions, "<<aVoice->iFrames<<" frames\n";
   }
   auto const vecAudio=aSession.Synthesize(
      "This is a short test of our native English voice production.",
      "English","","",aVoice?&*aVoice:nullptr,strReferenceText);
   if(vecAudio.empty()) throw std::runtime_error("Native synthesis returned no samples");
   WriteWave(aOutput,vecAudio);
   std::cout<<"PASS: native synthesis generated "<<vecAudio.size()
            <<" samples at 24000 Hz: "<<aOutput.string()<<'\n';
}
}
int main(int argc,char** argv) {
   try {
      if(argc==3 && std::string_view(argv[1])=="models") {
         auto const aModels=ResolveModelPair(argv[2]);
         std::cout<<"Talker: "<<aModels.aTalker.string()<<'\n'
                  <<"Codec: "<<aModels.aCodec.string()<<'\n';
         return 0;
      }
      if(argc==5 && std::string_view(argv[1])=="smoke") {
         Smoke(argv[2],argv[3],argv[4],std::nullopt,{});
         return 0;
      }
      if(argc==7 && std::string_view(argv[1])=="clone-test") {
         Smoke(argv[2],argv[3],argv[5],fs::path(argv[4]),argv[6]);
         return 0;
      }
      if(argc==9 && std::string_view(argv[1])=="clone-excerpt") {
         auto ParseSeconds=[](char const* szValue) {
            std::size_t uParsed=0;
            auto const iValue=std::stoi(szValue,&uParsed);
            if(uParsed!=std::string_view(szValue).size() || iValue<0 || iValue>86400)
               throw std::runtime_error("Invalid excerpt time");
            return iValue;
         };
         Smoke(argv[2],argv[3],argv[7],fs::path(argv[4]),argv[8],
            ParseSeconds(argv[5]),ParseSeconds(argv[6]));
         return 0;
      }
      if(argc==10 && std::string_view(argv[1])=="enroll-excerpt") {
         auto ParseSeconds=[](char const* szValue) {
            std::size_t uParsed=0;
            auto const iValue=std::stoi(szValue,&uParsed);
            if(uParsed!=std::string_view(szValue).size() || iValue<0 || iValue>86400)
               throw std::runtime_error("Invalid excerpt time");
            return iValue;
         };
         auto const aModels=ResolveModelPair(argv[2]);
         auto const strSpeaker=profiles::ConfirmedSpeaker(argv[4],argv[5]);
         auto const iStart=ParseSeconds(argv[7]),iSeconds=ParseSeconds(argv[8]);
         if(iSeconds<1 || iSeconds>120) throw std::runtime_error("Reference duration must be 1..120 seconds");
         auto const aWAV=fs::path(argv[6]);
         auto const strSourceHash=videodubb::preparation::Fingerprint(aWAV);
         auto const strTalkerHash=videodubb::preparation::Fingerprint(aModels.aTalker);
         auto const strCodecHash=videodubb::preparation::Fingerprint(aModels.aCodec);
         // Repeat enrollment never runs inference or replaces its profile.
         auto const aStored=profiles::Path(argv[4],strSpeaker);
         if(fs::is_regular_file(aStored)) {
            auto aExisting=videodubb::preparation::Load(aStored);
            if(aExisting.at("reference_wav_sha256").get<std::string>()==strSourceHash &&
               aExisting.at("reference_start_seconds")==iStart &&
               aExisting.at("reference_duration_seconds")==iSeconds &&
               aExisting.at("reference_text").get<std::string>()==std::string(argv[9]) &&
               aExisting.at("talker_sha256").get<std::string>()==strTalkerHash &&
               aExisting.at("codec_sha256").get<std::string>()==strCodecHash &&
               aExisting.at("native_abi").get<std::string>()==std::string(qt_version())) {
               std::cout<<"Reuse qualified speaker voice reference: "<<aStored.string()<<'\n';
               return 0;
            }
            throw std::runtime_error("Voice profile already exists with different provenance");
         }
         auto const vecAudio=ReadReference(aWAV,iStart,iSeconds);
         VoiceSession aSession(aModels.aTalker.string(),aModels.aCodec.string(),argv[3]);
         auto const aReference=aSession.Extract(vecAudio);
         profiles::Enroll(argv[4],strSpeaker,aReference,strSourceHash,
            iStart,iSeconds,argv[9],strTalkerHash,strCodecHash);
         std::cout<<"Enrolled speaker voice: "<<strSpeaker
                  <<" | embedding "<<aReference.vecEmbedding.size()
                  <<" | codes "<<aReference.vecCodes.size()<<'\n';
         return 0;
      }
      if(argc==8 && std::string_view(argv[1])=="speak-profile") {
         auto const aModels=ResolveModelPair(argv[2]);
         auto const strTalkerHash=videodubb::preparation::Fingerprint(aModels.aTalker);
         auto const strCodecHash=videodubb::preparation::Fingerprint(aModels.aCodec);
         std::string strReferenceText;
         auto const aReference=profiles::Load(argv[4],argv[5],
            strTalkerHash,strCodecHash,strReferenceText);
         VoiceSession aSession(aModels.aTalker.string(),aModels.aCodec.string(),argv[3]);
         auto const vecAudio=aSession.Synthesize(argv[7],"English","","",
            &aReference,strReferenceText);
         WriteWave(argv[6],vecAudio);
         std::cout<<"PASS: speaker profile synthesis: "<<argv[6]<<'\n';
         return 0;
      }
      if(argc!=4) {
         std::cerr<<"Usage: AIVoiceService models <AIModelsRoot>\n"
                  <<"       AIVoiceService smoke <AIModelsRoot> <device> <output.wav>\n"
                  <<"       AIVoiceService clone-test <AIModelsRoot> <device> <16k-or-24k-reference.wav> <output.wav> <reference-transcript>\n"
                  <<"       AIVoiceService clone-excerpt <AIModelsRoot> <device> <trimmed.wav> <start-seconds> <duration-seconds> <output.wav> <exact-reference-transcript>\n"
                  <<"       AIVoiceService enroll-excerpt <AIModelsRoot> <device> <speaker-catalog> <speaker-id> <trimmed.wav> <start-seconds> <duration-seconds> <exact-reference-transcript>\n"
                  <<"       AIVoiceService speak-profile <AIModelsRoot> <device> <speaker-catalog> <speaker-id> <output.wav> <English-text>\n"
                  <<"       AIVoiceService <talker.gguf> <codec.gguf> <device>  (interactive)\n";
         return 2;
      }
      VoiceSession aSession(argv[1],argv[2],argv[3]);
      std::cout<<"Ready: "<<aSession.ModelType()<<" | "<<qt_version()<<'\n';
      for(auto const& str:aSession.Speakers()) std::cout<<"Speaker: "<<str<<'\n';
      std::cout<<"Enter output path, language, speaker, instruction, text on five separate lines; EOF exits.\n";
      std::string strPath,strLanguage,strSpeaker,strInstruction,strText;
      while(std::getline(std::cin,strPath)) {
         if(!std::getline(std::cin,strLanguage)||!std::getline(std::cin,strSpeaker)||
            !std::getline(std::cin,strInstruction)||!std::getline(std::cin,strText)) throw std::runtime_error("Incomplete request");
         try {
            auto vec=aSession.Synthesize(strText,strLanguage,strSpeaker,strInstruction);
            WriteWave(strPath,vec);
            std::cout<<"PASS: "<<vec.size()<<" samples\n";
            }
         catch(std::exception const& aError) { std::cerr<<"Request failed: "<<aError.what()<<'\n'; }
         }
      return 0;
      }
   catch(std::exception const& aError) { std::cerr<<aError.what()<<'\n'; return 1; }
   }
