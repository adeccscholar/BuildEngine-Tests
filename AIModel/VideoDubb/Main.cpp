#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <cstdint>
#include <nlohmann/json.hpp>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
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
}

int wmain(int iArgc, wchar_t* aArgv[]) {
   try {
      if(iArgc != 3 || std::wstring_view(aArgv[1]) != L"inspect") {
         std::cerr << "Usage: VideoDubb inspect <local-media-file>\n";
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
