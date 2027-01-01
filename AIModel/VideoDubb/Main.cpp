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
#include "Translation.h"
#include "SpeechPlan.h"
#include "SpeechOutput.h"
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
      {"rebase_first_audio_frame",bRebaseFirstAudioFrame}});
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

/** \brief Publish 16-kHz PCM cut to the actual video presentation interval.
\details Uses absolute source PCM timestamps and the video's aligned keyframe
origin. Only source samples intersecting the trimmed interval are retained.
Real source gaps are represented by zero samples; source lead-in is never
copied or interpreted as trimmed-video silence. Output is bounded in 30-second
segments and uses exactly the video presentation sample count.
\param aSourcePCM Temporary original PCM extraction.
\param aOutputPCM New trimmed PCM directory.
\param iOriginUs Actual aligned video cut start, in original microseconds.
\param iDurationUs Trimmed video presentation duration, in microseconds.
\throw std::exception On invalid source coordinates or I/O errors.
*/
void ClipTrimmedPCM(std::filesystem::path const& aSourcePCM,
                    std::filesystem::path const& aOutputPCM,
                    int64_t iOriginUs,int64_t iDurationUs) {
   namespace fs=std::filesystem;
   namespace prep=videodubb::preparation;
   auto const aManifest=prep::Load(aSourcePCM/"manifest.json");
   if(aManifest.at("complete")!=true || aManifest.at("sample_rate")!=16000 ||
      aManifest.at("channels")!=1 || aManifest.at("format")!="s16le")
      throw std::runtime_error("Invalid source PCM for trimmed media");
   if(iOriginUs<0 || iDurationUs<=0) throw std::runtime_error("Invalid video cut coordinates");
   int64_t const iOrigin=av_rescale_q(iOriginUs,AV_TIME_BASE_Q,AVRational{1,16000});
   int64_t const iDuration=av_rescale_q(iDurationUs,AV_TIME_BASE_Q,AVRational{1,16000});
   if(iDuration<=0 || iOrigin>std::numeric_limits<int64_t>::max()-iDuration)
      throw std::runtime_error("Invalid trimmed PCM interval");
   auto const iFinal=iOrigin+iDuration;
   SegmentWriter aWriter(aOutputPCM,30);
   std::array<int16_t,16384> arrSamples{};
   int64_t iPosition=iOrigin;
   std::size_t uCopied=0;
   auto AppendSilence=[&](int64_t iUntil) {
      std::fill(arrSamples.begin(),arrSamples.end(),int16_t{0});
      while(iPosition<iUntil) {
         auto const uCount=static_cast<std::size_t>(
            std::min<int64_t>(iUntil-iPosition,arrSamples.size()));
         aWriter.Append(std::span<int16_t const>(arrSamples.data(),uCount),iPosition-iOrigin);
         iPosition+=static_cast<int64_t>(uCount);
      }
   };
   auto const uSegments=aManifest.at("segment_count").get<std::size_t>();
   for(std::size_t u=0;u<uSegments && iPosition<iFinal;++u) {
      auto const strName="segment-"+std::to_string(u)+".pcm";
      auto const aRecord=prep::Load(aSourcePCM/(strName+".json"));
      auto const iStart=aRecord.at("start_sample").get<int64_t>();
      auto const iEnd=aRecord.at("end_sample").get<int64_t>();
      auto const aPath=aSourcePCM/strName;
      if(iEnd<=iStart || !fs::is_regular_file(aPath) ||
         fs::file_size(aPath)!=static_cast<uint64_t>(iEnd-iStart)*2)
         throw std::runtime_error("Invalid source PCM segment in trim");
      if(iEnd<=iOrigin) continue;
      if(iStart>=iFinal) break;
      auto const iCopyStart=std::max(iStart,iOrigin);
      auto const iCopyEnd=std::min(iEnd,iFinal);
      if(iCopyEnd<=iPosition) continue;
      if(iCopyStart<iPosition)
         throw std::runtime_error("Overlapping source PCM timestamps");
      AppendSilence(iCopyStart);
      std::ifstream aInput(aPath,std::ios::binary);
      aInput.seekg((iCopyStart-iStart)*2,std::ios::beg);
      if(!aInput) throw std::runtime_error("Cannot seek source PCM");
      while(iPosition<iCopyEnd) {
         auto const uCount=static_cast<std::size_t>(
            std::min<int64_t>(iCopyEnd-iPosition,arrSamples.size()));
         auto const iBytes=static_cast<std::streamsize>(uCount*sizeof(int16_t));
         aInput.read(reinterpret_cast<char*>(arrSamples.data()),iBytes);
         if(aInput.gcount()!=iBytes) throw std::runtime_error("Source PCM truncated during trim");
         aWriter.Append(std::span<int16_t const>(arrSamples.data(),uCount),iPosition-iOrigin);
         iPosition+=static_cast<int64_t>(uCount);
         uCopied+=uCount;
      }
   }
   if(!uCopied) throw std::runtime_error("No audio samples intersect the trimmed video");
   AppendSilence(iFinal);
   aWriter.Finish({{"schemaVersion",1},{"source",prep::Load(aSourcePCM/"manifest.json").at("source")},
      {"sample_rate",16000},{"channels",1},{"format","s16le"},
      {"time_base",{{"num",1},{"den",16000}}},{"segment_seconds",30},
      {"trim_revision",3},{"trim_origin_us",iOriginUs},
      {"presentation_samples",iDuration},{"source_pcm_manifest",aManifest}});
}

