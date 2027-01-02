#pragma once
#include "Transcription.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/pixdesc.h>
}
#include <array>
#include <chrono>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>


namespace videodubb {
/** \brief Extract timestamped visual change candidates.
\details Samples the decoded luminance plane at 10 Hz. Changes are not classified as gestures or mouth movements.
\param aSource Canonical trimmed video.
\param aOutput Output JSON path.
\throw std::runtime_error On unsupported video or decoding failure.
*/
inline void AnalyzeVisualAnchors(fs::path const& aSource,fs::path const& aOutput,
                                 json const& aSettings=json{{"sample_interval_us",100000},{"flow_width",320},{"flow_height",180},{"scene_threshold",0.20},{"motion_threshold",1.0},{"grid_columns",4},{"grid_rows",3}}) {
   auto const aStarted=std::chrono::steady_clock::now();
   auto const iInterval=aSettings.at("sample_interval_us").get<int64_t>();
   int const iWidth=aSettings.at("flow_width").get<int>(),iHeight=aSettings.at("flow_height").get<int>();
   int const iColumns=aSettings.at("grid_columns").get<int>(),iRows=aSettings.at("grid_rows").get<int>();
   double const flScene=aSettings.at("scene_threshold").get<double>(),flMotion=aSettings.at("motion_threshold").get<double>();
   if(iInterval<10000 || iInterval>10000000 || iWidth<32 || iWidth>1920 || iHeight<32 || iHeight>1080 || iColumns<1 || iColumns>32 || iRows<1 || iRows>32 || iColumns>iWidth || iRows>iHeight || !(flScene>0 && flScene<=1) || !(flMotion>0 && flMotion<=100))
      throw std::runtime_error("Invalid visual analysis settings");
   AVFormatContext* pRaw=nullptr;
   auto const strPath=aSource.u8string();
   if(avformat_open_input(&pRaw,reinterpret_cast<char const*>(strPath.c_str()),nullptr,nullptr)<0)
      throw std::runtime_error("Cannot open visual source");
   auto Close=[](AVFormatContext* p){avformat_close_input(&p);};
   std::unique_ptr<AVFormatContext,decltype(Close)> upFormat(pRaw,Close);
   if(avformat_find_stream_info(pRaw,nullptr)<0) throw std::runtime_error("Cannot inspect visual source");
   int const iStream=av_find_best_stream(pRaw,AVMEDIA_TYPE_VIDEO,-1,-1,nullptr,0);
   if(iStream<0) throw std::runtime_error("No video stream");
   auto const* pStream=pRaw->streams[iStream];
   auto const* pCodec=avcodec_find_decoder(pStream->codecpar->codec_id);
   if(!pCodec) throw std::runtime_error("No video decoder");
   auto FreeCodec=[](AVCodecContext* p){avcodec_free_context(&p);};
   std::unique_ptr<AVCodecContext,decltype(FreeCodec)> upCodec(avcodec_alloc_context3(pCodec),FreeCodec);
   if(!upCodec || avcodec_parameters_to_context(upCodec.get(),pStream->codecpar)<0 ||
      avcodec_open2(upCodec.get(),pCodec,nullptr)<0) throw std::runtime_error("Cannot initialize video decoder");
   auto FreeFrame=[](AVFrame* p){av_frame_free(&p);};
   auto FreePacket=[](AVPacket* p){av_packet_free(&p);};
   std::unique_ptr<AVFrame,decltype(FreeFrame)> upFrame(av_frame_alloc(),FreeFrame);
   std::unique_ptr<AVPacket,decltype(FreePacket)> upPacket(av_packet_alloc(),FreePacket);
   if(!upFrame || !upPacket) throw std::runtime_error("Cannot allocate video buffers");
   std::array<int,32*18> aPrevious{};
   cv::Mat aPreviousImage;
   bool bPrevious=false;
   int64_t iLast=-iInterval;
   json aFrames=json::array();
   auto Drain=[&] {
      for(;;) {
         int const iResult=avcodec_receive_frame(upCodec.get(),upFrame.get());
         if(iResult==AVERROR(EAGAIN)||iResult==AVERROR_EOF) break;
         if(iResult<0) throw std::runtime_error("Video decoding failed");
         auto const& a=*upFrame;
         if(a.best_effort_timestamp==AV_NOPTS_VALUE) continue;
         auto const iTime=av_rescale_q(a.best_effort_timestamp,pStream->time_base,AVRational{1,1000000});
         if(iTime<0 || iTime-iLast<iInterval) continue;
         auto const* pDesc=av_pix_fmt_desc_get(static_cast<AVPixelFormat>(a.format));
         if(!pDesc || !(pDesc->flags&AV_PIX_FMT_FLAG_PLANAR) || (pDesc->flags&AV_PIX_FMT_FLAG_RGB) ||
            pDesc->comp[0].depth!=8 || !a.data[0] || a.width<=0 || a.height<=0)
            throw std::runtime_error("Unsupported luminance format");
         if(a.linesize[0]<a.width) throw std::runtime_error("Invalid luminance stride");
         std::array<int,32*18> aCurrent{};
         double flChange=0;
         for(int y=0;y<18;++y) for(int x=0;x<32;++x) {
            auto const iIndex=y*32+x;
            aCurrent[iIndex]=a.data[0][(y*a.height/18)*a.linesize[0]+x*a.width/32];
            flChange+=std::abs(aCurrent[iIndex]-aPrevious[iIndex]);
            }
         cv::Mat aLuma(a.height,a.width,CV_8UC1,a.data[0],static_cast<std::size_t>(a.linesize[0]));
         cv::Mat aImage;
         cv::resize(aLuma,aImage,cv::Size(iWidth,iHeight),0,0,cv::INTER_AREA);
         bool const bSceneChange=bPrevious && flChange/(32*18*255)>flScene;
         json aPeople=json::array();
         json aMotion=nullptr;
         if(!aPreviousImage.empty() && !bSceneChange) {
            cv::Mat aFlow,aX,aY,aMagnitude;
            cv::calcOpticalFlowFarneback(aPreviousImage,aImage,aFlow,0.5,3,15,3,5,1.2,0);
            std::vector<cv::Mat> vecPlanes;
            cv::split(aFlow,vecPlanes);
            cv::magnitude(vecPlanes[0],vecPlanes[1],aMagnitude);
            aMotion={{"mean_flow_pixels",cv::mean(aMagnitude)[0]},
               {"moving_fraction",double(cv::countNonZero(aMagnitude>flMotion))/aMagnitude.total()}};
            json aGrid=json::array();
            for(int iRow=0;iRow<iRows;++iRow)
               for(int iColumn=0;iColumn<iColumns;++iColumn) {
                  int const iX=iColumn*iWidth/iColumns,iY=iRow*iHeight/iRows;
                  auto const aCell=aMagnitude(cv::Rect(iX,iY,
                     (iColumn+1)*iWidth/iColumns-iX,(iRow+1)*iHeight/iRows-iY));
                  aGrid.push_back({{"row",iRow},{"column",iColumn},
                     {"mean_flow_pixels",cv::mean(aCell)[0]},
                     {"moving_fraction",double(cv::countNonZero(aCell>flMotion))/aCell.total()}});
                  }
            aMotion["grid"]=std::move(aGrid);
            for(auto& aPerson:aPeople) {
               int const iX=static_cast<int>(aPerson.at("x").get<double>()*aMagnitude.cols);
               int const iY=static_cast<int>(aPerson.at("y").get<double>()*aMagnitude.rows);
               int const iWidth=std::max(1,static_cast<int>(std::ceil(aPerson.at("width").get<double>()*aMagnitude.cols)));
               int const iHeight=std::max(1,static_cast<int>(std::ceil(aPerson.at("height").get<double>()*aMagnitude.rows)));
               auto const aRegion=cv::Rect(iX,iY,iWidth,iHeight)&cv::Rect(0,0,aMagnitude.cols,aMagnitude.rows);
               if(aRegion.empty()) continue;
               auto const aLocal=aMagnitude(aRegion);
               aPerson["motion"]={{"mean_flow_pixels",cv::mean(aLocal)[0]},
                  {"moving_fraction",double(cv::countNonZero(aLocal>1.0))/aLocal.total()}};
               }
            }
         aPreviousImage=aImage;
         aFrames.push_back({{"pts_us",iTime},{"mean_luma_change",bPrevious?json(flChange/(32*18*255)):json(nullptr)},
            {"optical_flow",aMotion},{"person_candidates",aPeople},{"scene_change_candidate",bSceneChange}});
         aPrevious=aCurrent; bPrevious=true; iLast=iTime;
         }
      };
   int iRead=0;
   while((iRead=av_read_frame(pRaw,upPacket.get()))>=0) {
      if(upPacket->stream_index==iStream) {
         if(avcodec_send_packet(upCodec.get(),upPacket.get())<0) throw std::runtime_error("Video packet rejected");
         Drain();
         }
      av_packet_unref(upPacket.get());
      }
   if(iRead!=AVERROR_EOF || avcodec_send_packet(upCodec.get(),nullptr)<0) throw std::runtime_error("Video read failed");
   Drain();
   if(aFrames.empty()) throw std::runtime_error("No visual observations");
   Publish(aOutput,{{"schemaVersion",5},{"settings",aSettings},{"elapsed_ms",std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-aStarted).count()},{"complete",true},{"timeline","video-pts"},{"motion_backend","opencv-farneback"},{"person_detector",nullptr},{"person_detection_available",false},{"person_qualified",false},
      {"gesture_qualified",false},{"mouth_qualified",false},{"frames",aFrames}});
   }
}
