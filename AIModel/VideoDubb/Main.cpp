#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>
#include <charconv>
#include <limits>
#include <span>
#include <cstring>
#include <cerrno>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <cstdint>
#include <nlohmann/json.hpp>
#include "Transcription.h"
#include "Assembly.h"
#include "Correction.h"
#include "Progress.h"
#include "Reconstruction.h"
#include "Prosody.h"
#include "SentenceProsody.h"
#include "VisualAnchors.h"
#include "ShotAnalysis.h"
#include "ReferenceEvaluation.h"
#include "Translation.h"
#include "SpeechPlan.h"
#include "SpeechOutput.h"
#include "QwenSpeechOutput.h"
#include "VideoOutput.h"
#include "Subtitles.h"
#include "Production.h"
#include "MediaPreparation.h"
#include "MediaTrim.h"
#include "../AISpeakerAnalysis/Analysis.h"
#include "../knowledge/KnowledgeSelection.h"
#include "ModelSelection.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
#include <libavutil/log.h>
#include <libavutil/mathematics.h>
#include <libswresample/swresample.h>
}

namespace {
using json = nlohmann::json;

/** \brief Release an opened media input.
\details FFmpeg owns the format context and its streams.
\param pContext Open input context.
*/
struct InputDeleter {
   void operator()(AVFormatContext* pContext) const noexcept {
      avformat_close_input(&pContext);
      }
   };

/** \brief Check an FFmpeg result.
\details Preserve the native diagnostic.
\param iResult FFmpeg result code.
\param strOperation Operation name.
\throw std::runtime_error On a negative result.
*/
void Check(int iResult, std::string const& strOperation) {
   if(iResult < 0) {
      char szError[AV_ERROR_MAX_STRING_SIZE]{};
      av_strerror(iResult, szError, sizeof(szError));
      throw std::runtime_error(strOperation + ": " + szError);
      }
   }

/** \brief Inspect a local media file.
\details Retain integer timestamps and rational time bases; do not decode or modify media.
\param aPath Local input file.
\returns Container and stream metadata.
\throw std::runtime_error On invalid input or FFmpeg failure.
*/
json Inspect(std::filesystem::path const& aPath) {
   if(!std::filesystem::is_regular_file(aPath)) {
      throw std::runtime_error("Input must be a local regular file");
      }
   auto const strUtf8 = aPath.u8string();
   std::string const strPath(strUtf8.begin(), strUtf8.end());
   AVFormatContext* pRaw = nullptr;
   Check(avformat_open_input(&pRaw, strPath.c_str(), nullptr, nullptr), "Open input");
   std::unique_ptr<AVFormatContext, InputDeleter> upInput(pRaw);
   Check(avformat_find_stream_info(upInput.get(), nullptr), "Read stream information");
   auto Timestamp = [](int64_t iValue) -> json {
      return iValue == AV_NOPTS_VALUE ? json(nullptr) : json(iValue);
      };
   json aResult = {{"schemaVersion", 1}, {"duration_us", Timestamp(upInput->duration)},
      {"start_us", Timestamp(upInput->start_time)}, {"streams", json::array()}};
   for(unsigned uIndex = 0; uIndex < upInput->nb_streams; ++uIndex) {
      auto const* pStream = upInput->streams[uIndex];
      auto const* pCodec = pStream->codecpar;
      auto const* szType = av_get_media_type_string(pCodec->codec_type);
      json aStream = {{"index", pStream->index}, {"type", szType ? szType : "unknown"},
         {"codec", avcodec_get_name(pCodec->codec_id)},
         {"time_base", {{"num", pStream->time_base.num}, {"den", pStream->time_base.den}}},
         {"start_pts", Timestamp(pStream->start_time)}, {"duration_pts", Timestamp(pStream->duration)}};
      if(pCodec->codec_type == AVMEDIA_TYPE_AUDIO) {
         aStream["sample_rate"] = pCodec->sample_rate;
         aStream["channels"] = pCodec->ch_layout.nb_channels;
         }
      if(pCodec->codec_type == AVMEDIA_TYPE_VIDEO) {
         aStream["width"] = pCodec->width;
         aStream["height"] = pCodec->height;
         }
      if(auto const* pLanguage = av_dict_get(pStream->metadata, "language", nullptr, 0)) {
         aStream["language"] = pLanguage->value;
         }
      aResult["streams"].push_back(std::move(aStream));
      }
   return aResult;
   }

/** \brief Persist bounded PCM segments and their source timeline.
\details Each segment is published by rename; the final manifest marks completion.
A discontinuity starts a new segment rather than silently stretching the timeline.
\note Raw signed 16-bit little-endian mono PCM, 16000 Hz, on Win64x.
*/
class SegmentWriter {
   std::filesystem::path aDirectory;
   std::vector<int16_t> vecSamples;
   int64_t iStart = 0;
   std::size_t uIndex = 0;
   std::size_t uLimit;
   std::chrono::steady_clock::time_point aHeartbeat = std::chrono::steady_clock::now();
public:
   SegmentWriter(std::filesystem::path const& aPath, unsigned uSeconds)
      : aDirectory(aPath), uLimit(static_cast<std::size_t>(uSeconds) * 16000) {
      if(!std::filesystem::create_directory(aDirectory)) {
         throw std::runtime_error("Output directory must not already exist");
         }
      vecSamples.reserve(uLimit);
      }

   void Flush() {
      if(vecSamples.empty()) return;
      std::string const strName = "segment-" + std::to_string(uIndex) + ".pcm";
      auto const aFinal = aDirectory / strName;
      auto const aTemp = aDirectory / (strName + ".partial");
      std::ofstream aFile(aTemp, std::ios::binary);
      aFile.write(reinterpret_cast<char const*>(vecSamples.data()),
         static_cast<std::streamsize>(vecSamples.size() * sizeof(int16_t)));
      aFile.close();
      if(!aFile) throw std::runtime_error("PCM write failed");
      std::filesystem::rename(aTemp, aFinal);
      json const aRecord = {{"id", uIndex}, {"file", strName},
         {"start_sample", iStart}, {"sample_count", vecSamples.size()},
         {"end_sample", iStart + static_cast<int64_t>(vecSamples.size())}};
      auto const aMeta = aDirectory / (strName + ".json");
      auto const aMetaTemp = aDirectory / (strName + ".json.partial");
      std::ofstream aJson(aMetaTemp);
      aJson << aRecord.dump(2) << '\n';
      aJson.close();
      if(!aJson) throw std::runtime_error("Segment metadata write failed");
      std::filesystem::rename(aMetaTemp, aMeta);
      auto const aNow = std::chrono::steady_clock::now();
      if(aNow - aHeartbeat >= std::chrono::seconds(10)) {
         std::cerr << "Extraction: " << uIndex + 1 << " segments\n";
         aHeartbeat = aNow;
         }
      ++uIndex;
      vecSamples.clear();
      }

   void Append(std::span<int16_t const> aSamples, int64_t iPosition) {
      if(!vecSamples.empty() && iPosition != iStart + static_cast<int64_t>(vecSamples.size())) Flush();
      while(!aSamples.empty()) {
         if(vecSamples.empty()) iStart = iPosition;
         auto const uCount = std::min(aSamples.size(), uLimit - vecSamples.size());
         vecSamples.insert(vecSamples.end(), aSamples.begin(), aSamples.begin() + uCount);
         aSamples = aSamples.subspan(uCount);
         iPosition += static_cast<int64_t>(uCount);
         if(vecSamples.size() == uLimit) Flush();
         }
      }