/** \brief Remove stale synchronized outputs, keeping forensic evidence.
\details Called only when the previous preparation revision is obsolete.
\param aWorkspace Preparation workspace.
\throw std::exception On a filesystem error.
*/
void ArchiveLegacyPreparedAudio(std::filesystem::path const& aWorkspace) {
   namespace fs=std::filesystem;
   for(auto const& aPath: {
       aWorkspace/"manifest.json",
       aWorkspace/"03-pcm",
       aWorkspace/"04-audio.wav",
       aWorkspace/"04-audio.wav.manifest.json",
       aWorkspace/"05-acoustic-analysis.json"}) {
      videodubb::preparation::PreserveInterrupted(aPath);
   }
}

/** \brief Prepare one canonical trimmed media timeline for all subsequent work.
\details Original audio is decoded into temporary PCM solely to establish trim
boundaries. On successful preparation it is removed: final PCM, WAV and acoustic
speaker observations are all derived from the remuxed, trimmed MP4. The
presentation origin is zero and WAV length equals the MP4 container duration.
A complete matching workspace is reused without repeating source analysis.
\param aSource Immutable original media input.
\param aWorkspace Dedicated preparation workspace.
\throw std::exception On invalid media, synchronization or artifact mismatch.
\warning The initial cut is an audio-activity estimate aligned to video keyframes.
*/
void PrepareMedia(std::filesystem::path const& aSource,std::filesystem::path const& aWorkspace) {
   namespace fs=std::filesystem;
   namespace prep=videodubb::preparation;
   if(!fs::is_regular_file(aSource)) throw std::runtime_error("Missing input media");
   if(fs::exists(aWorkspace/"00-source") || fs::exists(aWorkspace/"01-pcm") ||
      fs::exists(aWorkspace/"02-audio.wav") || fs::exists(aWorkspace/"04-trimmed.mp4"))
      throw std::runtime_error("Legacy untrimmed preparation workspace; use a new directory");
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
      if(aPrior.value("schemaVersion",0)!=3) {
         // Old manifests blessed WAVs padded by the removed original lead-in.
         // Keep both the valid trimmed MP4 and the old audio as evidence.
         ArchiveLegacyPreparedAudio(aWorkspace);
      }
      else {
         if(aPrior.at("complete")!=true ||
            aPrior.at("source_sha256")!=strSourceHash ||
            aPrior.at("trimmed_sha256")!=prep::Fingerprint(aTrimmed) ||
            aPrior.at("wav_sha256")!=prep::Fingerprint(aWAV) ||
            prep::Load(aPCM/"manifest.json").at("trim_revision")!=3 ||
            prep::Load(aAnalysis).at("complete")!=true)
            throw std::runtime_error("Synchronized workspace changed; existing results retained");
         auto const aEvidence=prep::Load(aAnalysis).at("source_segments");
         for(auto const& aSegment:aEvidence) {
            auto const aFile=aPCM/aSegment.at("file").get<std::string>();
            if(!fs::is_regular_file(aFile) ||
               prep::Fingerprint(aFile)!=aSegment.at("sha256").get<std::string>())
               throw std::runtime_error("Trimmed PCM evidence differs");
         }
         std::cerr << "Reuse verified sample-zero trimmed PCM/WAV and speaker analysis\n";
         return;
      }
   }

   if(!fs::exists(aPlan)) {
      auto const aOriginalInfo=Inspect(aSource);
      bool bAudio=false;
      for(auto const& aStream:aOriginalInfo.at("streams")) {
         if(aStream.at("type")!="audio") continue;
         ExtractReusable(aSource,aTrimInput,aStream.at("index").get<int>(),30);
         bAudio=true;
         break;
      }
      if(!bAudio) throw std::runtime_error("Original media has no audio stream");
      prep::PlanTrim(aTrimInput,aPlan);
   }
   prep::TrimRemux(aSource,aPlan,aTrimmed);

   auto const aTrimmedInfo=Inspect(aTrimmed);
   if(aTrimmedInfo.at("duration_us").is_null())
      throw std::runtime_error("Trimmed MP4 duration is missing");
   int64_t const iDurationUs=aTrimmedInfo.at("duration_us").get<int64_t>();
   if(iDurationUs<=0) throw std::runtime_error("Invalid trimmed MP4 duration");
   auto const aTrimRecord=prep::Load(fs::path(aTrimmed.string()+".manifest.json"));
   auto const iAlignedStartUs=aTrimRecord.at("aligned_start_us").get<int64_t>();
   int64_t const iSamples=av_rescale_q(iDurationUs,AV_TIME_BASE_Q,AVRational{1,16000});
   if(iSamples<=0) throw std::runtime_error("Trimmed media has empty audio timeline");
   auto const aPlanRecord=prep::Load(aPlan);
   int64_t const iFirstActivity=av_rescale_q(
      aPlanRecord.at("first_active_sample").get<int64_t>(),
      AVRational{1,16000},AV_TIME_BASE_Q);
   if(iFirstActivity<iAlignedStartUs || iFirstActivity-iAlignedStartUs>5000000)
      throw std::runtime_error("Video trim start does not precede first source activity by at most five seconds");

   bool bVideo=false,bAudio=false;
   for(auto const& aStream:aTrimmedInfo.at("streams")) {
      if(aStream.at("type")=="video") bVideo=true;
      if(aStream.at("type")=="audio") bAudio=true;
   }
   if(!bVideo || !bAudio) throw std::runtime_error("Trimmed video or audio stream missing");

   // Reuse the original decoding ONLY as a transient source for the clipped
   // subset. Do not decode/rebase the remuxed MP4 and accidentally preserve
   // its original absolute timestamps as hundreds of seconds of silence.
   bool bReusablePCM=false;
   if(fs::exists(aPCM)) {
      try {
         auto const aExisting=prep::Load(aPCM/"manifest.json");
         bReusablePCM=aExisting.at("complete")==true &&
            aExisting.value("trim_revision",0)==3 &&
            aExisting.at("trim_origin_us")==iAlignedStartUs &&
            aExisting.at("presentation_samples")==iSamples;
         if(bReusablePCM) {
            auto const uCount=aExisting.at("segment_count").get<std::size_t>();
            for(std::size_t u=0;u<uCount;++u) {
               auto const strName="segment-"+std::to_string(u)+".pcm";
               auto const aRecord=prep::Load(aPCM/(strName+".json"));
               if(!fs::is_regular_file(aPCM/strName) ||
                  fs::file_size(aPCM/strName)!=2*static_cast<uint64_t>(
                     aRecord.at("sample_count").get<int64_t>())) {
                  bReusablePCM=false;
                  break;
               }
            }
         }
      }
      catch(std::exception const&) { bReusablePCM=false; }
      if(!bReusablePCM) {
         prep::PreserveInterrupted(aPCM);
         prep::PreserveInterrupted(aWAV);
         prep::PreserveInterrupted(fs::path(aWAV.string()+".manifest.json"));
         prep::PreserveInterrupted(aAnalysis);
      }
   }
   if(!bReusablePCM) {
      if(!fs::exists(aTrimInput)) {
         auto const aOriginalInfo=Inspect(aSource);
         bool bOriginalAudio=false;
         for(auto const& aStream:aOriginalInfo.at("streams")) {
            if(aStream.at("type")!="audio") continue;
            ExtractReusable(aSource,aTrimInput,aStream.at("index").get<int>(),30);
            bOriginalAudio=true;
            break;
         }
         if(!bOriginalAudio) throw std::runtime_error("Source audio unavailable for trimming");
      }
      ClipTrimmedPCM(aTrimInput,aPCM,iAlignedStartUs,iDurationUs);
   }
   prep::ExportWave(aPCM,aWAV,iSamples);
   adecc::ai::speaker_analysis::AnalyzeTo(aPCM,aAnalysis);
   auto const aWAVManifest=prep::Load(fs::path(aWAV.string()+".manifest.json"));
   if(aWAVManifest.at("origin_sample")!=0 ||
      aWAVManifest.at("total_samples")!=iSamples ||
      fs::file_size(aWAV)!=44+static_cast<uint64_t>(iSamples)*2)
      throw std::runtime_error("WAV does not match the trimmed MP4 duration");

   prep::Publish(aComplete,{{"schemaVersion",3},{"complete",true},
      {"source_sha256",strSourceHash},{"trimmed_sha256",prep::Fingerprint(aTrimmed)},
      {"wav_sha256",prep::Fingerprint(aWAV)},
      {"video_duration_us",iDurationUs},{"wav_samples",iSamples},
      {"wav_sample_rate",16000},{"origin_sample",0},
      {"trim_origin_us",iAlignedStartUs},
      {"timeline","keyframe-source-clip-sample-zero-v3"},
      {"speaker_analysis",prep::Load(aAnalysis)}});
   if(fs::exists(aTrimInput)) fs::remove_all(aTrimInput);
   std::cout << "Prepared verified sample-zero trimmed video and audio: "
             << aWorkspace.string() << '\n';
}

