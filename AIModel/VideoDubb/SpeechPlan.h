#pragma once
#include "Translation.h"

namespace videodubb {
/** \brief Prepare nonoverlapping synthesis slots without synthesizing audio.
\details Nominal segment bounds are retained; actual speech bounds and overflow are recorded.
\param aInput Completed translation directory.
\param aOutput New synthesis plan directory.
\throw std::exception On inconsistent timing or persistence failure.
*/
inline void PlanSpeech(fs::path const& aInput, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("complete") != true || aManifest.at("sample_rate") != 16000)
      throw std::runtime_error("Invalid translation manifest");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   int64_t iPreviousEnd = std::numeric_limits<int64_t>::min();
   std::size_t uReview = 0, uBlocked = 0;
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const aRecord = ReadRecord(aInput / ("segment-"+std::to_string(uId)+".json"));
      auto const iStart = aRecord.at("start_sample").get<int64_t>();
      auto const iEnd = aRecord.at("end_sample").get<int64_t>();
      if(aRecord.at("id") != uId || iEnd <= iStart || iStart < iPreviousEnd)
         throw std::runtime_error("Invalid or overlapping nominal synthesis slots");
      iPreviousEnd = iEnd;
      auto iSpeechStart = iEnd, iSpeechEnd = iStart;
      auto const& aSpans = aRecord.at("source").at("segment").at("spans");
      for(auto const& aSpan : aSpans) {
         iSpeechStart = std::min(iSpeechStart,aSpan.at("start_sample").get<int64_t>());
         iSpeechEnd = std::max(iSpeechEnd,aSpan.at("end_sample").get<int64_t>());
         }
      bool const bOverflow = !aSpans.empty() && (iSpeechStart < iStart || iSpeechEnd > iEnd);
      auto const strText = aRecord.at("target_text").get<std::string>();
      bool const bEmpty = aRecord.at("status") == "empty";
      bool const bBlocked = !bEmpty && (aRecord.at("status") != "review" || strText.empty());
      uBlocked += bBlocked;
      uReview += !bEmpty && !bBlocked;
      Publish(aOutput / ("segment-"+std::to_string(uId)+".json"),
         {{"schemaVersion",1},{"id",uId},{"start_sample",iStart},{"end_sample",iEnd},
          {"budget_samples",iEnd-iStart},{"speech_start_sample",aSpans.empty()?json(nullptr):json(iSpeechStart)},
          {"speech_end_sample",aSpans.empty()?json(nullptr):json(iSpeechEnd)},
          {"source_overflow",bOverflow},{"target_text",strText},
          {"status",bBlocked?"blocked":bEmpty?"empty":"review"},{"source",aRecord}});
      }
   Publish(aOutput / "manifest.json",{{"schemaVersion",1},{"complete",true},
      {"sample_rate",16000},{"segment_count",uCount},{"review_segments",uReview},
      {"blocked_segments",uBlocked},{"audio_generated",false},{"translation",aManifest}});
   std::cerr << "Speech plan: " << uReview << " review; " << uBlocked << " blocked\n";
   }
}
