#pragma once
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <array>
#include <vector>
#include <string>
#include <stdexcept>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
extern "C" {
#include <libavutil/sha.h>
#include <libavutil/mem.h>
}

namespace videodubb::preparation {
namespace fs = std::filesystem;
using json = nlohmann::json;

/** \brief Calculate a reproducible SHA-256 fingerprint.
\details Streams the file using FFmpeg's native libavutil SHA-256 implementation.
\param aPath File to fingerprint.
\returns Lowercase hexadecimal SHA-256.
\throw std::runtime_error On unreadable input or hash failure.
*/
inline std::string Fingerprint(fs::path const& aPath) {
   if(!fs::is_regular_file(aPath)) throw std::runtime_error("Missing input for fingerprint");
   struct Deleter { void operator()(AVSHA* pSHA) const { av_free(pSHA); } };
   std::unique_ptr<AVSHA,Deleter> upSHA(av_sha_alloc());
   if(!upSHA || av_sha_init(upSHA.get(),256) < 0) throw std::runtime_error("SHA-256 unavailable");
   std::ifstream aInput(aPath,std::ios::binary);
   if(!aInput) throw std::runtime_error("Cannot open input for SHA-256");
   std::array<char,65536> arrData{};
   while(aInput.read(arrData.data(),arrData.size()) || aInput.gcount() > 0)
      av_sha_update(upSHA.get(),reinterpret_cast<uint8_t const*>(arrData.data()),
         static_cast<unsigned>(aInput.gcount()));
   if(!aInput.eof()) throw std::runtime_error("SHA-256 input read failed");
   std::array<uint8_t,32> arrHash{};
   av_sha_final(upSHA.get(),arrHash.data());
   constexpr char szHex[]="0123456789abcdef";
   std::string strHash;
   strHash.reserve(64);
   for(auto const ch : arrHash) {
      strHash += szHex[ch >> 4];
      strHash += szHex[ch & 15];
   }
   return strHash;
}

/** \brief Read a complete manifest.
\details Malformed or incomplete manifests are rejected.
\param aPath JSON manifest.
\returns Parsed JSON.
\throw std::exception On invalid JSON or a missing file.
*/
inline json Load(fs::path const& aPath) {
   std::ifstream aInput(aPath,std::ios::binary);
   if(!aInput) throw std::runtime_error("Missing manifest: " + aPath.string());
   return json::parse(aInput);
}

/** \brief Preserve an interrupted staging artifact without deleting evidence.
\details A later attempt receives a fresh temporary name; previously generated
output remains available for diagnosis.
\param aPath Incomplete artifact to archive.
\returns Archive path, or empty path if the artifact does not exist.
\throw std::exception On filesystem failure.
*/
inline fs::path PreserveInterrupted(fs::path const& aPath) {
   if(!fs::exists(aPath)) return {};
   for(std::size_t uIndex=1;;++uIndex) {
      auto aArchive=aPath;
      aArchive += ".interrupted-"+std::to_string(uIndex);
      if(!fs::exists(aArchive)) {
         fs::rename(aPath,aArchive);
         return aArchive;
      }
   }
}

/** \brief Atomically publish an immutable manifest.
\details An incomplete temporary file is retained rather than overwritten.
\param aPath Destination manifest.
\param aValue Complete JSON data.
\throw std::exception On I/O failure.
*/
inline void Publish(fs::path const& aPath, json const& aValue) {
   auto aTemp = aPath;
   aTemp += ".partial";
   if(fs::exists(aPath)) throw std::runtime_error("Manifest already exists: " + aPath.string());
   PreserveInterrupted(aTemp);
   if(!aPath.parent_path().empty()) fs::create_directories(aPath.parent_path());
   std::ofstream aOutput(aTemp,std::ios::binary);
   aOutput << aValue.dump(2) << '\n';
   aOutput.close();
   if(!aOutput) throw std::runtime_error("Manifest write failed");
   fs::rename(aTemp,aPath);
}

/** \brief Import a media file without changing the source.
\details Identical source and destination bytes are reused across repeated calls.
\param aSource Local media file.
\param aOutput Exact destination media file path.
\throw std::exception On hash mismatch or incomplete staging.
*/
inline void Import(fs::path const& aSource,fs::path const& aOutput) {
   if(fs::exists(aOutput) && fs::equivalent(aSource,aOutput))
      throw std::runtime_error("Source and destination are identical");
   auto const strHash=Fingerprint(aSource);
   auto aManifest=aOutput;
   aManifest += ".manifest.json";
   json const aKey={{"schemaVersion",1},{"complete",true},{"source_sha256",strHash},
      {"size",fs::file_size(aSource)},{"dest_sha256",strHash}};
   if(fs::exists(aOutput) || fs::exists(aManifest)) {
      if(fs::is_regular_file(aOutput) && !fs::exists(aManifest) &&
         Fingerprint(aOutput)==strHash) {
         Publish(aManifest,aKey);
         return;
      }
      if(!fs::is_regular_file(aOutput) || !fs::is_regular_file(aManifest) ||
         Load(aManifest)!=aKey || Fingerprint(aOutput)!=strHash)
         throw std::runtime_error("Imported media differs; existing destination retained");
      return;
   }
   if(!aOutput.parent_path().empty()) fs::create_directories(aOutput.parent_path());
   auto aTemp=aOutput;
   aTemp += ".partial";
   PreserveInterrupted(aTemp);
   fs::copy_file(aSource,aTemp);
   if(Fingerprint(aTemp)!=strHash) throw std::runtime_error("Media import hash mismatch");
   fs::rename(aTemp,aOutput);
   Publish(aManifest,aKey);
}

inline void Write16(std::ostream& aOut,uint16_t uValue) {
   for(int i=0;i<2;++i) aOut.put(static_cast<char>((uValue>>(8*i))&255));
}
inline void Write32(std::ostream& aOut,uint32_t uValue) {
   for(int i=0;i<4;++i) aOut.put(static_cast<char>((uValue>>(8*i))&255));
}

/** \brief Export complete timestamp-corrected PCM as a single WAV file.
\details Preserves source-time gaps as explicit digital silence; noncontiguous
segments are not concatenated incorrectly. Uses 16-kHz mono signed PCM.
\param aPCM Existing completed VideoDubb PCM directory.
\param aOutput Exact WAV filename.
\throw std::exception On invalid timestamp order, size or output state.
*/
inline void ExportWave(fs::path const& aPCM,fs::path const& aOutput,
                       int64_t iPresentationSamples = -1) {
   auto const aInput=Load(aPCM/"manifest.json");
   if(aInput.at("complete")!=true || aInput.at("sample_rate")!=16000 ||
      aInput.at("channels")!=1 || aInput.at("format")!="s16le")
      throw std::runtime_error("Invalid extracted PCM source");
   auto const uCount=aInput.at("segment_count").get<std::size_t>();
   if(!uCount) throw std::runtime_error("No PCM segments");
   struct Segment { fs::path aPath; int64_t iStart; int64_t iEnd; };
   std::vector<Segment> vecSegments;
   json aEvidence=json::array();
   int64_t iFirst=0,iLast=0;
   for(std::size_t u=0;u<uCount;++u) {
      std::string const strName="segment-"+std::to_string(u)+".pcm";
      auto const aRecord=Load(aPCM/(strName+".json"));
      auto const iStart=aRecord.at("start_sample").get<int64_t>();
      auto const iEnd=aRecord.at("end_sample").get<int64_t>();
      auto const aPath=aPCM/strName;
      if(iEnd<=iStart || !fs::is_regular_file(aPath) ||
         fs::file_size(aPath)!=static_cast<uint64_t>(iEnd-iStart)*2 ||
         (!vecSegments.empty() && iStart<iLast))
         throw std::runtime_error("Invalid PCM timeline or segment size");
      if(vecSegments.empty()) iFirst=iStart;
      iLast=iEnd;
      vecSegments.push_back({aPath,iStart,iEnd});
      aEvidence.push_back({{"file",strName},{"sha256",Fingerprint(aPath)},
         {"start",iStart},{"end",iEnd}});
   }
   // For a trimmed MP4 the new presentation origin is zero. Retain the
   // actual audio PTS gaps, including leading and trailing digital silence.
   bool const bPresentation=iPresentationSamples>=0;
   if(bPresentation) iFirst=0;
   auto const iSamples=bPresentation?iPresentationSamples:iLast-iFirst;
   // Permit only bounded end-of-stream codec padding (200 ms).
   // Output samples are still truncated to the exact video endpoint.
   if(bPresentation && (iLast>iPresentationSamples+3200 || iSamples<=0))
      throw std::runtime_error("Decoded audio exceeds trimmed video presentation timeline");
   if(iSamples<=0 || iSamples>(static_cast<int64_t>(std::numeric_limits<uint32_t>::max())-36)/2)
      throw std::runtime_error("WAV exceeds classic RIFF limit");
   auto aManifest=aOutput; aManifest += ".manifest.json";
   json aKey={{"schemaVersion",1},{"complete",true},{"format","wav-pcm-s16le"},
      {"sample_rate",16000},{"channels",1},{"origin_sample",iFirst},
      {"total_samples",iSamples},{"timeline","presentation-v1"},
      {"presentation_samples",bPresentation?json(iPresentationSamples):json(nullptr)},
      {"segments",aEvidence}};
   if(fs::exists(aOutput) || fs::exists(aManifest)) {
      if(!fs::is_regular_file(aOutput) || !fs::is_regular_file(aManifest) ||
         fs::file_size(aOutput)!=44+static_cast<uint64_t>(iSamples)*2)
         throw std::runtime_error("WAV artifact incomplete; existing output retained");
      auto aPrevious=Load(aManifest);
      if(!aPrevious.contains("wav_sha256") ||
         aPrevious.at("wav_sha256")!=Fingerprint(aOutput))
         throw std::runtime_error("WAV content changed; existing output retained");
      aPrevious.erase("wav_sha256");
      if(aPrevious!=aKey) throw std::runtime_error("WAV source changed; output retained");
      return;
   }
   if(!aOutput.parent_path().empty()) fs::create_directories(aOutput.parent_path());
   auto aTemp=aOutput; aTemp += ".partial";
   PreserveInterrupted(aTemp);
   std::ofstream aOut(aTemp,std::ios::binary);
   aOut.write("RIFF",4); Write32(aOut,36+static_cast<uint32_t>(iSamples*2));
   aOut.write("WAVEfmt ",8); Write32(aOut,16); Write16(aOut,1);
   Write16(aOut,1); Write32(aOut,16000); Write32(aOut,32000);
   Write16(aOut,2); Write16(aOut,16);
   aOut.write("data",4); Write32(aOut,static_cast<uint32_t>(iSamples*2));
   std::array<char,65536> arrData{};
   int64_t iPosition=iFirst;
   for(auto const& aSegment:vecSegments) {
      if(aSegment.iEnd<=iFirst) continue;
      int64_t const iSegmentStart=std::max(aSegment.iStart,iFirst);
      int64_t const iSegmentEnd=std::min(aSegment.iEnd,iFirst+iSamples);
      if(iSegmentEnd<=iSegmentStart) continue;
      int64_t iGap=iSegmentStart-iPosition;
      while(iGap>0) {
         auto const uBytes=static_cast<std::streamsize>(std::min<int64_t>(iGap*2,arrData.size()));
         std::fill_n(arrData.begin(),static_cast<std::size_t>(uBytes),char{0});
         aOut.write(arrData.data(),uBytes);
         iGap-=uBytes/2;
      }
      std::ifstream aIn(aSegment.aPath,std::ios::binary);
      if(!aIn) throw std::runtime_error("Cannot open PCM segment");
      aIn.seekg((iSegmentStart-aSegment.iStart)*2,std::ios::beg);
      int64_t iRemaining=(iSegmentEnd-iSegmentStart)*2;
      while(iRemaining>0) {
         auto const uBytes=static_cast<std::streamsize>(std::min<int64_t>(iRemaining,arrData.size()));
         aIn.read(arrData.data(),uBytes);
         if(aIn.gcount()!=uBytes) throw std::runtime_error("PCM segment truncated");
         aOut.write(arrData.data(),uBytes);
         iRemaining-=uBytes;
      }
      iPosition=iSegmentEnd;
   }
   // Match the video endpoint even if the last audio packet ends earlier.
   int64_t iTail=iFirst+iSamples-iPosition;
   while(iTail>0) {
      auto const uBytes=static_cast<std::streamsize>(std::min<int64_t>(iTail*2,arrData.size()));
      std::fill_n(arrData.begin(),static_cast<std::size_t>(uBytes),char{0});
      aOut.write(arrData.data(),uBytes);
      iTail-=uBytes/2;
   }
   aOut.flush(); aOut.close();
   if(!aOut || fs::file_size(aTemp)!=44+static_cast<uint64_t>(iSamples)*2)
      throw std::runtime_error("WAV output incomplete");
   fs::rename(aTemp,aOutput);
   aKey["wav_sha256"]=Fingerprint(aOutput);
   Publish(aManifest,aKey);
}

/** \brief Calculate acoustic trim boundaries with five seconds of context.
\details Uses RMS over 20-ms source PCM frames, not a speaker or visual-activity
classifier. The plan is stable and idempotent for unchanged source segments.
\param aPCM Existing completed PCM extraction directory.
\param aOutput Exact trim-plan JSON path.
\throw std::exception On incomplete PCM or inconsistent input.
*/
inline void PlanTrim(fs::path const& aPCM,fs::path const& aOutput) {
   auto const aInput=Load(aPCM/"manifest.json");
   if(aInput.at("complete")!=true || aInput.at("sample_rate")!=16000 ||
      aInput.at("channels")!=1 || aInput.at("format")!="s16le")
      throw std::runtime_error("Invalid PCM source");
   auto const uCount=aInput.at("segment_count").get<std::size_t>();
   bool bActive=false;
   int64_t iStart=0,iEnd=0,iSourceStart=0,iSourceEnd=0;
   json aEvidence=json::array();
   for(std::size_t u=0;u<uCount;++u) {
      auto const strName="segment-"+std::to_string(u)+".pcm";
      auto const aRecord=Load(aPCM/(strName+".json"));
      auto const iBegin=aRecord.at("start_sample").get<int64_t>();
      auto const iFinish=aRecord.at("end_sample").get<int64_t>();
      auto const aPath=aPCM/strName;
      if(!fs::is_regular_file(aPath) || iFinish<=iBegin ||
         fs::file_size(aPath)!=static_cast<uint64_t>(iFinish-iBegin)*2 ||
         (u>0 && iBegin<iSourceEnd))
         throw std::runtime_error("Invalid PCM segment timeline");
      if(u==0) iSourceStart=iBegin;
      iSourceEnd=iFinish;
      aEvidence.push_back({{"sha256",Fingerprint(aPath)},{"start",iBegin},{"end",iFinish}});
      std::ifstream aIn(aPath,std::ios::binary);
      std::array<int16_t,320> arrSamples{};
      int64_t iOffset=0;
      while(iOffset<iFinish-iBegin) {
         auto const uCountFrame=static_cast<std::size_t>(std::min<int64_t>(320,iFinish-iBegin-iOffset));
         aIn.read(reinterpret_cast<char*>(arrSamples.data()),static_cast<std::streamsize>(uCountFrame*2));
         if(!aIn) throw std::runtime_error("Cannot read PCM for trim plan");
         double flSum=0;
         for(std::size_t j=0;j<uCountFrame;++j) {
            double const fl=static_cast<double>(arrSamples[j])/32768.0;
            flSum+=fl*fl;
         }
         if(std::sqrt(flSum/uCountFrame)>=0.00316227766) {
            if(!bActive) iStart=iBegin+iOffset;
            iEnd=iBegin+iOffset+static_cast<int64_t>(uCountFrame);
            bActive=true;
         }
         iOffset+=static_cast<int64_t>(uCountFrame);
      }
   }
   if(!uCount) throw std::runtime_error("Empty PCM extraction");
   constexpr int64_t iMargin=5*16000;
   int64_t const iTrimStart=bActive?std::max(iSourceStart,iStart-iMargin):iSourceStart;
   int64_t const iTrimEnd=bActive?std::min(iSourceEnd,iEnd+iMargin):iSourceEnd;
   json const aPlan={{"schemaVersion",1},{"complete",true},
      {"algorithm","pcm-rms-20ms-v1"},{"audio_only",true},
      {"visual_activity_qualified",false},{"speech_classification",false},
      {"threshold_rms",0.00316227766},{"sample_rate",16000},
      {"first_active_sample",bActive?json(iStart):json(nullptr)},
      {"last_active_sample",bActive?json(iEnd):json(nullptr)},
      {"trim_start_sample",iTrimStart},{"trim_end_sample",iTrimEnd},
      {"trim_start_us",iTrimStart*1000000/16000},
      {"trim_end_us",iTrimEnd*1000000/16000},
      {"source_segments",aEvidence}};
   if(fs::exists(aOutput)) {
      if(Load(aOutput)!=aPlan) throw std::runtime_error("Trim plan differs; existing plan retained");
      return;
   }
   Publish(aOutput,aPlan);
}
} // namespace videodubb::preparation
