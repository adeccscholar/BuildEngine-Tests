#pragma once
#include "SpeechPlan.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavutil/opt.h>
}
#include <iomanip>
#include <locale>
#include <cmath>
#include <fstream>
#include <algorithm>

namespace videodubb::media {
inline void Check(int iResult, char const* szOperation) {
   if(iResult < 0) {
      char szError[AV_ERROR_MAX_STRING_SIZE]{};
      av_strerror(iResult,szError,sizeof(szError));
      throw std::runtime_error(std::string(szOperation)+": "+szError);
      }
   }
inline std::string Utf8(fs::path const& aPath) {
   auto const aText = aPath.u8string();
   return {aText.begin(),aText.end()};
   }
struct Input {
   AVFormatContext* p = nullptr;
   explicit Input(fs::path const& aPath) {
      Check(avformat_open_input(&p,Utf8(aPath).c_str(),nullptr,nullptr),"Open input");
      try { Check(avformat_find_stream_info(p,nullptr),"Read streams"); }
      catch(...) { avformat_close_input(&p); throw; }
      }
   ~Input() { avformat_close_input(&p); }
   Input(Input const&) = delete;
   };
struct Output {
   AVFormatContext* p = nullptr;
   explicit Output(fs::path const& aPath, char const* szFormat) {
      Check(avformat_alloc_output_context2(&p,nullptr,szFormat,Utf8(aPath).c_str()),"Allocate output");
      }
   ~Output() { if(p) { if(p->pb) avio_closep(&p->pb); avformat_free_context(p); } }
   void Open(fs::path const& aPath) {
      Check(avio_open(&p->pb,Utf8(aPath).c_str(),AVIO_FLAG_WRITE),"Open output");
      Check(avformat_write_header(p,nullptr),"Write header");
      }
   void Finish() { Check(av_write_trailer(p),"Write trailer"); Check(avio_closep(&p->pb),"Close output"); }
   Output(Output const&) = delete;
   };
struct Codec {
   AVCodecContext* p;
   explicit Codec(AVCodec const* pCodec):p(avcodec_alloc_context3(pCodec)) {
      if(!p) throw std::bad_alloc();
      }
   ~Codec() { avcodec_free_context(&p); }
   Codec(Codec const&) = delete;
   };
struct Frame {
   AVFrame* p = av_frame_alloc();
   Frame() { if(!p) throw std::bad_alloc(); }
   ~Frame() { av_frame_free(&p); }
   Frame(Frame const&) = delete;
   };
struct Packet {
   AVPacket* p = av_packet_alloc();
   Packet() { if(!p) throw std::bad_alloc(); }
   ~Packet() { av_packet_free(&p); }
   Packet(Packet const&) = delete;
   };
struct Graph {
   AVFilterGraph* p = avfilter_graph_alloc();
   Graph() { if(!p) throw std::bad_alloc(); p->nb_threads = 1; }
   ~Graph() { avfilter_graph_free(&p); }
   Graph(Graph const&) = delete;
   };

/** \brief Decode a single synthesized clip and fit it to its nominal slot.
\details Atempo preserves pitch; padding is performed by the caller.
\param aPath Synthesized WAV file.
\param iBudget Available samples at 48000 Hz.
\returns Mono float samples, bounded by the slot plus a small diagnostic margin.
\throw std::exception On invalid media or filter failure.
*/
inline std::vector<float> Fit(fs::path const& aPath, int64_t iBudget, double flPlannedTempo = 0.0) {
   Input aInput(aPath);
   auto const iIndex = av_find_best_stream(aInput.p,AVMEDIA_TYPE_AUDIO,-1,-1,nullptr,0);
   Check(iIndex,"Find speech stream");
   auto const* pStream = aInput.p->streams[iIndex];
   auto const* pDecoder = avcodec_find_decoder(pStream->codecpar->codec_id);
   if(!pDecoder) throw std::runtime_error("Speech decoder unavailable");
   Codec aDecoder(pDecoder);
   Check(avcodec_parameters_to_context(aDecoder.p,pStream->codecpar),"Decoder parameters");
   aDecoder.p->thread_count = 1;
   Check(avcodec_open2(aDecoder.p,pDecoder,nullptr),"Open decoder");
   if(pStream->duration <= 0 || pStream->duration == AV_NOPTS_VALUE)
      throw std::runtime_error("Speech duration unavailable");
   auto const iDuration = av_rescale_q(pStream->duration,pStream->time_base,{1,48000});
   double const flTempo = flPlannedTempo > 0.0 ? flPlannedTempo : std::max(1.0,static_cast<double>(iDuration)/iBudget);
   if(flTempo > 1.20) throw std::runtime_error("Speech requires excessive tempo: "+std::to_string(flTempo)+" in "+Utf8(aPath));
   Graph aGraph;
   AVFilterContext *pSource = nullptr, *pSink = nullptr;
   char szLayout[128]{};
   Check(av_channel_layout_describe(&aDecoder.p->ch_layout,szLayout,sizeof(szLayout)),"Describe layout");
   auto const* szFormat = av_get_sample_fmt_name(aDecoder.p->sample_fmt);
   if(!szFormat) throw std::runtime_error("Unknown speech sample format");
   auto const strArgs = "time_base=1/"+std::to_string(aDecoder.p->sample_rate)+
      ":sample_rate="+std::to_string(aDecoder.p->sample_rate)+":sample_fmt="+szFormat+":channel_layout="+szLayout;
   Check(avfilter_graph_create_filter(&pSource,avfilter_get_by_name("abuffer"),"source",strArgs.c_str(),nullptr,aGraph.p),"Create source");
   Check(avfilter_graph_create_filter(&pSink,avfilter_get_by_name("abuffersink"),"sink",nullptr,nullptr,aGraph.p),"Create sink");
   AVFilterContext* pLast = pSource;
   auto Add = [&](char const* szFilter, std::string const& strOptions) {
      AVFilterContext* pNext = nullptr;
      Check(avfilter_graph_create_filter(&pNext,avfilter_get_by_name(szFilter),nullptr,strOptions.c_str(),nullptr,aGraph.p),"Create audio filter");
      Check(avfilter_link(pLast,0,pNext,0),"Link audio filter");
      pLast = pNext;
      };
   double flRemaining = flTempo;
   while(flRemaining > 2.0) { Add("atempo","2.0"); flRemaining /= 2.0; }
   if(std::abs(flRemaining-1.0)>0.000001) {
      std::ostringstream aText;
      aText.imbue(std::locale::classic());
      aText << std::setprecision(12) << flRemaining;
      Add("atempo",aText.str());
      }
   Add("aformat","sample_fmts=flt:sample_rates=48000:channel_layouts=mono");
   Check(avfilter_link(pLast,0,pSink,0),"Link sink");
   Check(avfilter_graph_config(aGraph.p,nullptr),"Configure filters");
   Frame aFrame, aFiltered;
   Packet aPacket;
   std::vector<float> vecSamples;
   int64_t iPosition = 0;
   auto Drain = [&] {
      for(;;) {
         auto const iResult = av_buffersink_get_frame(pSink,aFiltered.p);
         if(iResult == AVERROR(EAGAIN) || iResult == AVERROR_EOF) break;
         Check(iResult,"Read filtered speech");
         auto const* p = reinterpret_cast<float const*>(aFiltered.p->data[0]);
         if(static_cast<int64_t>(vecSamples.size())+aFiltered.p->nb_samples > iBudget+48000)
            throw std::runtime_error("Filtered speech exceeds slot tolerance");
         vecSamples.insert(vecSamples.end(),p,p+aFiltered.p->nb_samples);
         av_frame_unref(aFiltered.p);
         }
      };
   auto Decode = [&](AVPacket* pPacket) {
      Check(avcodec_send_packet(aDecoder.p,pPacket),"Send speech packet");
      for(;;) {
         auto const iResult = avcodec_receive_frame(aDecoder.p,aFrame.p);
         if(iResult == AVERROR(EAGAIN) || iResult == AVERROR_EOF) break;
         Check(iResult,"Decode speech");
         aFrame.p->pts = iPosition;
         iPosition += aFrame.p->nb_samples;
         Check(av_buffersrc_add_frame_flags(pSource,aFrame.p,AV_BUFFERSRC_FLAG_KEEP_REF),"Filter speech");
         av_frame_unref(aFrame.p);
         Drain();
         }
      };
   int iRead;
   while((iRead=av_read_frame(aInput.p,aPacket.p)) >= 0) {
      if(aPacket.p->stream_index == iIndex) Decode(aPacket.p);
      av_packet_unref(aPacket.p);
      }
   if(iRead != AVERROR_EOF) Check(iRead,"Read speech");
   Decode(nullptr);
   Check(av_buffersrc_add_frame_flags(pSource,nullptr,0),"Flush filters");
   Drain();
   return vecSamples;
   }

/** \brief Reduce long low-energy pauses without removing active samples.
\details Uses 20 ms RMS windows. Retains pause edges and at least 600 ms
of internal silence; does not classify linguistic or speaker boundaries.
\param vecAudio Mono 48 kHz samples.
\returns Number of removed samples.
*/
inline std::size_t CompactPauses(std::vector<float>& vecAudio) {
   constexpr std::size_t uWindow=960, uMinimum=48000, uKeep=28800;
   std::vector<float> vecResult;
   vecResult.reserve(vecAudio.size());
   std::size_t uCursor=0,uQuiet=0;
   bool bQuiet=false;
   auto Flush=[&](std::size_t uEnd) {
      if(!bQuiet) return;
      if(uEnd-uQuiet>=uMinimum) {
         auto const uLeft=uQuiet+uKeep/2;
         auto const uRight=uEnd-uKeep/2;
         vecResult.insert(vecResult.end(),vecAudio.begin()+uCursor,vecAudio.begin()+uLeft);
         uCursor=uRight;
         }
      bQuiet=false;
      };
   for(std::size_t u=0;u<vecAudio.size();u+=uWindow) {
      auto const uEnd=std::min(u+uWindow,vecAudio.size());
      double flEnergy=0;
      for(auto v=u;v<uEnd;++v) flEnergy+=double(vecAudio[v])*vecAudio[v];
      if(flEnergy/double(uEnd-u)<0.000001) {
         if(!bQuiet) { uQuiet=u; bQuiet=true; }
         }
      else Flush(u);
      }
   Flush(vecAudio.size());
   vecResult.insert(vecResult.end(),vecAudio.begin()+uCursor,vecAudio.end());
   auto const uRemoved=vecAudio.size()-vecResult.size();
   vecAudio.swap(vecResult);
   return uRemoved;
   }

/** \brief Produce a continuous AAC track with absolute source sample positions.
\details Missing translations become explicit silent slots. No source audio is altered.
\param aInput Synthesis directory.
\param aOutput New synchronization directory.
\throw std::exception On invalid timeline or encoder failure.
*/
inline void Synchronize(fs::path const& aInput, fs::path const& aOutput,
                        fs::path const& aTimeline={}) {
   std::vector<int64_t> vecAnchors;
   if(!aTimeline.empty()) {
      auto const aVisual=ReadRecord(aTimeline);
      if(aVisual.at("complete")==true && aVisual.at("mapping_available")==true)
         for(auto const& aFrame:aVisual.at("frames"))
            if(aFrame.value("scene_change_candidate",false))
               vecAnchors.push_back(aFrame.at("audio_sample").get<int64_t>()*3);
      }
   std::sort(vecAnchors.begin(),vecAnchors.end());
   vecAnchors.erase(std::unique(vecAnchors.begin(),vecAnchors.end()),vecAnchors.end());
   auto const aManifest = ReadRecord(aInput/"manifest.json");
   if(aManifest.at("complete") != true) throw std::runtime_error("Incomplete synthesis");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   struct Slot {
      int64_t iStart, iEnd, iDuration = 0, iPlaced = 0, iBudget = 0;
      fs::path aWave;
      double flActiveRms=0, flPeak=0, flGain=1, flTempo=1;
      std::size_t uPauseRemoved=0;
      };
   std::vector<Slot> vecSlots;
   int64_t iTotalTimeline = 0;
   for(std::size_t u = 0; u < uCount; ++u) {
      auto const strName = "segment-"+std::to_string(u);
      auto const aRecord = ReadRecord(aInput/(strName+".json"));
      Slot aSlot{aRecord.at("start_sample").get<int64_t>()*3,
                 aRecord.at("end_sample").get<int64_t>()*3};
      if(aRecord.at("id") != u || aSlot.iStart < iTotalTimeline ||
         aSlot.iEnd <= aSlot.iStart || aSlot.iEnd-aSlot.iStart > 48000LL*300)
         throw std::runtime_error("Invalid synchronization slot");
      iTotalTimeline = aSlot.iEnd;
      if(aRecord.contains("file")) {
         if(aRecord.at("file") != strName+".wav") throw std::runtime_error("Invalid speech filename");
         aSlot.aWave = aInput/(strName+".wav");
         Input aWave(aSlot.aWave);
         auto const iIndex = av_find_best_stream(aWave.p,AVMEDIA_TYPE_AUDIO,-1,-1,nullptr,0);
         Check(iIndex,"Find WAV stream");
         auto const* p = aWave.p->streams[iIndex];
         if(p->duration <= 0) throw std::runtime_error("WAV duration unavailable");
         aSlot.iDuration = av_rescale_q(p->duration,p->time_base,{1,48000});
         }
      vecSlots.push_back(std::move(aSlot));
      }
   // A bounded ordered schedule: reserve 100 ms for filter rounding.
   // Earliest placement is a feasibility test; a backward pass then restores
   // nominal start positions wherever the available slack permits.
   constexpr int64_t iDrift = 8*48000LL, iMargin = 4800;
   auto Schedule = [&](double flTempo) {
      int64_t iCursor = 0;
      for(auto& aSlot : vecSlots) {
         if(!aSlot.iDuration) continue;
         aSlot.iBudget = static_cast<int64_t>(std::ceil(aSlot.iDuration/flTempo))+iMargin;
         aSlot.iPlaced = std::max(iCursor,std::max<int64_t>(0,aSlot.iStart-iDrift));
         iCursor = aSlot.iPlaced+aSlot.iBudget;
         if(iCursor > std::min(iTotalTimeline,aSlot.iEnd+iDrift) ||
            aSlot.iPlaced > aSlot.iStart+iDrift) return false;
         }
      return true;
      };
   if(!Schedule(1.20)) throw std::runtime_error("No feasible speech schedule within tempo 1.20 and drift 8 seconds");
   // Keep the feasible maximum-tempo schedule, then spend local slack
   // on natural speech rather than accelerating every clip globally.
   for(auto& aSlot:vecSlots) {
      if(!aSlot.iDuration) continue;
      aSlot.flTempo=1.20;
      }
   for(std::size_t u=0;u<vecSlots.size();++u) {
      auto& aSlot=vecSlots[u];
      if(!aSlot.iDuration) continue;
      int64_t iLimit=std::min(iTotalTimeline,aSlot.iEnd+iDrift);
      for(std::size_t v=u+1;v<vecSlots.size();++v)
         if(vecSlots[v].iDuration) {
            iLimit=std::min(iLimit,vecSlots[v].iPlaced);
            break;
            }
      auto const iAvailable=iLimit-aSlot.iPlaced-iMargin;
      if(iAvailable>0) {
         double const flCandidate=std::clamp(double(aSlot.iDuration)/iAvailable,0.90,1.20);
         auto const iBudget=static_cast<int64_t>(std::ceil(aSlot.iDuration/flCandidate))+iMargin;
         if(iBudget<=iLimit-aSlot.iPlaced) {
            aSlot.flTempo=flCandidate;
            aSlot.iBudget=iBudget;
            }
         }
      }
   int64_t iNext = iTotalTimeline;
   for(auto aIt = vecSlots.rbegin(); aIt != vecSlots.rend(); ++aIt) {
      auto& aSlot = *aIt;
      if(!aSlot.iDuration) continue;
      auto const iLatest = std::min({iNext-aSlot.iBudget,aSlot.iEnd+iDrift-aSlot.iBudget,aSlot.iStart+iDrift});
      aSlot.iPlaced = std::max(aSlot.iPlaced,std::min(aSlot.iStart,iLatest));
      iNext = aSlot.iPlaced;
      }
   // Coordinate descent on feasible start positions. Preserve ordering, budgets
   // and the existing drift constraints. Scene candidates are soft anchors.
   auto Cost=[&](Slot const& aSlot,int64_t iPosition) {
      double const flStart=double(iPosition-aSlot.iStart)/48000;
      double const flEnd=double(iPosition+aSlot.iBudget-iMargin-aSlot.iEnd)/48000;
      double flCost=flStart*flStart+flEnd*flEnd;
      auto const iNominalEnd=aSlot.iEnd;
      auto const iPlacedEnd=iPosition+aSlot.iBudget-iMargin;
      auto Cross=[&](int64_t iFrom,int64_t iTo) {
         auto const aFirst=std::upper_bound(vecAnchors.begin(),vecAnchors.end(),std::min(iFrom,iTo));
         auto const aLast=std::upper_bound(vecAnchors.begin(),vecAnchors.end(),std::max(iFrom,iTo));
         return double(aLast-aFirst);
         };
      return flCost+2.0*(Cross(aSlot.iStart,iPosition)+Cross(iNominalEnd,iPlacedEnd));
      };
   std::vector<std::size_t> vecActive;
   for(std::size_t u=0;u<vecSlots.size();++u)
      if(vecSlots[u].iDuration) vecActive.push_back(u);
   double flBefore=0;
   for(auto u:vecActive) flBefore+=Cost(vecSlots[u],vecSlots[u].iPlaced);
   for(int iPass=0;iPass<4;++iPass) {
      for(std::size_t v=0;v<vecActive.size();++v) {
         auto const uIndex=iPass%2?vecActive.size()-1-v:v;
         auto& aSlot=vecSlots[vecActive[uIndex]];
         int64_t const iLower=std::max({int64_t{0},aSlot.iStart-iDrift,
            uIndex?vecSlots[vecActive[uIndex-1]].iPlaced+vecSlots[vecActive[uIndex-1]].iBudget:int64_t{0}});
         int64_t const iUpper=std::min({aSlot.iStart+iDrift,aSlot.iEnd+iDrift-aSlot.iBudget,
            (uIndex+1<vecActive.size()?vecSlots[vecActive[uIndex+1]].iPlaced:iTotalTimeline)-aSlot.iBudget});
         if(iLower>iUpper) throw std::runtime_error("Invalid synchronization optimization bounds");
         auto iBest=aSlot.iPlaced;
         double flBest=Cost(aSlot,iBest);
         auto Consider=[&](int64_t iCandidate) {
            iCandidate=std::clamp(iCandidate,iLower,iUpper);
            double const flCandidate=Cost(aSlot,iCandidate);
            if(flCandidate<flBest) { iBest=iCandidate; flBest=flCandidate; }
            };
         Consider(iLower); Consider(iUpper);
         Consider(aSlot.iStart);
         Consider(aSlot.iStart+(aSlot.iEnd-aSlot.iStart-aSlot.iBudget+iMargin)/2);
         for(auto i=iLower;i<=iUpper;i+=4800) Consider(i);
         aSlot.iPlaced=iBest;
         }
      }
   double flAfter=0;
   for(auto u:vecActive) flAfter+=Cost(vecSlots[u],vecSlots[u].iPlaced);
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   // Filter every clip before opening AAC. Keep memory bounded to one clip.
   for(std::size_t u = 0; u < vecSlots.size(); ++u) {
      auto& aSlot = vecSlots[u];
      if(!aSlot.iDuration) continue;
      auto vec = Fit(aSlot.aWave,aSlot.iBudget,aSlot.flTempo);
      // Compact only when needed to fit the nominal slot; otherwise retain pauses.
      if(static_cast<int64_t>(vec.size())>aSlot.iEnd-aSlot.iStart)
         aSlot.uPauseRemoved=CompactPauses(vec);
      if(static_cast<int64_t>(vec.size()) > aSlot.iBudget)
         throw std::runtime_error("Filtered speech exceeds planned budget; segment "+std::to_string(u));
      double flEnergy=0;
      std::size_t uActive=0;
      for(std::size_t v=0;v<vec.size();v+=4800) {
         auto const uEnd=std::min(v+4800,vec.size());
         double flWindow=0;
         for(auto w=v;w<uEnd;++w) {
            flWindow+=double(vec[w])*vec[w];
            aSlot.flPeak=std::max(aSlot.flPeak,std::abs(double(vec[w])));
            }
         if(flWindow/double(uEnd-v)>=0.00001) {
            flEnergy+=flWindow;
            uActive+=uEnd-v;
            }
         }
      if(uActive) aSlot.flActiveRms=std::sqrt(flEnergy/uActive);
      auto const aPath = aOutput/("segment-"+std::to_string(u)+".pcm.partial");
      std::ofstream aFile(aPath,std::ios::binary);
      aFile.write(reinterpret_cast<char const*>(vec.data()),static_cast<std::streamsize>(vec.size()*sizeof(float)));
      aFile.close();
      if(!aFile) throw std::runtime_error("Cannot stage filtered speech");
      }
   std::vector<double> vecLevels;
   for(auto const& aSlot:vecSlots)
      if(aSlot.flActiveRms>0) vecLevels.push_back(aSlot.flActiveRms);
   std::sort(vecLevels.begin(),vecLevels.end());
   double const flReference=vecLevels.empty()?0:vecLevels[vecLevels.size()/2];
   for(auto& aSlot:vecSlots) {
      if(aSlot.flActiveRms>0 && aSlot.flPeak>0)
         aSlot.flGain=std::min(std::clamp(flReference/aSlot.flActiveRms,0.5,2.0),0.95/aSlot.flPeak);
      }
   auto const aTemp = aOutput/"english.partial.m4a";
   auto const* pEncoder = avcodec_find_encoder(AV_CODEC_ID_AAC);
   if(!pEncoder) throw std::runtime_error("AAC encoder unavailable");
   Output aOutputFile(aTemp,"ipod");
   Codec aEncoder(pEncoder);
   aEncoder.p->sample_rate = 48000;
   aEncoder.p->sample_fmt = AV_SAMPLE_FMT_FLTP;
   av_channel_layout_default(&aEncoder.p->ch_layout,1);
   aEncoder.p->time_base = {1,48000};
   aEncoder.p->bit_rate = 96000;
   aEncoder.p->thread_count = 1;
   if(aOutputFile.p->oformat->flags & AVFMT_GLOBALHEADER) aEncoder.p->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
   Check(avcodec_open2(aEncoder.p,pEncoder,nullptr),"Open AAC encoder");
   auto* pStream = avformat_new_stream(aOutputFile.p,nullptr);
   if(!pStream) throw std::bad_alloc();
   Check(avcodec_parameters_from_context(pStream->codecpar,aEncoder.p),"AAC parameters");
   pStream->time_base = aEncoder.p->time_base;
   av_dict_set(&pStream->metadata,"language","eng",0);
   aOutputFile.Open(aTemp);
   Frame aFrame;
   Packet aPacket;
   auto const iFrameSize = aEncoder.p->frame_size;
   if(iFrameSize <= 0) throw std::runtime_error("Invalid AAC frame size");
   aFrame.p->format = aEncoder.p->sample_fmt;
   aFrame.p->sample_rate = 48000;
   Check(av_channel_layout_copy(&aFrame.p->ch_layout,&aEncoder.p->ch_layout),"AAC layout");
   aFrame.p->nb_samples = iFrameSize;
   Check(av_frame_get_buffer(aFrame.p,0),"AAC frame buffer");
   int64_t iPosition = 0, iEncoded = 0;
   int iUsed = 0;
   auto Encode = [&](AVFrame* pFrame) {
      Check(avcodec_send_frame(aEncoder.p,pFrame),"Send AAC frame");
      for(;;) {
         auto const iResult = avcodec_receive_packet(aEncoder.p,aPacket.p);
         if(iResult == AVERROR(EAGAIN) || iResult == AVERROR_EOF) break;
         Check(iResult,"Encode AAC");
         av_packet_rescale_ts(aPacket.p,aEncoder.p->time_base,pStream->time_base);
         aPacket.p->stream_index = pStream->index;
         Check(av_interleaved_write_frame(aOutputFile.p,aPacket.p),"Write AAC");
         av_packet_unref(aPacket.p);
         }
      };
   auto Write = [&](float fl) {
      if(iUsed == 0) Check(av_frame_make_writable(aFrame.p),"Writable AAC frame");
      reinterpret_cast<float*>(aFrame.p->data[0])[iUsed++] = fl;
      ++iPosition;
      if(iUsed == iFrameSize) {
         aFrame.p->pts = iEncoded;
         Encode(aFrame.p);
         iEncoded += iFrameSize;
         iUsed = 0;
         }
      };
   std::size_t uSilent = 0;
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const& aSlot = vecSlots[uId];
      int64_t iActual = 0;
      if(aSlot.iDuration) {
         while(iPosition < aSlot.iPlaced) Write(0);
         auto const aPath = aOutput/("segment-"+std::to_string(uId)+".pcm.partial");
         std::ifstream aFile(aPath,std::ios::binary);
         if(!aFile) throw std::runtime_error("Cannot read staged speech");
         for(float fl; aFile.read(reinterpret_cast<char*>(&fl),sizeof(fl));) {
            Write(static_cast<float>(fl*aSlot.flGain));
            ++iActual;
            }
         if(!aFile.eof() || aFile.gcount()!=0) throw std::runtime_error("Invalid staged speech");
         aFile.close();
         fs::remove(aPath);
         }
      else ++uSilent;
      Publish(aOutput/("segment-"+std::to_string(uId)+".json"),
         {{"id",uId},{"start_sample",aSlot.iStart},{"end_sample",aSlot.iEnd},
          {"placed_start_sample",aSlot.iDuration?json(aSlot.iPlaced):json(nullptr)},
          {"speech_samples",iActual},{"tempo",aSlot.flTempo},{"silent",!aSlot.iDuration},{"active_rms",aSlot.flActiveRms},{"peak",aSlot.flPeak},{"gain",aSlot.flGain},{"pause_removed_samples",aSlot.uPauseRemoved}});
      }
   while(iPosition < iTotalTimeline) Write(0);
   auto const iTotal = iPosition;
   if(iUsed) {
      aFrame.p->nb_samples = iUsed;
      aFrame.p->pts = iEncoded;
      Encode(aFrame.p);
      }
   Encode(nullptr);
   aOutputFile.Finish();
   fs::rename(aTemp,aOutput/"english.m4a");
   Publish(aOutput/"manifest.json",{{"schemaVersion",1},{"complete",true},{"segment_count",uCount},
      {"level_revision",4},{"optimization",{{"method","bounded-coordinate-descent"},{"scene_anchor_count",vecAnchors.size()},{"objective_before",flBefore},{"objective_after",flAfter},{"semantic_alignment_qualified",false}}},{"reference_active_rms",flReference},{"sample_rate",48000},{"sample_count",iTotal},{"silent_segments",uSilent},{"tempo_mode","local"},{"max_drift_seconds",8},{"file","english.m4a"}});
   }

