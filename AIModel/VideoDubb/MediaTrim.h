#pragma once
#include "MediaPreparation.h"
#include <memory>
#include <vector>
#include <string>
#include <stdexcept>
#include <limits>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
}

namespace videodubb::preparation {
inline std::string Utf8(fs::path const& aPath) {
   auto const aText=aPath.u8string();
   return {aText.begin(),aText.end()};
}

inline void CheckFFmpeg(int iError,char const* szOperation) {
   if(iError>=0) return;
   char szMessage[AV_ERROR_MAX_STRING_SIZE]{};
   av_strerror(iError,szMessage,sizeof(szMessage));
   throw std::runtime_error(std::string(szOperation)+": "+szMessage);
}

struct InputCloser {
   void operator()(AVFormatContext* pInput) const {
      avformat_close_input(&pInput);
   }
};
struct PacketCloser {
   void operator()(AVPacket* pPacket) const {
      av_packet_free(&pPacket);
   }
};
struct OutputCloser {
   void operator()(AVFormatContext* pOutput) const {
      if(!pOutput) return;
      if(pOutput->pb) avio_closep(&pOutput->pb);
      avformat_free_context(pOutput);
   }
};

/** \brief Copy an MP4 interval without reencoding or changing its codec parameters.
\details Aligns the start to a real video keyframe within the acoustic context window.
If no suitable keyframe exists, fails without truncating speech or producing an
undecodable partial GOP. No stream-copy approximation is advertised as exact
frame-level video trimming. Copies the primary video and all audio tracks.
\param aSource Input local media file.
\param aPlan JSON trim plan from PlanTrim.
\param aOutput Exact destination MP4 filename.
\throw std::exception On unqualified keyframe alignment, unsupported media or I/O failure.
\warning Audio-driven trim plans cannot establish whether silent visual content is important.
*/
inline void TrimRemux(fs::path const& aSource,fs::path const& aPlan,fs::path const& aOutput) {
   auto const aRecord=Load(aPlan);
   if(aRecord.at("complete")!=true || aRecord.at("schemaVersion")!=1 ||
      aRecord.at("sample_rate")!=16000 ||
      aRecord.at("algorithm")!="pcm-rms-20ms-v1")
      throw std::runtime_error("Invalid trim plan");
   int64_t const iRequestedStart=aRecord.at("trim_start_us").get<int64_t>();
   int64_t const iEnd=aRecord.at("trim_end_us").get<int64_t>();
   int64_t const iFirstActivity=aRecord.at("first_active_sample").is_null()
      ? iRequestedStart : aRecord.at("first_active_sample").get<int64_t>()*1000000/16000;
   if(aRecord.at("first_active_sample").is_null())
      throw std::runtime_error("No acoustic activity; preserving untrimmed video is safer");
   if(iEnd<=iRequestedStart) throw std::runtime_error("Trim interval is empty");
   auto const strSourceHash=Fingerprint(aSource);
   json aKey={{"schemaVersion",1},{"complete",true},
      {"source_sha256",strSourceHash},{"plan",aRecord},
      {"container","mp4"},{"mode","keyframe-aligned-remux-v1"}};
   auto aManifest=aOutput;
   aManifest += ".manifest.json";
   if(fs::exists(aOutput) && fs::exists(aManifest)) {
      if(!fs::is_regular_file(aOutput) || !fs::is_regular_file(aManifest))
         throw std::runtime_error("Existing trim artifact invalid");
      auto aPrevious=Load(aManifest);
      if(!aPrevious.contains("output_sha256") ||
         aPrevious.at("output_sha256")!=Fingerprint(aOutput))
         throw std::runtime_error("Existing trim output has changed");
      aPrevious.erase("output_sha256");
      aPrevious.erase("aligned_start_us");
      if(aPrevious!=aKey) throw std::runtime_error("Trim input changed; existing output retained");
      return;
   }
   // Crash between output rename and manifest publication: preserve evidence.
   if(fs::exists(aOutput) != fs::exists(aManifest)) {
      PreserveInterrupted(aOutput);
      PreserveInterrupted(aManifest);
   }
   AVFormatContext* pRaw=nullptr;
   CheckFFmpeg(avformat_open_input(&pRaw,Utf8(aSource).c_str(),nullptr,nullptr),"Open trim input");
   std::unique_ptr<AVFormatContext,InputCloser> upInput(pRaw);
   CheckFFmpeg(avformat_find_stream_info(upInput.get(),nullptr),"Inspect streams");
   int iVideo=-1;
   std::vector<int> vecMapping(upInput->nb_streams,-1);
   for(unsigned u=0;u<upInput->nb_streams;++u) {
      auto const iType=upInput->streams[u]->codecpar->codec_type;
      if(iType==AVMEDIA_TYPE_VIDEO) {
         if(iVideo>=0) throw std::runtime_error("Multiple video streams require independent alignment");
         iVideo=static_cast<int>(u);
      }
   }
   if(iVideo<0) throw std::runtime_error("No video stream for trimming");
   auto const* pVideo=upInput->streams[iVideo];
   int64_t iAlignedStart=std::numeric_limits<int64_t>::max();
   std::unique_ptr<AVPacket,PacketCloser> upPacket(av_packet_alloc());
   if(!upPacket) throw std::bad_alloc();
   for(;;) {
      int const iResult=av_read_frame(upInput.get(),upPacket.get());
      if(iResult==AVERROR_EOF) break;
      CheckFFmpeg(iResult,"Read trim keyframes");
      if(upPacket->stream_index==iVideo && (upPacket->flags&AV_PKT_FLAG_KEY)!=0) {
         auto const iPts=upPacket->pts!=AV_NOPTS_VALUE?upPacket->pts:upPacket->dts;
         if(iPts!=AV_NOPTS_VALUE) {
            auto const iUs=av_rescale_q(iPts,pVideo->time_base,AV_TIME_BASE_Q);
            if(iUs>=iFirstActivity-5000000 && iUs<=iFirstActivity) {
               iAlignedStart=iUs;
               av_packet_unref(upPacket.get());
               break;
            }
         }
      }
      av_packet_unref(upPacket.get());
   }
   if(iAlignedStart==std::numeric_limits<int64_t>::max())
      throw std::runtime_error("No qualifying keyframe within five-second leading acoustic margin");
   if(iAlignedStart>=iEnd) throw std::runtime_error("Trim start follows end");
   auto aTemp=aOutput;
   aTemp += ".partial";
   PreserveInterrupted(aTemp);
   if(!aOutput.parent_path().empty()) fs::create_directories(aOutput.parent_path());
   AVFormatContext* pOutputRaw=nullptr;
   CheckFFmpeg(avformat_alloc_output_context2(&pOutputRaw,nullptr,"mp4",Utf8(aTemp).c_str()),"Allocate MP4");
   std::unique_ptr<AVFormatContext,OutputCloser> upOutput(pOutputRaw);
   for(unsigned u=0;u<upInput->nb_streams;++u) {
      auto const* pFrom=upInput->streams[u];
      auto const iType=pFrom->codecpar->codec_type;
      if(iType!=AVMEDIA_TYPE_VIDEO && iType!=AVMEDIA_TYPE_AUDIO) continue;
      auto* pTo=avformat_new_stream(upOutput.get(),nullptr);
      if(!pTo) throw std::runtime_error("Cannot allocate output stream");
      CheckFFmpeg(avcodec_parameters_copy(pTo->codecpar,pFrom->codecpar),"Copy codec parameters");
      pTo->codecpar->codec_tag=0;
      pTo->time_base=pFrom->time_base;
      pTo->disposition=pFrom->disposition;
      av_dict_copy(&pTo->metadata,pFrom->metadata,0);
      vecMapping[u]=pTo->index;
   }
   av_dict_copy(&upOutput->metadata,upInput->metadata,0);
   CheckFFmpeg(avio_open(&upOutput->pb,Utf8(aTemp).c_str(),AVIO_FLAG_WRITE),"Open MP4 destination");
   CheckFFmpeg(avformat_write_header(upOutput.get(),nullptr),"Write MP4 header");
   auto const iSeek=av_rescale_q(iAlignedStart,AV_TIME_BASE_Q,pVideo->time_base);
   CheckFFmpeg(av_seek_frame(upInput.get(),iVideo,iSeek,AVSEEK_FLAG_BACKWARD),"Seek aligned keyframe");
   bool bVideoStarted=false;
   uint64_t uPackets=0;
   for(;;) {
      int const iResult=av_read_frame(upInput.get(),upPacket.get());
      if(iResult==AVERROR_EOF) break;
      CheckFFmpeg(iResult,"Read trimmed media");
      auto const iStream=upPacket->stream_index;
      if(iStream<0 || static_cast<unsigned>(iStream)>=vecMapping.size() ||
         vecMapping[iStream]<0) {
         av_packet_unref(upPacket.get());
         continue;
      }
      auto const* pFrom=upInput->streams[iStream];
      auto const iTimestamp=upPacket->pts!=AV_NOPTS_VALUE?upPacket->pts:upPacket->dts;
      if(iTimestamp==AV_NOPTS_VALUE) {
         av_packet_unref(upPacket.get());
         continue;
      }
      auto const iPtsUs=av_rescale_q(iTimestamp,pFrom->time_base,AV_TIME_BASE_Q);
      if(iStream==iVideo && !bVideoStarted &&
         iPtsUs==iAlignedStart && (upPacket->flags&AV_PKT_FLAG_KEY))
         bVideoStarted=true;
      if(iPtsUs<iAlignedStart || iPtsUs>=iEnd || !bVideoStarted) {
         av_packet_unref(upPacket.get());
         continue;
      }
      int64_t const iOffset=av_rescale_q(iAlignedStart,AV_TIME_BASE_Q,pFrom->time_base);
      if(upPacket->pts!=AV_NOPTS_VALUE) upPacket->pts-=iOffset;
      if(upPacket->dts!=AV_NOPTS_VALUE) upPacket->dts-=iOffset;
      auto const iDestination=vecMapping[iStream];
      av_packet_rescale_ts(upPacket.get(),pFrom->time_base,upOutput->streams[iDestination]->time_base);
      upPacket->stream_index=iDestination;
      upPacket->pos=-1;
      CheckFFmpeg(av_interleaved_write_frame(upOutput.get(),upPacket.get()),"Mux trimmed packet");
      ++uPackets;
      av_packet_unref(upPacket.get());
   }
   if(!bVideoStarted || !uPackets) throw std::runtime_error("Trimmed video has no valid packets");
   CheckFFmpeg(av_write_trailer(upOutput.get()),"Finalize trimmed MP4");
   CheckFFmpeg(avio_closep(&upOutput->pb),"Close trimmed MP4");
   upOutput.reset();
   upInput.reset();
   if(fs::file_size(aTemp)==0) throw std::runtime_error("Trimmed MP4 is empty");
   fs::rename(aTemp,aOutput);
   aKey["aligned_start_us"]=iAlignedStart;
   aKey["output_sha256"]=Fingerprint(aOutput);
   Publish(aManifest,aKey);
}
} // namespace videodubb::preparation
