#pragma once
#include "VoiceSession.h"
#include "../AISpeakerService/SpeakerCatalog.h"
#include "../VideoDubb/MediaPreparation.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace adecc::voice::profiles {
namespace fs=std::filesystem;
using json=nlohmann::json;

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

/** \brief Ensure a named, confirmed voice profile belongs to a known speaker.
\details Speaker aliases are resolved through the existing catalog. Only a
confirmed canonical identity may own a reusable synthesis reference.
\param aCatalogRoot Persistent AISpeakerService directory.
\param strSpeakerId Caller supplied stable speaker ID.
\returns The canonical speaker identifier.
\throw std::runtime_error On unqualified or unknown identity.
*/
inline std::string ConfirmedSpeaker(fs::path const& aCatalogRoot,
                                    std::string const& strSpeakerId) {
   auto const aCatalog=adecc::ai::speaker::Load(aCatalogRoot);
   auto const strCanonical=adecc::ai::speaker::Canonical(aCatalog,strSpeakerId);
   if(strCanonical!=strSpeakerId)
      throw std::runtime_error("Enroll or synthesize using the canonical speaker ID");
   for(auto const& aSpeaker:aCatalog.at("speakers")) {
      if(aSpeaker.at("id").get<std::string>()!=strCanonical) continue;
      if(aSpeaker.value("qualified",false)) return strCanonical;
      throw std::runtime_error("Speaker name must first be qualified");
   }
   throw std::runtime_error("Speaker not registered");
}

/** \brief Get a safe per-speaker profile storage path.
\details No path separators, traversal or unsafe Windows filenames are allowed.
\param aCatalogRoot AISpeakerService catalog directory.
\param strId Confirmed canonical speaker ID.
\returns Local JSON voice reference location.
\throw std::runtime_error On invalid speaker ID.
*/
inline fs::path Path(fs::path const& aCatalogRoot,std::string_view svId) {
   if(svId.empty() || svId.size()>100 ||
      !std::ranges::all_of(svId,[](char ch){
         return (ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||
            (ch>='0'&&ch<='9')||ch=='-'||ch=='_';
      }))
      throw std::runtime_error("Unsafe speaker ID for voice profile");
   return aCatalogRoot/"voices"/(std::string(svId)+".json");
}

/** \brief Persist a verified model-specific speaker reference.
\details Repeated matching enrollment reuses the stored profile; it never
silently replaces a trained or qualified reference. Each reference records
exact model and source content identity. Native model runtime is not thereby
declared production-qualified.
\param aCatalogRoot AISpeakerService catalog directory.
\param strSpeakerId Qualified canonical speaker ID.
\param aReference Extracted Qwen speaker embedding and codes.
\param strReferenceSha256 SHA-256 of source WAV.
\param iStartSeconds Beginning of used WAV excerpt.
\param iDurationSeconds Duration of used WAV excerpt.
\param strReferenceText Exact manually verified reference transcript.
\param strTalkerSha256 Talker GGUF content hash.
\param strCodecSha256 Codec GGUF content hash.
\returns True when the profile was newly stored, false when reused.
\throw std::exception On incompatibility or filesystem failure.
*/
inline bool Enroll(fs::path const& aCatalogRoot,
      std::string const& strSpeakerId,VoiceReference const& aReference,
      std::string const& strReferenceSha256,int iStartSeconds,
      int iDurationSeconds,std::string const& strReferenceText,
      std::string const& strTalkerSha256,std::string const& strCodecSha256) {
   ConfirmedSpeaker(aCatalogRoot,strSpeakerId);
   if(aReference.vecEmbedding.empty() || aReference.vecCodes.empty() ||
      aReference.iFrames<=0 || aReference.iCodebooks<=0 ||
      strReferenceText.empty())
      throw std::runtime_error("Invalid extracted voice reference or missing exact transcript");
   json const aProfile={
      {"schemaVersion",1},{"speaker_id",strSpeakerId},
      {"reference_wav_sha256",strReferenceSha256},
      {"reference_start_seconds",iStartSeconds},
      {"reference_duration_seconds",iDurationSeconds},
      {"reference_text",strReferenceText},
      {"talker_sha256",strTalkerSha256},{"codec_sha256",strCodecSha256},
      {"native_abi",std::string(qt_version())},
      {"embedding",aReference.vecEmbedding},{"codes",aReference.vecCodes},
      {"frames",aReference.iFrames},{"codebooks",aReference.iCodebooks},
      {"automatic_speaker_identification",false},
      {"model_runtime_qualified",false}
   };
   auto const aFile=Path(aCatalogRoot,strSpeakerId);
   if(fs::exists(aFile)) {
      if(videodubb::preparation::Load(aFile)!=aProfile)
         throw std::runtime_error("Existing voice profile differs; preserve it and enroll a new version deliberately");
      return false;
   }
   videodubb::preparation::Publish(aFile,aProfile);
   return true;
}

/** \brief Reload a persisted voice and reject any model ABI mismatch.
\details The reference belongs to a single qualified canonical speaker and
to exact GGUF talker/codec bytes; no model-path heuristic is trusted.
\param aCatalogRoot Local speaker catalog.
\param strSpeakerId Canonical speaker ID.
\param strTalkerSha256 Current talker content hash.
\param strCodecSha256 Current codec content hash.
\param strReferenceText Output: original confirmed reference transcript.
\returns Persisted embedding and speech-code reference.
\throw std::exception On missing, invalid or incompatible reference.
*/
inline VoiceReference Load(fs::path const& aCatalogRoot,
      std::string const& strSpeakerId,std::string const& strTalkerSha256,
      std::string const& strCodecSha256,std::string& strReferenceText) {
   ConfirmedSpeaker(aCatalogRoot,strSpeakerId);
   auto const aProfile=videodubb::preparation::Load(Path(aCatalogRoot,strSpeakerId));
   if(aProfile.at("schemaVersion")!=1 ||
      aProfile.at("speaker_id").get<std::string>()!=strSpeakerId ||
      aProfile.at("talker_sha256").get<std::string>()!=strTalkerSha256 ||
      aProfile.at("codec_sha256").get<std::string>()!=strCodecSha256 ||
      aProfile.at("native_abi").get<std::string>()!=std::string(qt_version()))
      throw std::runtime_error("Voice profile cannot be reused with changed model or ABI");
   VoiceReference aReference;
   aReference.vecEmbedding=aProfile.at("embedding").get<std::vector<float>>();
   aReference.vecCodes=aProfile.at("codes").get<std::vector<std::int32_t>>();
   aReference.iFrames=aProfile.at("frames").get<int>();
   aReference.iCodebooks=aProfile.at("codebooks").get<int>();
   strReferenceText=aProfile.at("reference_text").get<std::string>();
   if(aReference.vecEmbedding.empty() || aReference.vecEmbedding.size()>8192 ||
      aReference.iFrames<=0 || aReference.iFrames>1500 ||
      aReference.iCodebooks<=0 || aReference.iCodebooks>64 ||
      aReference.vecCodes.size()!=static_cast<std::size_t>(
         aReference.iFrames)*aReference.iCodebooks || strReferenceText.empty())
      throw std::runtime_error("Invalid persistent voice reference content");
   return aReference;
}
} // namespace adecc::voice::profiles