/** \brief Remux original streams and append the synchronized English AAC track.
\details Original audio and video packets are copied without re-encoding.
\param aMedia Original video.
\param aAudio Synchronization directory.
\param aOutput New video directory.
\throw std::exception On unsupported streams or muxing failure.
*/
inline void Mux(fs::path const& aMedia, fs::path const& aAudio, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aAudio/"manifest.json");
   if(aManifest.at("complete") != true) throw std::runtime_error("Incomplete synchronization");
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   Input aOriginal(aMedia), aEnglish(aAudio/"english.m4a");
   auto const aTemp = aOutput/"lecture-multilingual.partial.mp4";
   Output aMux(aTemp,"mp4");
   std::vector<int> vecMap(aOriginal.p->nb_streams,-1);
   auto Copy = [&](AVStream* pSource) {
      auto* pTarget = avformat_new_stream(aMux.p,nullptr);
      if(!pTarget) throw std::bad_alloc();
      Check(avcodec_parameters_copy(pTarget->codecpar,pSource->codecpar),"Copy stream parameters");
      pTarget->codecpar->codec_tag = 0;
      pTarget->time_base = pSource->time_base;
      pTarget->disposition = pSource->disposition;
      av_dict_copy(&pTarget->metadata,pSource->metadata,0);
      return pTarget;
      };
   for(unsigned u = 0; u < aOriginal.p->nb_streams; ++u) {
      auto* p = aOriginal.p->streams[u];
      if(p->codecpar->codec_type == AVMEDIA_TYPE_VIDEO || p->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
         {
         auto* pTarget = Copy(p);
         vecMap[u] = pTarget->index;
         if(p->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && u == static_cast<unsigned>(av_find_best_stream(aOriginal.p,AVMEDIA_TYPE_AUDIO,-1,-1,nullptr,0))) {
            av_dict_set(&pTarget->metadata,"language","deu",0);
            av_dict_set(&pTarget->metadata,"title","German (Original)",0);
            }
         }
      }
   auto const iEnglish = av_find_best_stream(aEnglish.p,AVMEDIA_TYPE_AUDIO,-1,-1,nullptr,0);
   Check(iEnglish,"Find English audio");
   auto* pEnglish = Copy(aEnglish.p->streams[iEnglish]);
   pEnglish->disposition &= ~AV_DISPOSITION_DEFAULT;
   av_dict_set(&pEnglish->metadata,"language","eng",0);
   av_dict_set(&pEnglish->metadata,"title","English (synthetic)",0);
   av_dict_copy(&aMux.p->metadata,aOriginal.p->metadata,0);
   aMux.Open(aTemp);
   Packet aLeft,aRight;
   auto Read = [&](Input& aInput, Packet& aPacket, bool bEnglish) {
      av_packet_unref(aPacket.p);
      int iResult;
      while((iResult=av_read_frame(aInput.p,aPacket.p)) >= 0) {
         auto const i = aPacket.p->stream_index;
         if(bEnglish ? i == iEnglish : vecMap.at(i) >= 0) return true;
         av_packet_unref(aPacket.p);
         }
      if(iResult != AVERROR_EOF) Check(iResult,"Read mux packet");
      return false;
      };
   auto Time = [](Input& aInput, Packet& aPacket) {
      auto const i = aPacket.p->dts == AV_NOPTS_VALUE ? aPacket.p->pts : aPacket.p->dts;
      if(i == AV_NOPTS_VALUE) throw std::runtime_error("Missing mux timestamp");
      return av_rescale_q(i,aInput.p->streams[aPacket.p->stream_index]->time_base,AV_TIME_BASE_Q);
      };
   bool bLeft = Read(aOriginal,aLeft,false), bRight = Read(aEnglish,aRight,true);
   while(bLeft || bRight) {
      bool const bTakeLeft = bLeft && (!bRight || Time(aOriginal,aLeft) <= Time(aEnglish,aRight));
      auto& aInput = bTakeLeft?aOriginal:aEnglish;
      auto& aPacket = bTakeLeft?aLeft:aRight;
      auto const iSource = aPacket.p->stream_index;
      auto const iTarget = bTakeLeft?vecMap.at(iSource):pEnglish->index;
      av_packet_rescale_ts(aPacket.p,aInput.p->streams[iSource]->time_base,aMux.p->streams[iTarget]->time_base);
      aPacket.p->stream_index = iTarget;
      aPacket.p->pos = -1;
      Check(av_interleaved_write_frame(aMux.p,aPacket.p),"Mux packet");
      if(bTakeLeft) bLeft = Read(aOriginal,aLeft,false);
      else bRight = Read(aEnglish,aRight,true);
      }
   aMux.Finish();
   fs::rename(aTemp,aOutput/"lecture-multilingual.mp4");
   Publish(aOutput/"manifest.json",{{"schemaVersion",1},{"complete",true},{"segment_count",0},
      {"file","lecture-multilingual.mp4"},{"video_reencoded",false},{"original_audio_preserved",true}});
   }