   void Finish(json aManifest) {
      Flush();
      aManifest["segment_count"] = uIndex;
      aManifest["complete"] = true;
      auto const aTemp = aDirectory / "manifest.json.partial";
      std::ofstream aFile(aTemp);
      aFile << aManifest.dump(2) << '\n';
      aFile.close();
      if(!aFile) throw std::runtime_error("Manifest write failed");
      std::filesystem::rename(aTemp, aDirectory / "manifest.json");
      std::cerr << "Extraction complete: " << uIndex << " segments\n";
      }
   };

struct CodecDeleter {
   void operator()(AVCodecContext* p) const noexcept { avcodec_free_context(&p); }
   };
struct PacketDeleter {
   void operator()(AVPacket* p) const noexcept { av_packet_free(&p); }
   };
struct FrameDeleter {
   void operator()(AVFrame* p) const noexcept { av_frame_free(&p); }
   };
struct ResamplerDeleter {
   void operator()(SwrContext* p) const noexcept { swr_free(&p); }
   };

/** \brief Decode a selected audio stream into bounded PCM segments.
\details Preserve absolute source timestamps in a 1/16000 time base.
\param aPath Local media file.
\param aOutput New output directory.
\param iStream Selected audio stream index.
\param uSeconds Maximum segment duration.
\throw std::runtime_error On decode, resampling, timestamp or I/O failure.
*/
void Extract(std::filesystem::path const& aPath, std::filesystem::path const& aOutput,
             int iStream, unsigned uSeconds, bool bRebaseFirstAudioFrame = false) {
   if(!std::filesystem::is_regular_file(aPath)) throw std::runtime_error("Input must be a local regular file");
   auto const strUtf8 = aPath.u8string();
   std::string const strPath(strUtf8.begin(), strUtf8.end());
   AVFormatContext* pRaw = nullptr;
   Check(avformat_open_input(&pRaw, strPath.c_str(), nullptr, nullptr), "Open input");
   std::unique_ptr<AVFormatContext, InputDeleter> upInput(pRaw);
   Check(avformat_find_stream_info(upInput.get(), nullptr), "Read stream information");
   if(iStream < 0 || static_cast<unsigned>(iStream) >= upInput->nb_streams)
      throw std::runtime_error("Invalid stream index");
   auto const* pStream = upInput->streams[iStream];
   if(pStream->codecpar->codec_type != AVMEDIA_TYPE_AUDIO) throw std::runtime_error("Selected stream is not audio");
   auto const* pCodec = avcodec_find_decoder(pStream->codecpar->codec_id);
   if(!pCodec) throw std::runtime_error("Audio decoder unavailable");
   std::unique_ptr<AVCodecContext, CodecDeleter> upCodec(avcodec_alloc_context3(pCodec));
   std::unique_ptr<AVPacket, PacketDeleter> upPacket(av_packet_alloc());
   std::unique_ptr<AVFrame, FrameDeleter> upFrame(av_frame_alloc());
   if(!upCodec || !upPacket || !upFrame) throw std::bad_alloc();
   Check(avcodec_parameters_to_context(upCodec.get(), pStream->codecpar), "Decoder parameters");
   upCodec->pkt_timebase = pStream->time_base;
   Check(avcodec_open2(upCodec.get(), pCodec, nullptr), "Open decoder");
   SegmentWriter aWriter(aOutput, uSeconds);
   std::unique_ptr<SwrContext, ResamplerDeleter> upSwr;
   constexpr AVRational aOutputTime{1, 16000};
   int64_t iNext = 0;
   int64_t iOrigin = 0;
   int64_t iFirstFramePosition = AV_NOPTS_VALUE;
   int64_t iInputSamples = 0;
   int iRate = 0;
   int iFormat = -1;
   AVChannelLayout aInputLayout{};
   struct LayoutGuard {
      AVChannelLayout* pLayout;
      ~LayoutGuard() { av_channel_layout_uninit(pLayout); }
      } aLayoutGuard{&aInputLayout};
   auto Convert = [&](uint8_t const** ppInput, int iCount) {
      int const iCapacity = swr_get_out_samples(upSwr.get(), iCount);
      Check(iCapacity, "Resampler capacity");
      if(iCapacity == 0) return 0;
      std::vector<int16_t> vecOutput(static_cast<std::size_t>(iCapacity));
      uint8_t* pOutput = reinterpret_cast<uint8_t*>(vecOutput.data());
      int const iProduced = swr_convert(upSwr.get(), &pOutput, iCapacity, ppInput, iCount);
      Check(iProduced, "Resample");
      aWriter.Append(std::span<int16_t const>(vecOutput.data(), static_cast<std::size_t>(iProduced)), iNext);
      iNext += iProduced;
      return iProduced;
      };
   auto Drain = [&]() {
      if(upSwr) while(Convert(nullptr, 0) > 0) {}
      };
   auto Process = [&]() {
      auto* pFrame = upFrame.get();
      if(pFrame->sample_rate <= 0 || !av_channel_layout_check(&pFrame->ch_layout))
         throw std::runtime_error("Invalid decoded audio format");
      int64_t const iPts = pFrame->best_effort_timestamp;
      if(iPts == AV_NOPTS_VALUE && !upSwr) throw std::runtime_error("Initial audio timestamp missing");
      int64_t const iExpected = iRate > 0 ? iOrigin + av_rescale_q(iInputSamples, AVRational{1,iRate}, aOutputTime) : 0;
      int64_t iPosition = iPts == AV_NOPTS_VALUE ? iExpected :
         av_rescale_q(iPts,pStream->time_base,aOutputTime);
      if(bRebaseFirstAudioFrame) {
         if(iFirstFramePosition == AV_NOPTS_VALUE) {
            iFirstFramePosition = iPosition;
         }
         iPosition -= iFirstFramePosition;
      }
      // Allow timestamp quantization of one source tick plus one output sample.
      int64_t const iTolerance = std::max<int64_t>(1, av_rescale_q_rnd(1, pStream->time_base, aOutputTime, AV_ROUND_UP)) + 1;
      bool const bChange = !upSwr || iRate != pFrame->sample_rate || iFormat != pFrame->format ||
         av_channel_layout_compare(&aInputLayout, &pFrame->ch_layout) != 0 ||
         iPosition < iExpected - iTolerance || iPosition > iExpected + iTolerance;
      if(bChange) {
         Drain();
         aWriter.Flush();
         upSwr.reset();
         av_channel_layout_uninit(&aInputLayout);
         Check(av_channel_layout_copy(&aInputLayout, &pFrame->ch_layout), "Channel layout");
         AVChannelLayout aMono = AV_CHANNEL_LAYOUT_MONO;
         SwrContext* pSwr = nullptr;
         int const iResult = swr_alloc_set_opts2(&pSwr, &aMono, AV_SAMPLE_FMT_S16, 16000,
            &aInputLayout, static_cast<AVSampleFormat>(pFrame->format), pFrame->sample_rate, 0, nullptr);
         upSwr.reset(pSwr);
         Check(iResult, "Allocate resampler");
         Check(swr_init(upSwr.get()), "Initialize resampler");
         iRate = pFrame->sample_rate;
         iFormat = pFrame->format;
         iOrigin = iNext = iPosition;
         iInputSamples = 0;
         }
      int const iPlanes = av_sample_fmt_is_planar(static_cast<AVSampleFormat>(pFrame->format)) ? pFrame->ch_layout.nb_channels : 1;
      std::vector<uint8_t const*> vecInput(static_cast<std::size_t>(iPlanes));
      for(int i = 0; i < iPlanes; ++i) vecInput[i] = pFrame->extended_data[i];
      Convert(vecInput.data(), pFrame->nb_samples);
      iInputSamples += pFrame->nb_samples;
      av_frame_unref(pFrame);
      };
   auto Receive = [&]() {
      for(;;) {
         int const iResult = avcodec_receive_frame(upCodec.get(), upFrame.get());
         if(iResult == AVERROR(EAGAIN) || iResult == AVERROR_EOF) return;
         Check(iResult, "Decode audio");
         Process();
         }
      };
   for(;;) {
      int const iResult = av_read_frame(upInput.get(), upPacket.get());
      if(iResult == AVERROR_EOF) break;
      Check(iResult, "Read packet");
      if(upPacket->stream_index == iStream) {
         Check(avcodec_send_packet(upCodec.get(), upPacket.get()), "Send audio packet");
         Receive();
         }
      av_packet_unref(upPacket.get());
      }
   Check(avcodec_send_packet(upCodec.get(), nullptr), "Flush decoder");
   Receive();
   Drain();
   if(!upSwr) throw std::runtime_error("No audio decoded");
   aWriter.Finish({{"schemaVersion", 1}, {"source", strPath}, {"stream_index", iStream},
      {"sample_rate", 16000}, {"channels", 1}, {"format", "s16le"},
      {"time_base", {{"num", 1}, {"den", 16000}}}, {"segment_seconds", uSeconds},
      {"source_time_base", {{"num", pStream->time_base.num}, {"den", pStream->time_base.den}}},
      {"rebase_first_audio_frame",bRebaseFirstAudioFrame},
      {"audio_origin_sample",bRebaseFirstAudioFrame?json(iFirstFramePosition):json(nullptr)}});
   }

int ParseNumber(wchar_t const* szValue, int iMin, int iMax) {
   std::wstring_view const svValue(szValue);
   if(svValue.empty()) throw std::runtime_error("Missing numeric argument");
   int iValue = 0;
   for(wchar_t ch : svValue) {
      if(ch < L'0' || ch > L'9' || iValue > (iMax - (ch - L'0')) / 10)
         throw std::runtime_error("Invalid numeric argument");
      iValue = iValue * 10 + static_cast<int>(ch - L'0');
      }
   if(iValue < iMin || iValue > iMax) throw std::runtime_error("Numeric argument out of range");
   return iValue;
   }


/** \brief Reuse or rebuild content-addressed PCM extraction.
\details Existing complete segments are validated, including their sizes.
Invalid or interrupted stages are archived before recomputation.
\param aSource Local media file.
\param aOutput PCM directory.
\param iStream Source audio stream index.
\param uSeconds Segment length in seconds.
\throw std::exception On invalid media, extraction or persistence failure.
*/
void ExtractReusable(std::filesystem::path const& aSource, std::filesystem::path const& aOutput,
                     int iStream, unsigned uSeconds) {
   namespace fs=std::filesystem;
   using videodubb::preparation::Load;
   using videodubb::preparation::Fingerprint;
   using videodubb::preparation::Publish;
   json const aKey={{"schemaVersion",1},{"source_sha256",Fingerprint(aSource)},
      {"stream_index",iStream},{"segment_seconds",uSeconds}};
   if(fs::exists(aOutput)) {
      bool bReusable=false;
      try {
         if(Load(aOutput/"source-key.json")==aKey) {
            auto const aManifest=Load(aOutput/"manifest.json");
            if(aManifest.at("complete")!=true ||
               aManifest.at("stream_index")!=iStream ||
               aManifest.at("segment_seconds")!=uSeconds)
               throw std::runtime_error("Extraction manifest mismatch");
            bReusable=true;
            auto const uCount=aManifest.at("segment_count").get<std::size_t>();
            for(std::size_t u=0;u<uCount;++u) {
               auto const strName="segment-"+std::to_string(u)+".pcm";
               auto const aRecord=Load(aOutput/(strName+".json"));
               auto const iSamples=aRecord.at("sample_count").get<int64_t>();
               if(iSamples<=0 || !fs::is_regular_file(aOutput/strName) ||
                  fs::file_size(aOutput/strName)!=static_cast<uint64_t>(iSamples)*2) {
                  bReusable=false;
                  break;
               }
            }
         }
      }
      catch(std::exception const&) { bReusable=false; }
      if(bReusable) {
         std::cerr << "Reuse validated PCM extraction\n";
         return;
      }
      for(std::size_t u=1;;++u) {
         auto aArchive=aOutput;
         aArchive += ".interrupted-"+std::to_string(u);
         if(!fs::exists(aArchive)) {
            fs::rename(aOutput,aArchive);
            std::cerr << "Archived previous PCM stage: " << aArchive.string() << '\n';
            break;
         }
      }
   }
   Extract(aSource,aOutput,iStream,uSeconds);
   Publish(aOutput/"source-key.json",aKey);
}

/** \brief Require an active-sound onset within the retained leading margin.
\details A fully silent or minutes-delayed WAV is never accepted merely because
its byte size matches the trimmed MP4 duration. The same 20-ms RMS threshold
is used in the original trim plan and the acoustic-analysis stage.
\param aAnalysis Acoustic activity analysis derived from trimmed PCM.
\throw std::runtime_error On an empty or excessive silent lead-in.
*/
void ValidateTrimmedAudioStart(nlohmann::json const& aAnalysis) {
   auto const& aIntervals=aAnalysis.at("candidate_intervals");
   if(aIntervals.empty()) throw std::runtime_error("Trimmed audio has no measurable activity");
   int64_t const iOnset=aIntervals.at(0).at("start_sample").get<int64_t>();
   if(iOnset<0 || iOnset>5*16000)
      throw std::runtime_error("Trimmed audio still contains more than five seconds of silent lead-in");
}

/** \brief Prepare synchronized audio exclusively from the trimmed MP4.
\details Original media PCM is used only to estimate the trim plan. The
finished MP4 is the sole source for the WAV, PCM and speaker analysis.
Audio decoding rebases the first decoded trimmed audio frame to sample zero.
\param aSource Original local video file.
\param aWorkspace Dedicated preparation workspace.
\throw std::exception On invalid media, extraction or artifact inconsistencies.
*/
void PrepareMedia(std::filesystem::path const& aSource,std::filesystem::path const& aWorkspace) {
   namespace fs=std::filesystem;
   namespace prep=videodubb::preparation;
   if(!fs::is_regular_file(aSource)) throw std::runtime_error("Missing input media");
   if(fs::exists(aWorkspace/"00-source") || fs::exists(aWorkspace/"01-pcm") ||
      fs::exists(aWorkspace/"02-audio.wav") || fs::exists(aWorkspace/"04-trimmed.mp4"))
      throw std::runtime_error("Legacy preparation workspace; use a new directory");

   fs::create_directories(aWorkspace);

   auto const aTrimInput=aWorkspace/"00-trim-input";
   auto const aPlan=aWorkspace/"01-trim-plan.json";
   auto const aTrimmed=aWorkspace/"02-trimmed.mp4";
   auto const aPCM=aWorkspace/"03-pcm";
   auto const aWAV=aWorkspace/"04-audio.wav";
   auto const aAnalysis=aWorkspace/"05-acoustic-analysis.json";
   auto const aComplete=aWorkspace/"manifest.json";
   auto const strSourceHash=prep::Fingerprint(aSource);

   if(fs::exists(aComplete)) {
      auto const aPrior=prep::Load(aComplete);
      if(aPrior.value("schemaVersion",0)!=4) {
         // Old outputs padded the original 4:30 source offset into the WAV.
         // Keep old media and metadata for diagnosis, never reuse as current.
         for(auto const& aPath:{
               aComplete,aPCM,aWAV,fs::path(aWAV.string()+".manifest.json"),
               aAnalysis}) prep::PreserveInterrupted(aPath);
      }
      else {
         if(aPrior.at("source_sha256").get<std::string>()!=strSourceHash ||
            aPrior.at("trimmed_sha256").get<std::string>()!=prep::Fingerprint(aTrimmed) ||
            aPrior.at("wav_sha256").get<std::string>()!=prep::Fingerprint(aWAV) ||
            prep::Load(aPCM/"manifest.json").value("rebase_first_audio_frame",false)!=true ||
            prep::Load(aAnalysis).at("complete")!=true)
            throw std::runtime_error("Prepared media differs; existing results preserved");
         ValidateTrimmedAudioStart(prep::Load(aAnalysis));
         std::cerr << "Reuse WAV decoded from trimmed MP4 (zero-based)\n";
         return;
      }
   }

   if(!fs::exists(aPlan)) {
      auto const aOriginalInfo=Inspect(aSource);
      bool bOriginalAudio=false;
      for(auto const& aStream:aOriginalInfo.at("streams")) {
         if(aStream.at("type")!="audio") continue;
         ExtractReusable(aSource,aTrimInput,aStream.at("index").get<int>(),30);
         bOriginalAudio=true;
         break;
      }
      if(!bOriginalAudio) throw std::runtime_error("No audio stream in source video");
      prep::PlanTrim(aTrimInput,aPlan);
   }
   prep::TrimRemux(aSource,aPlan,aTrimmed);

   // Decode the trimmed MP4 itself; original PCM cannot enter the WAV.
   auto const aInfo=Inspect(aTrimmed);
   int64_t const iDurationUs=aInfo.at("duration_us").get<int64_t>();
   if(iDurationUs<=0) throw std::runtime_error("Invalid trimmed MP4 duration");
   int64_t const iVideoSamples=av_rescale_q(iDurationUs,AV_TIME_BASE_Q,AVRational{1,16000});
   bool bVideo=false,bAudio=false;
   for(auto const& aStream:aInfo.at("streams")) {
      if(aStream.at("type")=="video") bVideo=true;
      if(aStream.at("type")!="audio" || bAudio) continue;
      if(fs::exists(aPCM)) {
         bool bReusable=false;
         try {
            auto const aOld=prep::Load(aPCM/"manifest.json");
            bReusable=aOld.value("rebase_first_audio_frame",false) &&
               aOld.at("complete")==true &&
               aOld.at("source").get<std::string>()==prep::Utf8(aTrimmed);
         }
         catch(std::exception const&) { bReusable=false; }
         if(!bReusable) {
            prep::PreserveInterrupted(aPCM);
            prep::PreserveInterrupted(aWAV);
            prep::PreserveInterrupted(fs::path(aWAV.string()+".manifest.json"));
            prep::PreserveInterrupted(aAnalysis);
         }
      }
      if(!fs::exists(aPCM)) Extract(aTrimmed,aPCM,aStream.at("index").get<int>(),30,true);
      bAudio=true;
   }
   if(!bVideo || !bAudio) throw std::runtime_error("Trimmed video or audio stream missing");
   // The WAV is assembled from normalized, decoded audio of aTrimmed only.
   adecc::ai::speaker_analysis::AnalyzeTo(aPCM,aAnalysis);
   ValidateTrimmedAudioStart(prep::Load(aAnalysis));
   prep::ExportWave(aPCM,aWAV,iVideoSamples);
   auto const aWAVManifest=prep::Load(fs::path(aWAV.string()+".manifest.json"));
   if(aWAVManifest.at("origin_sample")!=0 ||
      aWAVManifest.at("total_samples")!=iVideoSamples ||
      fs::file_size(aWAV)!=44+static_cast<uint64_t>(iVideoSamples)*2)
      throw std::runtime_error("WAV length does not match trimmed video");
   // Guard against reintroducing minutes of dead lead-in.
   auto const aAudioStart=prep::Load(aPCM/"segment-0.pcm.json").at("start_sample").get<int64_t>();
   if(aAudioStart!=0) throw std::runtime_error("Trimmed WAV source did not begin at sample zero");
   prep::Publish(aComplete,{{"schemaVersion",4},{"complete",true},
      {"source_sha256",strSourceHash},
      {"trimmed_sha256",prep::Fingerprint(aTrimmed)},
      {"wav_sha256",prep::Fingerprint(aWAV)},
      {"video_duration_us",iDurationUs},{"wav_samples",iVideoSamples},
      {"origin_sample",0},{"timeline","trimmed-mp4-direct-audio-v4"},
      {"speaker_analysis",prep::Load(aAnalysis)}});
   if(fs::exists(aTrimInput)) fs::remove_all(aTrimInput);
   std::cout << "WAV created directly from trimmed MP4: " << aWAV.string() << '\n';
}

struct VoiceBackendOptions {
   std::filesystem::path aModelsRoot;
   std::filesystem::path aSpeakerCatalog;
   std::string strSpeakerId;
   std::string strDevice;
};

/** \brief Retain an existing output under a unique archive name.
\param aPath Existing output.
\returns Archive path.
\throw std::filesystem::filesystem_error On rename failure.
*/
std::filesystem::path Archive(std::filesystem::path const& aPath) {
      auto aArchive=aPath;
      for(std::size_t u=1;;++u) {
         aArchive=aPath;
         aArchive += ".interrupted-"+std::to_string(u);
         if(!std::filesystem::exists(aArchive)) break;
         }
      std::filesystem::rename(aPath,aArchive);
      std::cerr << "Retained " << aArchive.string() << '\n';
      return aArchive;
   }

/** \brief Execute the available dubbing stages in a persistent workspace.
\details Completed stages are reused. Existing incomplete stages are never overwritten.
\param aMedia Original media file.
\param aRoot Workspace directory.
\param aExecutable Executable path for configuration and knowledge lookup.
\throw std::exception On invalid workspace or stage failure.
*/
void RunPipeline(std::filesystem::path const& aMedia, std::filesystem::path const& aRoot,
                 std::filesystem::path const& aExecutable,
                 std::optional<VoiceBackendOptions> const& aVoice=std::nullopt,
                 bool bGermanOnly=false) {
   namespace fs = std::filesystem;
   auto const aSource = fs::canonical(aMedia);
   if(!fs::is_regular_file(aSource)) throw std::runtime_error("Input must be a regular file");
   auto const aHome = fs::absolute(aExecutable).parent_path();
   auto const aConfig = aHome / "AIModels.xml";
   auto const aKnowledge = aHome / "knowledge";
   // The original input is read directly; only its content hash identifies
   // it persistently. Path, mtime and size must not invalidate an identical
   // media stream moved to a different directory.
   std::string const strSourceHash=videodubb::preparation::Fingerprint(aSource);
   json aSettings = {{"schemaVersion",2},{"source_sha256",strSourceHash},
      {"segment_seconds",30},{"media_preparation_revision",4},{"language","de"},{"threads",8},{"device","Vulkan1"},
      {"whisper_model","whisper-large-v3-turbo"},{"language_model","qwen3-4b-q4-k-m"}};
   if(aVoice) {
      auto const strConfirmed=adecc::voice::profiles::ConfirmedSpeaker(
         aVoice->aSpeakerCatalog,aVoice->strSpeakerId);
      auto const aProfile=adecc::voice::profiles::Path(
         aVoice->aSpeakerCatalog,strConfirmed);
      auto const aModels=adecc::voice::profiles::ResolveModelPair(aVoice->aModelsRoot);
      aSettings["synthesis_backend"]="qwentts.cpp";
      aSettings["voice_mode"]="embedding";
      aSettings["voice_prosody"]="relative-dynamics-v1";
      aSettings["speaker_id"]=strConfirmed;
      aSettings["voice_profile_sha256"]=videodubb::preparation::Fingerprint(aProfile);
      aSettings["voice_talker_sha256"]=videodubb::preparation::Fingerprint(aModels.aTalker);
      aSettings["voice_codec_sha256"]=videodubb::preparation::Fingerprint(aModels.aCodec);
      aSettings["voice_device"]=aVoice->strDevice;
   }
   fs::create_directories(aRoot);
   auto const aSettingsPath = aRoot / "pipeline.json";
   if(fs::exists(aSettingsPath)) {
      auto const aPrevious=videodubb::ReadRecord(aSettingsPath);
      if(aPrevious != aSettings && !(bGermanOnly && [&] {
         auto aPrior=aPrevious;
         for(auto const* szKey:{"synthesis_backend","voice_mode","voice_prosody","speaker_id",
            "voice_profile_sha256","voice_talker_sha256","voice_codec_sha256","voice_device"}) aPrior.erase(szKey);
         return aPrior==aSettings;
         }())) {
         // Migrate old path-based settings only when the existing preparation
         // explicitly confirms that its input had these exact bytes.
         bool bCompatible=false;
         if(aPrevious.value("schemaVersion",0)==1 &&
            aPrevious.value("media_preparation_revision",0)==4 &&
            fs::is_regular_file(aRoot/"00-preparation"/"manifest.json")) {
            auto const aPrepared=videodubb::preparation::Load(
               aRoot/"00-preparation"/"manifest.json");
            auto aPriorOptions=aPrevious;
            aPriorOptions.erase("schemaVersion");
            aPriorOptions.erase("source");
            aPriorOptions.erase("source_size");
            aPriorOptions.erase("source_write_time");
            auto aNewOptions=aSettings;
            aNewOptions.erase("schemaVersion");
            aNewOptions.erase("source_sha256");
            bCompatible=aPrepared.value("schemaVersion",0)==4 &&
               aPrepared.at("source_sha256").get<std::string>()==strSourceHash &&
               aPriorOptions==aNewOptions;
         }
         if(!bCompatible && aVoice) {
            auto aSourceOptions=aSettings;
            for(auto const* szKey:{"synthesis_backend","voice_mode","voice_prosody","speaker_id",
               "voice_profile_sha256","voice_talker_sha256","voice_codec_sha256","voice_device"}) aSourceOptions.erase(szKey);
            bCompatible=aPrevious==aSourceOptions && !fs::exists(aRoot/"09-synthesis");
            }
         if(!bCompatible)
            throw std::runtime_error("Workspace source hash or processing settings differ; use a new workspace");
         videodubb::preparation::PreserveInterrupted(aSettingsPath);
         videodubb::Publish(aSettingsPath,aSettings);
      }
   }
   else {
      if(!fs::is_empty(aRoot)) throw std::runtime_error("Workspace without pipeline.json must be empty");
      videodubb::Publish(aSettingsPath,aSettings);
      }
   // A previous untrimmed workspace is rejected by the revisioned pipeline
   // settings above; only the trimmed MP4 is consumed in these stages.
   auto const aPreparation=aRoot/"00-preparation";
   PrepareMedia(aSource,aPreparation);
   auto const aEffectiveSource=aPreparation/"02-trimmed.mp4";
   auto const aPreparedPCM=aPreparation/"03-pcm";
   auto const aPreparationManifest=videodubb::preparation::Load(aPreparation/"manifest.json");
   if(aPreparationManifest.at("schemaVersion")!=4 ||
      aPreparationManifest.at("complete")!=true ||
      aPreparationManifest.at("timeline")!="trimmed-mp4-direct-audio-v4" ||
      aPreparationManifest.at("trimmed_sha256").get<std::string>()!=videodubb::preparation::Fingerprint(aEffectiveSource))
      throw std::runtime_error("VideoDubb requires complete canonical trimmed MP4");
   auto const aPreparedManifest=videodubb::preparation::Load(aPreparedPCM/"manifest.json");
   if(aPreparedManifest.at("complete")!=true ||
      !aPreparedManifest.value("rebase_first_audio_frame",false) ||
      aPreparedManifest.at("source").get<std::string>()!=videodubb::preparation::Utf8(aEffectiveSource))
      throw std::runtime_error("VideoDubb requires PCM decoded from the trimmed MP4");
   if(videodubb::preparation::Load(aPreparedPCM/"segment-0.pcm.json")
         .at("start_sample").get<int64_t>()!=0)
      throw std::runtime_error("Trimmed PCM must begin at sample zero");
   auto const aPCM = aRoot / "01-pcm";
   auto const aActivity = aRoot / "02-activity";
   auto const aTranscript = aRoot / "03-transcript";
   auto const aAssembly = aRoot / "04-assembly";
   auto const aCorrection = aRoot / "05-correction";
   auto const aReconstruction = aRoot / "06-reconstruction";
   auto const aTranslation = aRoot / "07-translation";
   auto const aSpeech = aRoot / "08-speech-plan";
   fs::path aPreviousTranslation;
   bool bRebuilt=false;
   auto Stage = [&](fs::path const& aPath, auto&& aAction) {
      if(fs::exists(aPath)) {
         bool bReuse=false;
         if(!bRebuilt) try {
         auto const aManifest = videodubb::ReadRecord(aPath / "manifest.json");
         if(aManifest.at("schemaVersion") != 1 || aManifest.at("complete") != true)
            throw std::runtime_error("Incomplete stage; invalid: " + aPath.string());
         auto const uCount = [&]() -> std::size_t {
            if(aManifest.contains("segment_count"))
               return aManifest.at("segment_count").get<std::size_t>();
            if(aPath.filename() == "05-correction" && aManifest.contains("assembly"))
               return aManifest.at("assembly").at("segment_count").get<std::size_t>();
            throw std::runtime_error("Missing segment_count in stage manifest: " + aPath.string());
            }();
         if(aPath.filename()=="03-transcript" && aManifest.value("transcription_revision",0)!=3)
            throw std::runtime_error("Acoustic segmentation revision changed; regenerate transcription and downstream stages");
         if(aPath.filename()=="05-correction" && aManifest.value("correction_revision",0)!=3)
            throw std::runtime_error("German correction revision changed");
         if(aPath.filename() == "06-reconstruction" && (aManifest.value("reconstruction_revision",0) != 7 || aManifest.value("terminology_rules",json(nullptr))!=videodubb::aTerminologyRules))
            throw std::runtime_error("Reconstruction revision changed; regenerate stages 06 through 11 and speech-quality.json");
         if(aPath.filename() == "07-translation" && aManifest.value("quality_revision",0) != 20)
            throw std::runtime_error("Old translation quality revision; regenerate stages 07-12 and archive production and speech-quality.json");
         if(aPath.filename()=="10-synchronization" && aManifest.value("level_revision",0)!=4)
            throw std::runtime_error("Speech level revision changed; regenerate synchronization and downstream outputs");
         bool const bPCM = aPath.filename() == "01-pcm";
         for(std::size_t uId = 0; uId < uCount; ++uId) {
            auto const strName = "segment-" + std::to_string(uId);
            if(!fs::is_regular_file(aPath / (strName + (bPCM?".pcm.json":".json"))) ||
               (bPCM && !fs::is_regular_file(aPath / (strName+".pcm"))))
               throw std::runtime_error("Missing stage record; invalid: " + aPath.string());
            if(aPath.filename() == "09-synthesis") {
               auto const aRecord = videodubb::ReadRecord(aPath / (strName+".json"));
               if(aRecord.at("status") == "review" && (!aRecord.contains("file") ||
                  !fs::is_regular_file(aPath / (strName+".wav")) || fs::file_size(aPath / (strName+".wav")) <= 44))
                  throw std::runtime_error("Missing or empty synthesized WAV: "+strName);
               }
            }
         if(aManifest.contains("file") && !fs::is_regular_file(aPath / aManifest.at("file").get<std::string>()))
            throw std::runtime_error("Missing stage output: " + aPath.string());

         bReuse=aPath.filename()!="07-translation" || aManifest.value("coverage_complete",false);
         }
         catch(std::exception const& aError) {
            std::cerr << "Stage validation: " << aError.what() << '\n';
            }
         if(bReuse) {
            std::cerr << "Reuse " << aPath.filename().string() << '\n';
            return;
            }
         auto const aArchive=Archive(aPath);
         if(aPath.filename()=="07-translation" && !bRebuilt) aPreviousTranslation=aArchive;
         }
      // Invalidate downstream outputs before starting work, including when
      // this process is interrupted again before reaching the next stage.
      bool bLater=false;
      for(auto const* szStage:{"01-pcm","02-activity","03-transcript","04-assembly","05-correction",
          "06-reconstruction","07-translation","08-speech-plan","09-synthesis","10-synchronization",
          "11-video","12-subtitles"}) {
         if(bLater && fs::exists(aRoot/szStage)) Archive(aRoot/szStage);
         if(aPath.filename()==szStage) bLater=true;
         }
      for(auto const* szFile:{"speech-quality.json","production","production.partial"})
         if(fs::exists(aRoot/szFile)) Archive(aRoot/szFile);
      bRebuilt=true;
      std::cerr << "Start " << aPath.filename().string() << '\n';
      aAction();
      };
   adecc::ai::Resources().Configure(aRoot / "resources.csv");
   Stage(aPCM,[&] {
      // The exact decoded PCM of the canonical trimmed MP4 is the single
      // source for activity, ASR, reconstruction, translation and speech.
      fs::copy(aPreparedPCM,aPCM,fs::copy_options::recursive);
      });
   // A previous PCM stage can only be reused if it belongs to this exact
   // trimmed video and uses its normalized sample-zero timeline.
   auto const aPCMManifest=videodubb::preparation::Load(aPCM/"manifest.json");
   if(aPCMManifest.at("source").get<std::string>()!=videodubb::preparation::Utf8(aEffectiveSource) ||
      !aPCMManifest.value("rebase_first_audio_frame",false) ||
      videodubb::preparation::Load(aPCM/"segment-0.pcm.json")
         .at("start_sample").get<int64_t>()!=0)
      throw std::runtime_error("Downstream PCM does not match canonical trimmed video");
   Stage(aActivity,[&] { videodubb::AnalyzeAudio(aPCM,aActivity); });
   videodubb::AnalyzeProsody(aPCM,aRoot/"source-prosody");
   auto const aVisual=aRoot/"visual-anchors.json";
   auto const aVisualKey=videodubb::preparation::Fingerprint(aEffectiveSource);
   auto const aVisualIdentity=aRoot/"visual-anchors-source.json";
   auto const aVisualSettings=videodubb::ReadRecord(aHome/"production-profile.json").at("visual_analysis");
   if(!fs::exists(aVisual) || !fs::exists(aVisualIdentity) ||
      videodubb::ReadRecord(aVisualIdentity).value("sha256",std::string{})!=aVisualKey ||
      videodubb::ReadRecord(aVisualIdentity).value("revision",0)!=5 ||
      videodubb::ReadRecord(aVisualIdentity).value("settings",json(nullptr))!=aVisualSettings) {
      videodubb::AnalyzeVisualAnchors(aEffectiveSource,aVisual,aVisualSettings);
      videodubb::Publish(aVisualIdentity,{{"sha256",aVisualKey},{"revision",5},{"settings",aVisualSettings}});
      }
   videodubb::AnalyzeShots(aVisual,aHome/"production-profile.json",aRoot/"shot-analysis.json");
   Stage(aTranscript,[&] {
      auto const aModel = videodubb::ResolveModel("whisper-large-v3-turbo",aConfig);
      videodubb::Transcribe(aPCM,aTranscript,aModel,"de",8,videodubb::ResolveDevice("Vulkan1"),"Vulkan1");
      });
   Stage(aAssembly,[&] { videodubb::Assemble(aTranscript,aAssembly,aKnowledge); });
   Stage(aCorrection,[&] {
      auto const aModel = videodubb::ResolveModel("qwen3-4b-q4-k-m",aConfig,"GGUF");
      videodubb::correction::Correct(aAssembly,aCorrection,aModel,"Vulkan1");
      });
   Stage(aReconstruction,[&] { videodubb::Reconstruct(aCorrection,aReconstruction); });
   videodubb::AnalyzeSentenceProsody(aReconstruction,aRoot/"source-prosody",
                                     aRoot/"sentence-prosody.json");
   {
      auto const aVisualReport=videodubb::ReadRecord(aVisual);
      auto const aOrigin=aPCMManifest.value("audio_origin_sample",json(nullptr));
      json aFrames=json::array();
      if(aOrigin.is_number_integer()) {
         auto const iOrigin=aOrigin.get<int64_t>();
         for(auto const& aFrame:aVisualReport.at("frames")) {
            auto aObservation=aFrame;
            aObservation["audio_sample"]=av_rescale_q(aFrame.at("pts_us").get<int64_t>(),
               AVRational{1,1000000},AVRational{1,16000})-iOrigin;
            aFrames.push_back(std::move(aObservation));
            }
         }
      videodubb::Publish(aRoot/"audiovisual-timeline.json",
         {{"schemaVersion",1},{"complete",true},{"sample_rate",16000},
          {"audio_origin_sample",aOrigin},{"mapping_available",aOrigin.is_number_integer()},
          {"frames",aFrames},{"semantic_alignment_qualified",false}});
      }
   if(bGermanOnly) {
      std::cerr << "German reference: " << aReconstruction.string() << '\n';
      return;
      }
   Stage(aTranslation,[&] {
      auto const aModel = videodubb::ResolveModel("qwen3-4b-q4-k-m",aConfig,"GGUF");
      videodubb::correction::Translate(aReconstruction,aTranslation,aModel,"Vulkan1",aPreviousTranslation);
      });
   auto const aTranslationCoverage=videodubb::ReadRecord(aTranslation / "manifest.json");
   if(!aTranslationCoverage.value("coverage_complete",false))
      throw std::runtime_error("Unresolved translation coverage; synthesis blocked. See 07-translation/global-review.json");
   Stage(aSpeech,[&] { videodubb::PlanSpeech(aTranslation,aSpeech); });
   Stage(aRoot / "09-synthesis",[&] {
      if(aVoice) {
         videodubb::SpeakQwen(aTranslation,aRoot/"09-synthesis",
            aVoice->aModelsRoot,aVoice->aSpeakerCatalog,
            aVoice->strSpeakerId,aVoice->strDevice,aRoot/"source-prosody");
      }
      else {
         videodubb::Speak(aTranslation,aRoot/"09-synthesis");
      }
   });
   auto const aReport = aRoot / "speech-quality.json";
   if(bRebuilt && fs::exists(aReport)) Archive(aReport);
   if(!fs::exists(aReport)) videodubb::media::Diagnose(aTranslation,aRoot / "09-synthesis",aReport);
   Stage(aRoot / "10-synchronization",[&] { videodubb::media::Synchronize(aRoot / "09-synthesis",aRoot / "10-synchronization",aRoot/"audiovisual-timeline.json"); });
   auto const aAcousticReport=aRoot/"acoustic-quality.json";
   if(fs::exists(aAcousticReport)) Archive(aAcousticReport);
   videodubb::media::DiagnoseAcoustic(aRoot/"09-synthesis",aRoot/"10-synchronization",aAcousticReport);
   std::cerr << "Acoustic issues: " << videodubb::ReadRecord(aAcousticReport).at("issues").size() << '\n';
   auto const aCoverage = videodubb::ReadRecord(aTranslation / "manifest.json");
   if(!aCoverage.value("coverage_complete",false))
      std::cerr << "WARNING: unresolved translation coverage; video is not quality qualified\n";
   Stage(aRoot / "11-video",[&] { videodubb::media::Mux(aEffectiveSource,aRoot / "10-synchronization",aRoot / "11-video"); });
   Stage(aRoot / "12-subtitles",[&] { videodubb::ExportSubtitles(aTranslation,aRoot / "10-synchronization",aRoot / "12-subtitles"); });
   if(bRebuilt && fs::exists(aRoot/"production")) Archive(aRoot/"production");
   if(fs::exists(aRoot/"production.partial")) Archive(aRoot/"production.partial");
   videodubb::PublishProduction(aRoot);
   std::cerr << "Production: " << (aRoot / "production").string() << '\n';
   std::cerr << "Pipeline complete\n";
   }

/** \brief Analyze the MP4 reference recordings assigned to a speaker.
\details Keeps original media unchanged and caches observations by media fingerprint.
\param aCatalog Shared reference catalog.
\param aProfile Speaker directory containing references.
\throw std::exception On invalid catalog or failed media analysis.
*/
void AnalyzeReferenceProfile(std::filesystem::path const& aCatalog,
                             std::filesystem::path const& aProfile, std::filesystem::path const& aConfig) {
   namespace fs=std::filesystem;
   namespace prep=videodubb::preparation;
   auto const aDefinition=prep::Load(aCatalog);
   if(aDefinition.at("schemaVersion")!=1 || aDefinition.at("recording_format")!="mp4")
      throw std::runtime_error("Unsupported reference catalog");
   auto const aReferences=aProfile/"references";
   if(!fs::is_directory(aReferences)) throw std::runtime_error("Missing speaker references directory");
   auto const aAnalysis=aProfile/"analysis";
   fs::create_directories(aAnalysis);
   auto const aWhisper=videodubb::ResolveModel("whisper-large-v3-turbo",aConfig);
   auto const strWhisperHash=prep::Fingerprint(aWhisper);
   json aResults=json::array();
   bool bComplete=true;
   for(auto const& aExample:aDefinition.at("examples")) {
      for(auto const& aFile:aExample.at("files")) {
         auto const strName=aFile.get<std::string>();
         auto const aName=fs::path(strName);
         if(aName.has_parent_path() || aName.extension()!=".mp4" || aName.filename()!=aName)
            throw std::runtime_error("Invalid reference filename");
         auto const aMedia=aReferences/aName;
         json aEntry={{"example_id",aExample.at("id")},{"file",strName},
            {"purpose",aExample.at("purpose")},{"language",aExample.at("language")}};
         if(!fs::is_regular_file(aMedia)) {
            aEntry["status"]="missing";
            bComplete=false;
            }
         else {
            try {
               auto const strHash=prep::Fingerprint(aMedia);
               auto const aWork=aAnalysis/aName.stem()/strHash;
               fs::create_directories(aWork);
               auto const aInfo=Inspect(aMedia);
               int iAudio=-1;
               bool bVideo=false;
               for(auto const& aStream:aInfo.at("streams")) {
                  if(aStream.at("type")=="audio" && iAudio<0) iAudio=aStream.at("index").get<int>();
                  if(aStream.at("type")=="video") bVideo=true;
                  }
               if(iAudio<0 || !bVideo) throw std::runtime_error("Reference requires audio and video");
               ExtractReusable(aMedia,aWork/"pcm",iAudio,30);
               videodubb::AnalyzeProsody(aWork/"pcm",aWork/"prosody");
               if(!fs::exists(aWork/"visual-r5.json"))
                  videodubb::AnalyzeVisualAnchors(aMedia,aWork/"visual-r5.json");
               aEntry["sha256"]=strHash;
               aEntry["media"]=aInfo;
               aEntry["acoustic"]=videodubb::ReadRecord(aWork/"prosody"/"manifest.json");
               aEntry["expected_text"]=aExample.at("text");
               aEntry["text_verified"]=false;
               if(aExample.at("text").is_string()) {
                  auto const aTranscript=aWork/("transcript-r3-"+strWhisperHash);
                  if(!fs::exists(aTranscript/"manifest.json")) {
                     if(fs::exists(aTranscript)) fs::remove_all(aTranscript);
                     videodubb::Transcribe(aWork/"pcm",aTranscript,aWhisper,
                        aExample.at("language").get<std::string>(),8,videodubb::ResolveDevice("Vulkan1"),"Vulkan1");
                     }
                  auto const aManifest=videodubb::ReadRecord(aTranscript/"manifest.json");
                  std::string strActual;
                  for(std::size_t u=0;u<aManifest.at("segment_count").get<std::size_t>();++u) {
                     auto const aSegment=videodubb::ReadRecord(aTranscript/("segment-"+std::to_string(u)+".json"));
                     for(auto const& aSpan:aSegment.at("spans")) {
                        strActual+=' ';
                        strActual+=aSpan.at("text").get<std::string>();
                        }
                     }
                  aEntry["text_comparison"]=videodubb::CompareReference(aExample.at("text").get<std::string>(),strActual);
                  aEntry["text_verified"]=aEntry["text_comparison"].at("exact_normalized_match");
                  }
               aEntry["status"]="analyzed";
               }
            catch(std::exception const& aError) {
               aEntry["status"]="failed";
               aEntry["error"]=aError.what();
               bComplete=false;
               }
            }
         aResults.push_back(aEntry);
         std::cerr << strName << ": " << aEntry.at("status").get<std::string>() << '\n';
         }
      }
   prep::Publish(aAnalysis/"reference-report.json",{{"schemaVersion",1},
      {"complete",bComplete},{"catalog_sha256",prep::Fingerprint(aCatalog)},
      {"speaker_identity_verified",false},{"voice_profile_enrolled",false},{"recordings",aResults}});
   if(!bComplete) throw std::runtime_error("Reference set incomplete; see reference-report.json");
   }

/** \brief Build an experimental multi-reference embedding candidate.
\details Uses first German takes for fitting and second takes for held-out cosine evaluation.
\param aProfile Speaker reference directory.
\param aModelsRoot Managed Qwen model root.
\throw std::exception On invalid or insufficient references.
*/
void OptimizeReferenceProfile(std::filesystem::path const& aProfile,
                              std::filesystem::path const& aModelsRoot) {
   namespace prep=videodubb::preparation;
   auto const aReport=prep::Load(aProfile/"analysis"/"reference-report.json");
   auto const aModels=adecc::voice::profiles::ResolveModelPair(aModelsRoot);
   adecc::voice::VoiceSession aSession(prep::Utf8(aModels.aTalker),prep::Utf8(aModels.aCodec),"Vulkan1");
   std::vector<std::vector<float>> vecFit,vecTest;
   json aFit=json::array(),aTest=json::array();
   for(auto const& aEntry:aReport.at("recordings")) {
      if(aEntry.value("status",std::string{})!="analyzed" ||
         aEntry.value("purpose",std::string{})!="profile_candidate" ||
         aEntry.value("language",std::string{})!="de" ||
         !aEntry.contains("text_comparison") ||
         aEntry.at("text_comparison").at("wer").get<double>()>0.15) continue;
      auto const strName=aEntry.at("file").get<std::string>();
      auto const aName=std::filesystem::path(strName);
      auto const strHash=aEntry.at("sha256").get<std::string>();
      if(prep::Fingerprint(aProfile/"references"/aName)!=strHash) throw std::runtime_error("Reference changed");
      auto const aPCM=aProfile/"analysis"/aName.stem()/strHash/"pcm";
      auto const aManifest=prep::Load(aPCM/"manifest.json");
      std::vector<float> vecPCM;
      for(std::size_t u=0;u<aManifest.at("segment_count").get<std::size_t>();++u) {
         auto const aSegment=videodubb::ReadSegment(aPCM,u);
         if(vecPCM.size()+aSegment.vecSamples.size()>16000u*120u)
            throw std::runtime_error("Reference exceeds 120 seconds");
         vecPCM.insert(vecPCM.end(),aSegment.vecSamples.begin(),aSegment.vecSamples.end());
         }
      if(vecPCM.empty()) continue;
      AVChannelLayout aMono=AV_CHANNEL_LAYOUT_MONO;
      SwrContext* pRaw=nullptr;
      int const iAlloc=swr_alloc_set_opts2(&pRaw,&aMono,AV_SAMPLE_FMT_FLT,24000,
         &aMono,AV_SAMPLE_FMT_FLT,16000,0,nullptr);
      std::unique_ptr<SwrContext,ResamplerDeleter> upSwr(pRaw);
      Check(iAlloc,"Allocate reference resampler");
      Check(swr_init(upSwr.get()),"Initialize reference resampler");
      int const iCapacity=swr_get_out_samples(upSwr.get(),static_cast<int>(vecPCM.size()));
      if(iCapacity<=0) throw std::runtime_error("Invalid reference resampling capacity");
      std::vector<float> vecAudio(iCapacity);
      auto const* pInput=reinterpret_cast<uint8_t const*>(vecPCM.data());
      auto* pOutput=reinterpret_cast<uint8_t*>(vecAudio.data());
      int const iProduced=swr_convert(upSwr.get(),&pOutput,iCapacity,&pInput,static_cast<int>(vecPCM.size()));
      Check(iProduced,"Resample reference");
      vecAudio.resize(iProduced);
      auto aReference=aSession.Extract(vecAudio);
      if(strName.ends_with("-take-01.mp4")) {
         vecFit.push_back(std::move(aReference.vecEmbedding)); aFit.push_back(strName);
         }
      else if(strName.ends_with("-take-02.mp4")) {
         vecTest.push_back(std::move(aReference.vecEmbedding)); aTest.push_back(strName);
         }
      }
   auto aCandidate=videodubb::CombineReferenceEmbeddings(vecFit);
   auto const vecMean=aCandidate.at("embedding").get<std::vector<float>>();
   json aScores=json::array();
   for(std::size_t u=0;u<vecTest.size();++u) {
      auto const& vec=vecTest[u];
      if(vec.size()!=vecMean.size()) throw std::runtime_error("Evaluation dimension mismatch");
      double const flNorm=std::sqrt(std::inner_product(vec.begin(),vec.end(),vec.begin(),0.0));
      if(!std::isfinite(flNorm)||flNorm<=0) throw std::runtime_error("Invalid evaluation embedding");
      aScores.push_back({{"file",aTest[u]},{"cosine",std::inner_product(vec.begin(),vec.end(),vecMean.begin(),0.0)/flNorm}});
      }
   aCandidate["fit_files"]=aFit;
   aCandidate["held_out_scores"]=aScores;
   aCandidate["talker_sha256"]=prep::Fingerprint(aModels.aTalker);
   aCandidate["codec_sha256"]=prep::Fingerprint(aModels.aCodec);
   aCandidate["native_abi"]=std::string(qt_version());
   aCandidate["reference_report_sha256"]=prep::Fingerprint(aProfile/"analysis"/"reference-report.json");
   aCandidate["schemaVersion"]=1;
   prep::Publish(aProfile/"analysis"/"embedding-candidate.json",aCandidate);
   }

}