/** \brief Execute the available dubbing stages in a persistent workspace.
\details Completed stages are reused. Existing incomplete stages are never overwritten.
\param aMedia Original media file.
\param aRoot Workspace directory.
\param aExecutable Executable path for configuration and knowledge lookup.
\throw std::exception On invalid workspace or stage failure.
*/
void RunPipeline(std::filesystem::path const& aMedia, std::filesystem::path const& aRoot,
                 std::filesystem::path const& aExecutable) {
   namespace fs = std::filesystem;
   auto const aSource = fs::canonical(aMedia);
   if(!fs::is_regular_file(aSource)) throw std::runtime_error("Input must be a regular file");
   auto const aHome = fs::absolute(aExecutable).parent_path();
   auto const aConfig = aHome / "AIModels.xml";
   auto const aKnowledge = aHome / "knowledge";
   auto const aUtf8 = aSource.u8string();
   json const aSettings = {{"schemaVersion",1},{"source",std::string(aUtf8.begin(),aUtf8.end())},
      {"source_size",fs::file_size(aSource)},{"source_write_time",fs::last_write_time(aSource).time_since_epoch().count()},
      {"segment_seconds",30},{"media_preparation_revision",3},{"language","de"},{"threads",8},{"device","Vulkan1"},
      {"whisper_model","whisper-large-v3-turbo"},{"language_model","qwen3-4b-q4-k-m"}};
   fs::create_directories(aRoot);
   auto const aSettingsPath = aRoot / "pipeline.json";
   if(fs::exists(aSettingsPath)) {
      if(videodubb::ReadRecord(aSettingsPath) != aSettings)
         throw std::runtime_error("Workspace source or settings differ; use a new workspace");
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
   auto const aPCM = aRoot / "01-pcm";
   auto const aActivity = aRoot / "02-activity";
   auto const aTranscript = aRoot / "03-transcript";
   auto const aAssembly = aRoot / "04-assembly";
   auto const aCorrection = aRoot / "05-correction";
   auto const aReconstruction = aRoot / "06-reconstruction";
   auto const aTranslation = aRoot / "07-translation";
   auto const aSpeech = aRoot / "08-speech-plan";
   auto Archive = [](fs::path const& aPath) {
      auto aArchive=aPath;
      for(std::size_t u=1;;++u) {
         aArchive=aPath;
         aArchive += ".interrupted-"+std::to_string(u);
         if(!fs::exists(aArchive)) break;
         }
      fs::rename(aPath,aArchive);
      std::cerr << "Retained " << aArchive.string() << '\n';
      return aArchive;
      };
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
         if(aPath.filename() == "06-reconstruction" && aManifest.value("reconstruction_revision",0) != 2)
            throw std::runtime_error("Reconstruction revision changed; regenerate stages 06 through 11 and speech-quality.json");
         if(aPath.filename() == "07-translation" && aManifest.value("quality_revision",0) != 17)
            throw std::runtime_error("Old translation quality revision; regenerate stages 07-12 and archive production and speech-quality.json");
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
      auto const aPreparedPCM=aPreparation/"03-pcm";
      if(!fs::is_regular_file(aPreparedPCM/"manifest.json"))
         throw std::runtime_error("Prepared trimmed PCM not available");
      fs::copy(aPreparedPCM,aPCM,fs::copy_options::recursive);
      });
   Stage(aActivity,[&] { videodubb::AnalyzeAudio(aPCM,aActivity); });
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
   Stage(aTranslation,[&] {
      auto const aModel = videodubb::ResolveModel("qwen3-4b-q4-k-m",aConfig,"GGUF");
      videodubb::correction::Translate(aReconstruction,aTranslation,aModel,"Vulkan1",aPreviousTranslation);
      });
   auto const aTranslationCoverage=videodubb::ReadRecord(aTranslation / "manifest.json");
   if(!aTranslationCoverage.value("coverage_complete",false))
      throw std::runtime_error("Unresolved translation coverage; synthesis blocked. See 07-translation/global-review.json");
   Stage(aSpeech,[&] { videodubb::PlanSpeech(aTranslation,aSpeech); });
   Stage(aRoot / "09-synthesis",[&] { videodubb::Speak(aTranslation,aRoot / "09-synthesis"); });
   auto const aReport = aRoot / "speech-quality.json";
   if(bRebuilt && fs::exists(aReport)) Archive(aReport);
   if(!fs::exists(aReport)) videodubb::media::Diagnose(aTranslation,aRoot / "09-synthesis",aReport);
   Stage(aRoot / "10-synchronization",[&] { videodubb::media::Synchronize(aRoot / "09-synthesis",aRoot / "10-synchronization"); });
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

}