/** \brief Inspect existing speech and translation without inference.
\details Reports measured WAV duration and exact repeated token sequences; flags are not semantic judgments.
\param aTranslation Completed translation directory.
\param aSpeech Completed synthesis directory.
\param aReport New report file.
\throw std::exception On invalid media or records.
*/
inline void Diagnose(fs::path const& aTranslation, fs::path const& aSpeech, fs::path const& aReport) {
   auto const aManifest = ReadRecord(aSpeech/"manifest.json");
   if(aManifest.at("complete") != true) throw std::runtime_error("Incomplete synthesis");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   auto Words = [](std::string const& strText) {
      std::istringstream aStream(strText);
      std::vector<std::string> vec;
      for(std::string strWord; aStream >> strWord;) vec.push_back(std::move(strWord));
      return vec;
      };
   auto Repeats = [](std::vector<std::string> const& vec) {
      std::size_t uCount = 0;
      for(std::size_t u = 0; u+8 <= vec.size(); ++u)
         for(std::size_t v = u+8; v+8 <= vec.size(); ++v)
            if(std::equal(vec.begin()+u,vec.begin()+u+8,vec.begin()+v)) { ++uCount; break; }
      return uCount;
      };
   json aRows = json::array();
   std::vector<std::string> vecPrevious;
   for(std::size_t u = 0; u < uCount; ++u) {
      auto const strName = "segment-"+std::to_string(u);
      auto const aText = ReadRecord(aTranslation/(strName+".json"));
      auto const aAudio = ReadRecord(aSpeech/(strName+".json"));
      auto const vecGerman = Words(aText.at("source_text").get<std::string>());
      auto strEnglish = aText.at("target_text").get<std::string>();
      if(aText.at("status") == "rejected") {
         try { strEnglish = correction::TranslationText(aText.at("response")); }
         catch(std::exception const&) {}
         }
      auto const vecEnglish = Words(strEnglish);
      auto const flBudget = (aAudio.at("end_sample").get<int64_t>()-aAudio.at("start_sample").get<int64_t>())/16000.0;
      if(flBudget <= 0) throw std::runtime_error("Invalid speech budget");
      json aRow = {{"id",u},{"german_words",vecGerman.size()},{"english_words",vecEnglish.size()},
         {"german_repeated_8grams",Repeats(vecGerman)},{"english_repeated_8grams",Repeats(vecEnglish)},
         {"same_as_previous",!vecEnglish.empty() && vecEnglish == vecPrevious},{"slot_seconds",flBudget}};
      if(aAudio.contains("file")) {
         Input aWave(aSpeech/(strName+".wav"));
         auto const iIndex = av_find_best_stream(aWave.p,AVMEDIA_TYPE_AUDIO,-1,-1,nullptr,0);
         Check(iIndex,"Find WAV stream");
         auto const* p = aWave.p->streams[iIndex];
         if(p->duration <= 0) throw std::runtime_error("WAV duration unavailable");
         auto const flSeconds = p->duration*av_q2d(p->time_base);
         aRow["wav_seconds"] = flSeconds;
         aRow["wav_sample_rate"] = p->codecpar->sample_rate;
         aRow["required_tempo"] = flSeconds/flBudget;
         aRow["excessive_tempo"] = flSeconds/flBudget > 1.20;
         }
      vecPrevious = vecEnglish;
      aRows.push_back(std::move(aRow));
      }
   Publish(aReport,{{"schemaVersion",1},{"segments",aRows}});
   }