int wmain(int iArgc, wchar_t* aArgv[]) {
   try {
      ggml_log_set(videodubb::NativeLog, nullptr);
      whisper_log_set(videodubb::NativeLog, nullptr);
      llama_log_set(videodubb::NativeLog, nullptr);
      av_log_set_level(AV_LOG_WARNING);
      videodubb::LoadTerminologyRules(std::filesystem::absolute(std::filesystem::path(aArgv[0])).parent_path()/"terminology-rules.json");

      if(iArgc==4 && std::wstring_view(aArgv[1])==L"optimize-reference-profile") {
         OptimizeReferenceProfile(aArgv[2],aArgv[3]);
         return 0;
         }

      if(iArgc==3 && std::wstring_view(aArgv[1])==L"analyze-reference-profile") {
         auto const aCatalog=std::filesystem::absolute(std::filesystem::path(aArgv[0])).parent_path() / "reference-catalog.json";
         AnalyzeReferenceProfile(aCatalog,aArgv[2],aCatalog.parent_path()/"AIModels.xml");
         return 0;
         }

      if(iArgc==4 && std::wstring_view(aArgv[1])==L"analyze-reference-profile") {
         AnalyzeReferenceProfile(aArgv[2],aArgv[3],std::filesystem::absolute(std::filesystem::path(aArgv[0])).parent_path()/"AIModels.xml");
         return 0;
         }

      if(iArgc==3 && std::wstring_view(aArgv[1])==L"diagnose-acoustic") {
         auto const aRoot=std::filesystem::path(aArgv[2]);
         auto const aReport=aRoot/"acoustic-quality.json";
         if(std::filesystem::exists(aReport)) Archive(aReport);
         videodubb::media::DiagnoseAcoustic(aRoot/"09-synthesis",aRoot/"10-synchronization",aReport);
         return 0;
         }
      if(iArgc==4 && std::wstring_view(aArgv[1])==L"prepare") {
         PrepareMedia(aArgv[2],aArgv[3]);
         return 0;
      }
      if(iArgc==4 && std::wstring_view(aArgv[1])==L"import") {
         videodubb::preparation::Import(aArgv[2],aArgv[3]);
         return 0;
      }
      if(iArgc==4 && std::wstring_view(aArgv[1])==L"analyze-speakers") {
         adecc::ai::speaker_analysis::AnalyzeTo(aArgv[2],aArgv[3]);
         return 0;
      }
      if(iArgc==4 && std::wstring_view(aArgv[1])==L"wav") {
         videodubb::preparation::ExportWave(aArgv[2],aArgv[3]);
         return 0;
      }
      if(iArgc==5 && std::wstring_view(aArgv[1])==L"trim") {
         videodubb::preparation::TrimRemux(aArgv[2],aArgv[3],aArgv[4]);
         return 0;
      }
      if(iArgc==4 && std::wstring_view(aArgv[1])==L"trim-plan") {
         videodubb::preparation::PlanTrim(aArgv[2],aArgv[3]);
         return 0;
      }
      if((iArgc==7 || iArgc==8) && std::wstring_view(aArgv[1])==L"run-voice") {
         auto const strIdPath=std::filesystem::path(aArgv[6]).string();
         std::string strDevice="Vulkan1";
         if(iArgc==8) {
            std::wstring_view const svDevice(aArgv[7]);
            strDevice.assign(svDevice.begin(),svDevice.end());
         }
         RunPipeline(aArgv[2],aArgv[3],aArgv[0],VoiceBackendOptions{
            aArgv[4],aArgv[5],strIdPath,strDevice});
         return 0;
      }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"run-german") {
         RunPipeline(aArgv[2],aArgv[3],aArgv[0],std::nullopt,true);
         return 0;
      }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"run") {
         RunPipeline(aArgv[2],aArgv[3],aArgv[0]);
         return 0;
         }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"analyze-prosody") {
         videodubb::AnalyzeProsody(aArgv[2],aArgv[3]);
         return 0;
         }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"analyze-audio") {
         videodubb::AnalyzeAudio(aArgv[2],aArgv[3]);
         return 0;
         }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"recover-translation") {
         videodubb::correction::RecoverTranslation(aArgv[2],aArgv[3]);
         return 0;
         }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"speak") {
         videodubb::Speak(aArgv[2],aArgv[3]);
         return 0;
         }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"plan-speech") {
         videodubb::PlanSpeech(aArgv[2],aArgv[3]);
         return 0;
         }
      if(iArgc == 4 && std::wstring_view(aArgv[1]) == L"reconstruct") {
         videodubb::Reconstruct(aArgv[2],aArgv[3]);
         return 0;
         }
      if((iArgc == 6 || iArgc == 7) && std::wstring_view(aArgv[1]) == L"translate") {
         auto const aConfig = iArgc == 7 ? std::filesystem::path(aArgv[6]) :
            std::filesystem::absolute(std::filesystem::path(aArgv[0])).parent_path() / "AIModels.xml";
         auto const aModel = videodubb::ResolveModel(aArgv[4],aConfig,"GGUF");
         std::wstring_view const svDevice(aArgv[5]);
         videodubb::correction::Translate(aArgv[2],aArgv[3],aModel,std::string(svDevice.begin(),svDevice.end()));
         return 0;
         }
      if((iArgc == 6 || iArgc == 7) && std::wstring_view(aArgv[1]) == L"correct") {
         auto const aConfig = iArgc == 7 ? std::filesystem::path(aArgv[6]) :
            std::filesystem::absolute(std::filesystem::path(aArgv[0])).parent_path() / "AIModels.xml";
         auto const aModel = videodubb::ResolveModel(aArgv[4], aConfig, "GGUF");
         std::wstring_view const svDevice(aArgv[5]);
         videodubb::correction::Correct(aArgv[2], aArgv[3], aModel, std::string(svDevice.begin(), svDevice.end()));
         return 0;
         }
      if(iArgc == 5 && std::wstring_view(aArgv[1]) == L"assemble") {
         videodubb::Assemble(aArgv[2], aArgv[3], aArgv[4]);
         return 0;
         }
      if(iArgc == 7 && std::wstring_view(aArgv[1]) == L"knowledge") {
         auto const aQuery = std::filesystem::path(aArgv[2]).u8string();
         auto const aDomain = std::filesystem::path(aArgv[3]).u8string();
         auto const aRoot = std::filesystem::path(aArgv[6]);
         auto const aShared = adecc::knowledge::Load(aRoot / "technical-seed.json");
         auto const aInitial = adecc::knowledge::Load(aRoot / "initial-terminology.json");
         std::string const strDomain(aDomain.begin(), aDomain.end());
         std::cout << adecc::knowledge::Select(aShared, aInitial,
            std::string(aQuery.begin(), aQuery.end()), strDomain == "*" ? "" : strDomain,
            ParseNumber(aArgv[4], 1, 1000), ParseNumber(aArgv[5], 2, 1000000)).dump() << '\n';
         return 0;
         }
      if(iArgc == 2 && std::wstring_view(aArgv[1]) == L"devices") {
         videodubb::ListDevices();
         return 0;
         }
      if((iArgc == 8 || iArgc == 9) && std::wstring_view(aArgv[1]) == L"transcribe") {
         std::wstring_view const svLanguage(aArgv[5]);
         std::string const strLanguage(svLanguage.begin(), svLanguage.end());
         std::wstring_view const svBackend(aArgv[7]);
         std::string const strDevice(svBackend.begin(), svBackend.end());
         auto const aConfig = iArgc == 9 ? std::filesystem::path(aArgv[8]) :
            std::filesystem::absolute(std::filesystem::path(aArgv[0])).parent_path() / "AIModels.xml";
         auto const aModel = videodubb::ResolveModel(aArgv[4], aConfig);
         int const iDevice = videodubb::ResolveDevice(strDevice);
         videodubb::Transcribe(aArgv[2], aArgv[3], aModel, strLanguage, ParseNumber(aArgv[6], 1, 256), iDevice, strDevice);
         return 0;
         }
      if(iArgc == 6 && std::wstring_view(aArgv[1]) == L"extract") {
         ExtractReusable(aArgv[2], aArgv[3], ParseNumber(aArgv[4], 0, 100000), static_cast<unsigned>(ParseNumber(aArgv[5], 1, 300)));
         return 0;
         }
      if(iArgc != 3 || std::wstring_view(aArgv[1]) != L"inspect") {
         std::cerr << "Usage: VideoDubb run <local-media-file> <workspace-directory>\n       VideoDubb run-voice <local-media-file> <workspace-directory> <AIModelsRoot> <SpeakerCatalogRoot> <SpeakerId> [Vulkan1|CPU]\n       VideoDubb prepare <media-file> <preparation-workspace>\n       VideoDubb import <media-file> <destination-file>\n       VideoDubb wav <pcm-directory> <output.wav>\n       VideoDubb analyze-speakers <pcm-directory> <analysis.json>\n       VideoDubb trim-plan <pcm-directory> <plan.json>\n       VideoDubb trim <media-file> <plan.json> <output.mp4>\n       VideoDubb inspect <local-media-file>\n       VideoDubb extract <local-media-file> <new-output-directory> <audio-stream-index> <segment-seconds>\n       VideoDubb transcribe <pcm-directory> <new-output-directory> <model-id|model-file> <language|auto> <threads> <cpu|device-name> [AIModels.xml]\n       VideoDubb devices\n       VideoDubb analyze-audio <pcm-directory> <new-output-directory>\n       VideoDubb analyze-prosody <pcm-directory> <prosody-directory>\n       VideoDubb reconstruct <correction-directory> <new-output-directory>\n       VideoDubb recover-translation <translation-directory> <new-output-directory>\n       VideoDubb speak <translation-directory> <new-output-directory>\n       VideoDubb plan-speech <translation-directory> <new-output-directory>\n       VideoDubb translate <reconstruction-directory> <new-output-directory> <model-id|file> <cpu|device-name> [AIModels.xml]\n       VideoDubb correct <assembly-directory> <new-output-directory> <model-id|file> <cpu|device-name> [AIModels.xml]\n       VideoDubb assemble <transcript-directory> <new-output-directory> <knowledge-directory>\n       VideoDubb knowledge <query> <domain|*> <max-records> <max-bytes> <knowledge-directory>\n";
         return 2;
         }
      std::cout << Inspect(aArgv[2]).dump(2) << '\n';
      return 0;
      }
   catch(std::exception const& aError) {
      std::cerr << aError.what() << '\n';
      return 1;
      }
   }