int wmain(int iArgc, wchar_t* aArgv[]) {
   try {
      ggml_log_set(videodubb::NativeLog, nullptr);
      whisper_log_set(videodubb::NativeLog, nullptr);
      llama_log_set(videodubb::NativeLog, nullptr);
      av_log_set_level(AV_LOG_WARNING);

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
         std::cerr << "Usage: VideoDubb run <local-media-file> <workspace-directory>\n       VideoDubb prepare <media-file> <preparation-workspace>\n       VideoDubb import <media-file> <destination-file>\n       VideoDubb wav <pcm-directory> <output.wav>\n       VideoDubb analyze-speakers <pcm-directory> <analysis.json>\n       VideoDubb trim-plan <pcm-directory> <plan.json>\n       VideoDubb trim <media-file> <plan.json> <output.mp4>\n       VideoDubb inspect <local-media-file>\n       VideoDubb extract <local-media-file> <new-output-directory> <audio-stream-index> <segment-seconds>\n       VideoDubb transcribe <pcm-directory> <new-output-directory> <model-id|model-file> <language|auto> <threads> <cpu|device-name> [AIModels.xml]\n       VideoDubb devices\n       VideoDubb analyze-audio <pcm-directory> <new-output-directory>\n       VideoDubb analyze-prosody <pcm-directory> <prosody-directory>\n       VideoDubb reconstruct <correction-directory> <new-output-directory>\n       VideoDubb recover-translation <translation-directory> <new-output-directory>\n       VideoDubb speak <translation-directory> <new-output-directory>\n       VideoDubb plan-speech <translation-directory> <new-output-directory>\n       VideoDubb translate <reconstruction-directory> <new-output-directory> <model-id|file> <cpu|device-name> [AIModels.xml]\n       VideoDubb correct <assembly-directory> <new-output-directory> <model-id|file> <cpu|device-name> [AIModels.xml]\n       VideoDubb assemble <transcript-directory> <new-output-directory> <knowledge-directory>\n       VideoDubb knowledge <query> <domain|*> <max-records> <max-bytes> <knowledge-directory>\n";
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