/** \brief Inspect measured speech gaps in an existing synchronized timeline.
\details Reports placement gaps and low-energy intervals inside synthesized clips.
\param aSpeech Completed synthesis directory.
\param aSync Completed synchronization directory.
\param aReport New diagnostic report.
\throw std::exception On invalid media or timeline.
\note Thresholds are provisional; silence alone does not establish missing content.
*/
inline void DiagnoseAcoustic(fs::path const& aSpeech, fs::path const& aSync, fs::path const& aReport) {
   auto const aManifest=ReadRecord(aSync/"manifest.json");
   if(aManifest.at("complete")!=true || aManifest.at("sample_rate")!=48000)
      throw std::runtime_error("Invalid synchronization manifest");
   auto const uCount=aManifest.at("segment_count").get<std::size_t>();
   json aIssues=json::array();
   int64_t iCursor=0;
   double flPrevious=0;
   json aLevels=json::array();
   auto Add=[&](std::string const& strKind,std::size_t uId,int64_t iStart,int64_t iEnd) {
      if(iEnd-iStart<96000) return;
      aIssues.push_back({{"kind",strKind},{"id",uId},{"start_seconds",iStart/48000.0},
         {"end_seconds",iEnd/48000.0},{"duration_seconds",(iEnd-iStart)/48000.0},
         {"severity",iEnd-iStart>=192000?"critical":"warning"}});
      };
   for(std::size_t u=0;u<uCount;++u) {
      auto const strName="segment-"+std::to_string(u);
      auto const aSlot=ReadRecord(aSync/(strName+".json"));
      if(aSlot.at("silent")==true) continue;
      auto const iStart=aSlot.at("placed_start_sample").get<int64_t>();
      auto const iLength=aSlot.at("speech_samples").get<int64_t>();
      if(iStart<iCursor || iLength<=0) throw std::runtime_error("Invalid acoustic timeline");
      Add("placement_gap",u,iCursor,iStart);
      auto const flTempo=aSlot.at("tempo").get<double>();
      auto vecAudio=Fit(aSpeech/(strName+".wav"),iLength+aSlot.value("pause_removed_samples",int64_t{0})+48000,flTempo);
      if(aSlot.value("pause_removed_samples",int64_t{0})>0) CompactPauses(vecAudio);
      constexpr std::size_t uWindow=4800;
      std::size_t uQuietStart=0;
      bool bQuiet=false;
      for(std::size_t v=0;v<vecAudio.size();v+=uWindow) {
         auto const uEnd=std::min(v+uWindow,vecAudio.size());
         double flEnergy=0;
         for(auto w=v;w<uEnd;++w) flEnergy+=double(vecAudio[w])*vecAudio[w];
         bool const bSilent=flEnergy/double(uEnd-v)<0.00001;
         if(bSilent && !bQuiet) { uQuietStart=v; bQuiet=true; }
         if(!bSilent && bQuiet) {
            Add("clip_low_energy",u,iStart+uQuietStart,iStart+v);
            bQuiet=false;
            }
         }
      if(bQuiet) Add("clip_low_energy",u,iStart+uQuietStart,iStart+vecAudio.size());
      double const flRms=aSlot.value("active_rms",0.0);
      double const flGain=aSlot.value("gain",1.0);
      double const flLevel=flRms*flGain;
      if(flLevel>0) {
         double const flDelta=flPrevious>0?20*std::log10(flLevel/flPrevious):0;
         aLevels.push_back({{"id",u},{"start_seconds",iStart/48000.0},
            {"active_rms_before",flRms},{"active_rms_after",flLevel},{"gain_db",20*std::log10(flGain)},
            {"delta_db",flDelta},{"peak_after",aSlot.value("peak",0.0)*flGain}});
         if(std::abs(flDelta)>=3) aIssues.push_back({{"kind","level_jump"},{"id",u},
            {"start_seconds",iStart/48000.0},{"delta_db",flDelta},
            {"severity",std::abs(flDelta)>=6?"critical":"warning"}});
         flPrevious=flLevel;
         }
      iCursor=iStart+iLength;
      }
   Add("trailing_gap",uCount,iCursor,aManifest.at("sample_count").get<int64_t>());
   Publish(aReport,{{"schemaVersion",1},{"sample_rate",48000},{"warning_seconds",2},
      {"critical_seconds",4},{"levels",aLevels},{"issues",aIssues}});
   }

}
