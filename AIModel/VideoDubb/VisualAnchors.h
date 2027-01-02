#pragma once
#include "Transcription.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/pixdesc.h>
}
#include <array>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>
#include <opencv2/objdetect.hpp>

namespace videodubb {
/** \brief Extract timestamped visual change candidates.
\details Samples the decoded luminance plane at 10 Hz. Changes are not classified as gestures or mouth movements.
\param aSource Canonical trimmed video.
\param aOutput Output JSON path.
\throw std::runtime_error On unsupported video or decoding failure.
*/
inline void AnalyzeVisualAnchors(fs::path const& aSource,fs::path const& aOutput) {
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
   cv::HOGDescriptor aDetector;
   aDetector.setSVMDetector(cv::HOGDescriptor::getDefaultPeopleDetector());
   bool bPrevious=false;
   int64_t iLast=-100000;
   json aFrames=json::array();
   auto Drain=[&] {
      for(;;) {
         int const iResult=avcodec_receive_frame(upCodec.get(),upFrame.get());
         if(iResult==AVERROR(EAGAIN)||iResult==AVERROR_EOF) break;
         if(iResult<0) throw std::runtime_error("Video decoding failed");
         auto const& a=*upFrame;
         if(a.best_effort_timestamp==AV_NOPTS_VALUE) continue;
         auto const iTime=av_rescale_q(a.best_effort_timestamp,pStream->time_base,AVRational{1,1000000});
         if(iTime<0 || iTime-iLast<100000) continue;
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
         cv::resize(aLuma,aImage,cv::Size(320,180),0,0,cv::INTER_AREA);
         bool const bSceneChange=bPrevious && flChange/(32*18*255)>0.20;
         cv::Mat aDetectionImage;
         int const iDetectionWidth=std::min(a.width,640);
         int const iDetectionHeight=std::max(1,static_cast<int>(
            std::lround(double(a.height)*iDetectionWidth/a.width)));
         cv::resize(aLuma,aDetectionImage,cv::Size(iDetectionWidth,iDetectionHeight),0,0,cv::INTER_AREA);
         std::vector<cv::Rect> vecPeople;
         std::vector<double> vecWeights;
         if(iDetectionWidth>=64 && iDetectionHeight>=128)
            aDetector.detectMultiScale(aDetectionImage,vecPeople,vecWeights,0.0,
               cv::Size(8,8),cv::Size(8,8),1.05,2.0,false);
         json aPeople=json::array();
         for(std::size_t u=0;u<vecPeople.size();++u) {
            auto const aBox=vecPeople[u]&cv::Rect(0,0,iDetectionWidth,iDetectionHeight);
            if(aBox.empty()) continue;
            aPeople.push_back({{"x",double(aBox.x)/iDetectionWidth},
               {"y",double(aBox.y)/iDetectionHeight},
               {"width",double(aBox.width)/iDetectionWidth},
               {"height",double(aBox.height)/iDetectionHeight},
               {"detector_score",vecWeights.at(u)},{"motion",nullptr}});
            }
         json aMotion=nullptr;
         if(!aPreviousImage.empty() && !bSceneChange) {
            cv::Mat aFlow,aX,aY,aMagnitude;
            cv::calcOpticalFlowFarneback(aPreviousImage,aImage,aFlow,0.5,3,15,3,5,1.2,0);
            std::vector<cv::Mat> vecPlanes;
            cv::split(aFlow,vecPlanes);
            cv::magnitude(vecPlanes[0],vecPlanes[1],aMagnitude);
            aMotion={{"mean_flow_pixels",cv::mean(aMagnitude)[0]},
               {"moving_fraction",double(cv::countNonZero(aMagnitude>1.0))/aMagnitude.total()}};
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
   Publish(aOutput,{{"schemaVersion",3},{"complete",true},{"timeline","video-pts"},{"motion_backend","opencv-farneback"},{"person_detector","opencv-hog-default-people"},{"person_qualified",false},
      {"gesture_qualified",false},{"mouth_qualified",false},{"frames",aFrames}});
   }
}
