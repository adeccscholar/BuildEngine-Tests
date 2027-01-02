#pragma once
#include "../ResourceMonitor.h"
#include <whisper.h>
#include "Terminology.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <vector>
#include <memory>
#include <algorithm>
#include <limits>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <cstdint>
#include <string>
#include <cmath>

namespace videodubb {
using json = nlohmann::json;
namespace fs = std::filesystem;

/** \brief Read a persisted JSON record.
\param aPath Record path.
\returns Parsed record.
\throw std::exception On invalid input.
*/
inline json ReadRecord(fs::path const& aPath) {
   std::ifstream aFile(aPath);
   if(!aFile) throw std::runtime_error("Cannot open JSON record");
   return json::parse(aFile);
   }

/** \brief Publish a checkpoint by rename.
\param aPath Destination.
\param aRecord Record to publish.
\throw std::exception On I/O failure.
*/
inline void Publish(fs::path const& aPath, json const& aRecord) {
   auto aTemp = aPath;
   aTemp += ".partial";
   std::ofstream aFile(aTemp);
   aFile << aRecord.dump(2) << '\n';
   aFile.close();
   if(!aFile) throw std::runtime_error("Transcript write failed");
   fs::rename(aTemp, aPath);
   }

struct AudioSegment {
   int64_t iStart = 0;
   int64_t iEnd = 0;
   std::vector<float> vecSamples;
   };

/** \brief Load one bounded extraction segment.
\param aDirectory Extraction directory.
\param uId Segment identifier.
\returns PCM converted to normalized floats.
\throw std::exception On inconsistent metadata or PCM.
*/
inline AudioSegment ReadSegment(fs::path const& aDirectory, std::size_t uId) {
   std::string const strName = "segment-" + std::to_string(uId) + ".pcm";
   auto const aMeta = ReadRecord(aDirectory / (strName + ".json"));
   auto const iCount = aMeta.at("sample_count").get<int64_t>();
   auto const iStart = aMeta.at("start_sample").get<int64_t>();
   auto const iEnd = aMeta.at("end_sample").get<int64_t>();
   if(aMeta.at("id") != uId || aMeta.at("file") != strName ||
      iCount <= 0 || iCount > 4800000 ||
      iStart > std::numeric_limits<int64_t>::max() - iCount || iEnd != iStart + iCount)
      throw std::runtime_error("Invalid PCM metadata");
   auto const aPath = aDirectory / strName;
   if(fs::file_size(aPath) != static_cast<uint64_t>(iCount) * 2)
      throw std::runtime_error("PCM size mismatch");
   std::ifstream aFile(aPath, std::ios::binary);
   std::vector<int16_t> vecPcm(static_cast<std::size_t>(iCount));
   aFile.read(reinterpret_cast<char*>(vecPcm.data()), static_cast<std::streamsize>(iCount * 2));
   if(!aFile) throw std::runtime_error("PCM read failed");
   AudioSegment aResult{iStart, iEnd, {}};
   aResult.vecSamples.reserve(vecPcm.size());
   for(auto iSample : vecPcm) aResult.vecSamples.push_back(static_cast<float>(iSample) / 32768.0f);
   return aResult;
   }

struct WhisperDeleter {
   void operator()(whisper_context* pContext) const noexcept { whisper_free(pContext); }
   };

/** \brief Transcribe disjoint, quiet-boundary audio windows.
\details PCM storage boundaries are independent of recognition windows. Source coordinates are retained.
\param aInput Completed extraction directory.
\param aOutput New transcript directory.
\param aModel Local Whisper model.
\param strLanguage Whisper language code or auto.
\param iThreads Inference thread count.
\param iDevice Whisper GPU ordinal or -1 for CPU.
\param strDevice Requested GGML device name.
\throw std::exception On validation, inference or persistence failure.
\note Energy-based quiet detection is not qualified voice activity detection.
*/
inline void Transcribe(fs::path const& aInput, fs::path const& aOutput,
                       fs::path const& aModel, std::string const& strLanguage,
                       int iThreads, int iDevice, std::string const& strDevice) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("schemaVersion") != 1 || aManifest.at("complete") != true ||
      aManifest.at("sample_rate") != 16000 || aManifest.at("channels") != 1 ||
      aManifest.at("format") != "s16le" ||
      aManifest.at("time_base").at("num") != 1 || aManifest.at("time_base").at("den") != 16000)
      throw std::runtime_error("Unsupported or incomplete extraction");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   if(!uCount || !fs::is_regular_file(aModel)) throw std::runtime_error("Missing audio or model");
   if(strLanguage != "auto" && whisper_lang_id(strLanguage.c_str()) < 0)
      throw std::runtime_error("Invalid Whisper language");
   auto const strUtf8 = aModel.u8string();
   std::string const strModel(strUtf8.begin(), strUtf8.end());
   auto aContextParams = whisper_context_default_params();
   aContextParams.use_gpu = iDevice >= 0;
   aContextParams.gpu_device = iDevice >= 0 ? iDevice : 0;
   std::unique_ptr<whisper_context, WhisperDeleter> upContext(
      whisper_init_from_file_with_params(strModel.c_str(), aContextParams));
   if(!upContext) throw std::runtime_error("Whisper model initialization failed");
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   auto aParams = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
   aParams.n_threads = iThreads;
   aParams.language = strLanguage.c_str();
   aParams.translate = false;
   aParams.no_context = true;
   aParams.print_progress = false;
   aParams.print_realtime = false;
   aParams.print_timestamps = false;
   aParams.print_special = false;
   // Scan the continuous PCM stream, including storage boundaries, for quiet runs.
   // Storage chunks are not recognition windows.
   constexpr int64_t iTarget=30*16000, iMinimum=15*16000, iMaximum=60*16000;
   constexpr int64_t iQuietMinimum=2400;
   constexpr double flQuietRms=0.00316227766;
   std::vector<int64_t> vecCuts{0};
   std::vector<int64_t> vecPauses;
   int64_t iTotal=0,iQuietStart=-1;
   double flFrameEnergy=0;
   int iFrameSamples=0;
   auto CloseQuiet=[&](int64_t iEnd) {
      if(iQuietStart>=0 && iEnd-iQuietStart>=iQuietMinimum)
         vecPauses.push_back(iQuietStart+(iEnd-iQuietStart)/2);
      iQuietStart=-1;
      };
   for(std::size_t u=0;u<uCount;++u) {
      auto const aAudio=ReadSegment(aInput,u);
      if(aAudio.iStart!=iTotal) throw std::runtime_error("Non-contiguous PCM timeline");
      for(float fl:aAudio.vecSamples) {
         flFrameEnergy+=static_cast<double>(fl)*fl;
         ++iFrameSamples; ++iTotal;
         if(iFrameSamples==320) {
            auto const iFrameStart=iTotal-320;
            if(flFrameEnergy/320<=flQuietRms*flQuietRms) {
               if(iQuietStart<0) iQuietStart=iFrameStart;
               }
            else CloseQuiet(iFrameStart);
            flFrameEnergy=0; iFrameSamples=0;
            }
         }
      }
   CloseQuiet(iTotal-iFrameSamples);
   while(iTotal-vecCuts.back()>iMaximum) {
      auto const iStart=vecCuts.back();
      auto aFirst=std::lower_bound(vecPauses.begin(),vecPauses.end(),iStart+iMinimum);
      auto aLast=std::upper_bound(aFirst,vecPauses.end(),iStart+iMaximum);
      if(aFirst==aLast)
         throw std::runtime_error("No qualified quiet boundary within 60 seconds at sample "+std::to_string(iStart));
      auto const aBest=std::min_element(aFirst,aLast,[&](int64_t iA,int64_t iB) {
         return std::abs(iA-iStart-iTarget)<std::abs(iB-iStart-iTarget);
         });
      vecCuts.push_back(*aBest);
      }
   // Prefer another natural boundary for a long final window.
   if(iTotal-vecCuts.back()>45*16000) {
      auto const iStart=vecCuts.back();
      auto aFirst=std::lower_bound(vecPauses.begin(),vecPauses.end(),iStart+iMinimum);
      auto aLast=std::upper_bound(aFirst,vecPauses.end(),iTotal-iMinimum);
      if(aFirst!=aLast) vecCuts.push_back(*std::min_element(aFirst,aLast,[&](int64_t iA,int64_t iB) {
         return std::abs(iA-iStart-iTarget)<std::abs(iB-iStart-iTarget);
         }));
      }
   vecCuts.push_back(iTotal);
   auto const uWindows=vecCuts.size()-1;
   Publish(aOutput/"acoustic-segments.json",{{"sample_rate",16000},{"cuts",vecCuts},
      {"quiet_rms",flQuietRms},{"minimum_quiet_samples",iQuietMinimum},
      {"classification","energy-only"},{"overlap_samples",0}});
   aParams.token_timestamps=true;
   if(strLanguage=="de") aParams.initial_prompt=szGermanTechnicalPrompt;
   std::size_t uStorage=0;
   auto aStorage=ReadSegment(aInput,uStorage);
   auto const aBegin=std::chrono::steady_clock::now();
   auto aHeartbeat=aBegin;
   for(std::size_t uId=0;uId<uWindows;++uId) {
      auto const iOrigin=vecCuts[uId];
      auto const iLimit=vecCuts[uId+1];
      std::vector<float> vecWindow;
      vecWindow.reserve(static_cast<std::size_t>(iLimit-iOrigin));
      auto iPosition=iOrigin;
      while(iPosition<iLimit) {
         if(iPosition==aStorage.iEnd) aStorage=ReadSegment(aInput,++uStorage);
         auto const iTo=std::min(iLimit,aStorage.iEnd);
         vecWindow.insert(vecWindow.end(),aStorage.vecSamples.begin()+(iPosition-aStorage.iStart),
            aStorage.vecSamples.begin()+(iTo-aStorage.iStart));
         iPosition=iTo;
         }
      double flEnergy = 0.0, flPeak = 0.0;
      for(float flSample : vecWindow) {
         flEnergy += static_cast<double>(flSample) * flSample;
         flPeak = std::max(flPeak, std::abs(static_cast<double>(flSample)));
         }
      auto const flRms = std::sqrt(flEnergy / vecWindow.size());
      bool const bDigitalSilence = flPeak == 0.0;
      if(!bDigitalSilence) adecc::ai::Resources().Checkpoint();
      if(!bDigitalSilence && whisper_full(upContext.get(), aParams, vecWindow.data(), static_cast<int>(vecWindow.size())) != 0)
         throw std::runtime_error("Whisper inference failed at segment " + std::to_string(uId));
      json aSpans = json::array();
      auto const iWindowSize = static_cast<int64_t>(vecWindow.size());
      auto Map = [&](int64_t iTick) {
         return iOrigin + std::clamp<int64_t>(iTick, 0, iWindowSize / 160 + 1) * 160;
         };
      for(int i = 0; !bDigitalSilence && i < whisper_full_n_segments(upContext.get()); ++i) {
         auto const iStart = std::clamp(Map(whisper_full_get_segment_t0(upContext.get(), i)), iOrigin, iOrigin + iWindowSize);
         auto const iEnd = std::clamp(Map(whisper_full_get_segment_t1(upContext.get(), i)), iStart, iOrigin + iWindowSize);
         if(iEnd <= iStart) continue;
         auto const* szText = whisper_full_get_segment_text(upContext.get(), i);
         if(!szText) throw std::runtime_error("Missing Whisper segment text");
         aSpans.push_back({{"id", std::to_string(uId) + ":" + std::to_string(i)},
            {"start_sample", iStart}, {"end_sample", iEnd}, {"text", szText}});
         json aTokens=json::array();
         for(int j=0;j<whisper_full_n_tokens(upContext.get(),i);++j) {
            auto const aToken=whisper_full_get_token_data(upContext.get(),i,j);
            if(aToken.id>=whisper_token_eot(upContext.get())) continue;
            auto const* szToken=whisper_full_get_token_text(upContext.get(),i,j);
            aTokens.push_back({{"text",szToken?szToken:""},{"probability",aToken.p},
               {"start_sample",aToken.t0<0?json(nullptr):json(std::clamp(Map(aToken.t0),iOrigin,iLimit))},
               {"end_sample",aToken.t1<0?json(nullptr):json(std::clamp(Map(aToken.t1),iOrigin,iLimit))}});
            }
         aSpans.back()["tokens"]=std::move(aTokens);
         }
      Publish(aOutput / ("segment-" + std::to_string(uId) + ".json"),
         {{"id", uId}, {"start_sample", iOrigin}, {"end_sample", iLimit},
          {"language_id", bDigitalSilence ? -1 : whisper_full_lang_id(upContext.get())}, {"audio_activity", {{"rms",flRms},{"peak",flPeak},{"digital_silence",bDigitalSilence}}}, {"spans", std::move(aSpans)}});
      auto const aNow = std::chrono::steady_clock::now();
      if(aNow - aHeartbeat >= std::chrono::seconds(10) || uId + 1 == uWindows) {
         std::cerr << "Transcription: " << uId + 1 << "/" << uWindows << '\n';
         aHeartbeat = aNow;
         }
      }
   double const flSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - aBegin).count();
   Publish(aOutput / "manifest.json", {{"schemaVersion", 1}, {"complete", true},
      {"extraction", aManifest}, {"segment_count", uWindows}, {"transcription_revision",3}, {"model", strModel},
      {"whisper_version", whisper_version()}, {"language", strLanguage}, {"gpu_requested", iDevice >= 0}, {"device_requested", strDevice}, {"gpu_ordinal", iDevice},
      {"threads", iThreads}, {"overlap_samples", 0}, {"audio_samples", iTotal},
      {"elapsed_seconds", flSeconds}, {"real_time_factor", flSeconds / (static_cast<double>(iTotal) / 16000.0)}});
   }
}
