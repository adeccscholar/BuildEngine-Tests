#pragma once
#include "../ResourceMonitor.h"
#include <whisper.h>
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

/** \brief Transcribe extracted audio with bounded adjacent context.
\details Midpoint ownership assigns each recognized span to its core segment.
Only contiguous neighbors contribute overlap. Checkpoints retain source sample coordinates.
\param aInput Completed extraction directory.
\param aOutput New transcript directory.
\param aModel Local Whisper model.
\param strLanguage Whisper language code or auto.
\param iThreads Inference thread count.
\param iDevice Whisper GPU ordinal or -1 for CPU.
\param strDevice Requested GGML device name.
\throw std::exception On validation, inference or persistence failure.
\note Midpoint ownership is heuristic; boundary duplicates and omissions require qualification.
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
   constexpr std::size_t uOverlap = 32000;
   AudioSegment aPrevious;
   auto aCurrent = ReadSegment(aInput, 0);
   int64_t iTotal = 0;
   auto const aBegin = std::chrono::steady_clock::now();
   auto aHeartbeat = aBegin;
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      AudioSegment aNext;
      if(uId + 1 < uCount) aNext = ReadSegment(aInput, uId + 1);
      std::vector<float> vecWindow;
      auto iOrigin = aCurrent.iStart;
      if(!aPrevious.vecSamples.empty() && aPrevious.iEnd == aCurrent.iStart) {
         auto const uSize = std::min(uOverlap, aPrevious.vecSamples.size());
         vecWindow.insert(vecWindow.end(), aPrevious.vecSamples.end() - uSize, aPrevious.vecSamples.end());
         iOrigin = aPrevious.iEnd - static_cast<int64_t>(uSize);
         }
      vecWindow.insert(vecWindow.end(), aCurrent.vecSamples.begin(), aCurrent.vecSamples.end());
      if(!aNext.vecSamples.empty() && aCurrent.iEnd == aNext.iStart) {
         auto const uSize = std::min(uOverlap, aNext.vecSamples.size());
         vecWindow.insert(vecWindow.end(), aNext.vecSamples.begin(), aNext.vecSamples.begin() + uSize);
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
         auto const iMid = iStart + (iEnd - iStart) / 2;
         if(iEnd <= iStart || iMid < aCurrent.iStart || iMid >= aCurrent.iEnd) continue;
         auto const* szText = whisper_full_get_segment_text(upContext.get(), i);
         if(!szText) throw std::runtime_error("Missing Whisper segment text");
         aSpans.push_back({{"id", std::to_string(uId) + ":" + std::to_string(i)},
            {"start_sample", iStart}, {"end_sample", iEnd}, {"text", szText}});
         }
      Publish(aOutput / ("segment-" + std::to_string(uId) + ".json"),
         {{"id", uId}, {"start_sample", aCurrent.iStart}, {"end_sample", aCurrent.iEnd},
          {"language_id", bDigitalSilence ? -1 : whisper_full_lang_id(upContext.get())}, {"audio_activity", {{"rms",flRms},{"peak",flPeak},{"digital_silence",bDigitalSilence}}}, {"spans", std::move(aSpans)}});
      iTotal += static_cast<int64_t>(aCurrent.vecSamples.size());
      auto const aNow = std::chrono::steady_clock::now();
      if(aNow - aHeartbeat >= std::chrono::seconds(10) || uId + 1 == uCount) {
         std::cerr << "Transcription: " << uId + 1 << "/" << uCount << '\n';
         aHeartbeat = aNow;
         }
      aPrevious = std::move(aCurrent);
      aCurrent = std::move(aNext);
      }
   double const flSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - aBegin).count();
   Publish(aOutput / "manifest.json", {{"schemaVersion", 1}, {"complete", true},
      {"extraction", aManifest}, {"segment_count", uCount}, {"model", strModel},
      {"whisper_version", whisper_version()}, {"language", strLanguage}, {"gpu_requested", iDevice >= 0}, {"device_requested", strDevice}, {"gpu_ordinal", iDevice},
      {"threads", iThreads}, {"overlap_samples", uOverlap}, {"audio_samples", iTotal},
      {"elapsed_seconds", flSeconds}, {"real_time_factor", flSeconds / (static_cast<double>(iTotal) / 16000.0)}});
   }
}
