#pragma once
#include "Assembly.h"
#include "Terminology.h"
#include <iomanip>
#include <sstream>
#include <vector>
#include <algorithm>
#include <string_view>

namespace videodubb {
/** \brief Measure PCM activity without changing the source timeline.
\details Twenty millisecond frames provide energy statistics, not speech classification.
\param aInput Completed PCM extraction.
\param aOutput New analysis directory.
\throw std::exception On invalid input or persistence failure.
*/
inline void AnalyzeAudio(fs::path const& aInput, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("complete") != true || aManifest.at("sample_rate") != 16000 ||
      aManifest.at("channels") != 1 || aManifest.at("format") != "s16le")
      throw std::runtime_error("Invalid PCM extraction");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const aAudio = ReadSegment(aInput,uId);
      std::size_t uFrames = 0;
      double flMaximum = 0;
      std::size_t uSilent = 0, uQuiet = 0;
      for(std::size_t u = 0; u < aAudio.vecSamples.size(); u += 320) {
         auto const uEnd = std::min(u+320,aAudio.vecSamples.size());
         double flSum = 0, flPeak = 0;
         for(auto v = u; v < uEnd; ++v) {
            double const fl = aAudio.vecSamples[v];
            flSum += fl*fl;
            flPeak = std::max(flPeak,std::abs(fl));
            }
         auto const flRms = std::sqrt(flSum / (uEnd-u));
         bool const bSilent = flPeak == 0;
         bool const bQuiet = flRms < 0.00316227766;
         uSilent += bSilent;
         uQuiet += bQuiet;
         ++uFrames;
         flMaximum = std::max(flMaximum,flPeak);
         }
      Publish(aOutput / ("segment-"+std::to_string(uId)+".json"),
         {{"id",uId},{"frame_count",uFrames},{"peak",flMaximum},{"silent_frames",uSilent},{"quiet_frames",uQuiet}});
      }
   Publish(aOutput / "manifest.json",{{"schemaVersion",1},{"complete",true},
      {"segment_count",uCount},{"extraction",aManifest},{"speech_classification",false}});
   }

/** \brief Reconstruct a review transcript using confirmed terminology only.
\details Model proposals are preserved separately and never silently approved.
\param aInput Completed correction directory.
\param aOutput New reconstruction directory.
\throw std::exception On inconsistent records or persistence failure.
*/
inline void Reconstruct(fs::path const& aInput, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("complete") != true) throw std::runtime_error("Incomplete correction");
   auto const uCount = aManifest.at("assembly").at("segment_count").get<std::size_t>();
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   std::ofstream aText(aOutput / "transcript.txt.partial");
   if(!aText) throw std::runtime_error("Cannot create transcript");
   std::size_t uApplied = 0, uDuplicates = 0;
   json aPrevious = json::array();
   std::size_t uTrimmed = 0;
   struct Word {
      std::string strValue;
      std::size_t uBegin;
      };
   auto Words = [](std::string const& str) {
      std::vector<Word> vec;
      auto IsWord = [](unsigned char ch) {
         return ch >= 128 || (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
            ch == '+' || ch == '#' || ch == '_';
         };
      for(std::size_t u = 0; u < str.size();) {
         if(!IsWord(static_cast<unsigned char>(str[u]))) { ++u; continue; }
         auto const uBegin = u;
         while(u < str.size() && IsWord(static_cast<unsigned char>(str[u]))) ++u;
         auto strWord = str.substr(uBegin,u-uBegin);
         for(auto& ch : strWord)
            if(ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch-'A'+'a');
         vec.push_back({std::move(strWord),uBegin});
         }
      return vec;
      };
   // Preserve the corrected technical records as provenance. Only complete
   // span boundaries are eligible for linguistic regrouping.
   std::vector<json> vecTechnical;
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const aRecord = ReadRecord(aInput / ("segment-"+std::to_string(uId)+".json"));
      auto const& aSource = aRecord.at("source");
      auto aSegment = aSource.at("segment");
      if(aRecord.at("id") != uId || aSegment.at("id") != uId)
         throw std::runtime_error("Segment mismatch");
      json aKept = json::array(), aRemoved = json::array(), aTrimmed = json::array();
      bool bBoundary = true;
      for(auto& aSpan : aSegment.at("spans")) {
         auto const strOriginal = aSpan.at("text").get<std::string>();
         auto strText = strOriginal;
         json aApplied = json::array();
         for(auto const& aEvidence : aSource.at("evidence")) {
            if(!aEvidence.value("verified",false) || !aEvidence.contains("heard") ||
               !aEvidence.contains("candidate")) continue;
            auto const strHeard = aEvidence.at("heard").get<std::string>();
            auto const strCandidate = aEvidence.at("candidate").get<std::string>();
            if(strHeard.empty() || strHeard == strCandidate) continue;
            auto Boundary = [](char ch) {
               auto const u = static_cast<unsigned char>(ch);
               return u < 128 && !((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') ||
                  (u >= '0' && u <= '9') || u == '_');
               };
            auto uPos = strText.find(strHeard);
            if(uPos == std::string::npos || strText.find(strHeard,uPos+strHeard.size()) != std::string::npos ||
               (uPos && !Boundary(strText[uPos-1])) ||
               (uPos+strHeard.size() < strText.size() && !Boundary(strText[uPos+strHeard.size()]))) continue;
            strText.replace(uPos,strHeard.size(),strCandidate);
            aApplied.push_back(aEvidence);
            ++uApplied;
            }
         auto const strNormalized=NormalizeTerminology(strText);
         if(strNormalized!=strText) {
            aApplied.push_back({{"heard",strText},{"candidate",strNormalized},{"verified",true},{"origin","terminology"}});
            strText=strNormalized;
            ++uApplied;
            }
         aSpan["original_text"] = strOriginal;
         aSpan["text"] = strText;
         aSpan["applied_terms"] = std::move(aApplied);
         auto const iStart = aSpan.at("start_sample").get<int64_t>();
         auto const iEnd = aSpan.at("end_sample").get<int64_t>();
         // Match only the leading boundary against the overlapping suffix.
         if(bBoundary && !aPrevious.empty()) {
            std::vector<std::string> vecPrior;
            json aPriorIds = json::array();
            for(auto aIt = aPrevious.rbegin(); aIt != aPrevious.rend(); ++aIt) {
               if(aIt->at("end_sample").get<int64_t>() <= iStart ||
                  aIt->at("start_sample").get<int64_t>() >= iEnd) break;
               auto const vecWords = Words(aIt->at("text").get<std::string>());
               std::vector<std::string> vecPrefix;
               for(auto const& aWord : vecWords) vecPrefix.push_back(aWord.strValue);
               vecPrior.insert(vecPrior.begin(),vecPrefix.begin(),vecPrefix.end());
               aPriorIds.push_back(aIt->at("id"));
               }
            auto const vecCurrent = Words(strText);
            auto uMatch = std::min(vecPrior.size(),vecCurrent.size());
            for(; uMatch >= 3; --uMatch) {
               bool bEqual = true;
               for(std::size_t u = 0; u < uMatch; ++u)
                  if(vecPrior[vecPrior.size()-uMatch+u] != vecCurrent[u].strValue) {
                     bEqual = false;
                     break;
                     }
               if(bEqual) break;
               }
            if(uMatch >= 3) {
               auto const uCut = uMatch == vecCurrent.size() ? strText.size() : vecCurrent[uMatch].uBegin;
               aTrimmed.push_back({{"span",aSpan.at("id")},{"prior_spans",aPriorIds},
                  {"removed_prefix",strText.substr(0,uCut)},{"matched_words",uMatch},
                  {"original_start_sample",iStart},{"original_end_sample",iEnd},
                  {"remaining_start_exact",false}});
               ++uTrimmed;
               if(uMatch == vecCurrent.size()) {
                  aRemoved.push_back(aSpan);
                  ++uDuplicates;
                  bBoundary = false;
                  continue;
                  }
               strText.erase(0,uCut);
               aSpan["text"] = strText;
               aSpan["start_sample_precision"] = "original_span_bound";
               }
            }
         bBoundary = false;
         auto Duplicate = [&](json const& aPrior) {
            return aPrior.at("text") == strText &&
               aPrior.at("start_sample").get<int64_t>() < iEnd &&
               iStart < aPrior.at("end_sample").get<int64_t>();
            };
         if(std::ranges::any_of(aPrevious,Duplicate) || std::ranges::any_of(aKept,Duplicate)) {
            aRemoved.push_back(aSpan);
            ++uDuplicates;
            }
         else {
            aKept.push_back(aSpan);
            aText << strText << '\n';
            }
         }
      aPrevious = aKept;
      aSegment["spans"] = std::move(aKept);
      vecTechnical.push_back({{"id",uId},{"trimmed_boundary_prefixes",aTrimmed},
         {"removed_overlapping_duplicates",aRemoved},{"segment",aSegment},
         {"review_proposals",aRecord.at("edits")},{"flags",aSource.at("flags")},
         {"correction_status",aRecord.at("status")}});
      }
   Publish(aOutput/"technical-provenance.json",vecTechnical);
   auto SentenceEnd=[](std::string const& strText) {
      auto const uEnd=strText.find_last_not_of(" \t\r\n\"')]");
      if(uEnd==std::string::npos) return false;
      char const ch=strText[uEnd];
      if(ch=='?' || ch=='!') return true;
      if(ch!='.') return false;
      auto const uStart=strText.find_last_of(" \t\r\n",uEnd);
      auto const svWord=std::string_view(strText).substr(
         uStart==std::string::npos?0:uStart+1,uEnd-(uStart==std::string::npos?0:uStart+1)+1);
      return svWord.size()>2 && svWord!="bzw." && svWord!="usw." &&
         svWord!="ca." && svWord!="Dr." && svWord!="Prof." &&
         svWord!="Nr." && svWord!="ggf." && svWord!="etc.";
      };
   std::size_t uOutput=0;
   json aSpans=json::array(),aOrigins=json::array();
   int64_t iStart=0,iEnd=0,iLastSpeech=0;
   bool bSentence=false;
   auto Flush=[&](int64_t iBoundary) {
      if(iBoundary<=iStart) return;
      Publish(aOutput/("segment-"+std::to_string(uOutput)+".json"),
         {{"id",uOutput},{"segment",{{"id",uOutput},{"start_sample",iStart},
            {"end_sample",iBoundary},{"spans",aSpans}}},
          {"source_segments",aOrigins},{"sentence_boundary",bSentence},
          {"speaker_id",nullptr},{"speaker_verified",false},
          {"review_proposals",json::array()},{"flags",json::array()},
          {"correction_status","review"}});
      ++uOutput;
      iStart=iBoundary;
      aSpans=json::array();
      aOrigins=json::array();
      bSentence=false;
      };
   for(auto const& aTechnical:vecTechnical) {
      auto const& aSegment=aTechnical.at("segment");
      iEnd=std::max(iEnd,aSegment.at("end_sample").get<int64_t>());
      for(auto const& aSpan:aSegment.at("spans")) {
         auto const iSpanStart=aSpan.at("start_sample").get<int64_t>();
         auto const iSpanEnd=aSpan.at("end_sample").get<int64_t>();
         // Never invent word timestamps or cut inside a transcribed span.
         if(!aSpans.empty() && bSentence && iSpanStart>=iLastSpeech &&
            (iLastSpeech-iStart>=30*16000LL ||
             (iLastSpeech-iStart>=15*16000LL && iSpanStart-iLastSpeech>=8000)))
            Flush(iLastSpeech+(iSpanStart-iLastSpeech)/2);
         if(aOrigins.empty() || aOrigins.back()!=aTechnical.at("id"))
            aOrigins.push_back(aTechnical.at("id"));
         aSpans.push_back(aSpan);
         iLastSpeech=std::max(iLastSpeech,iSpanEnd);
         bSentence=SentenceEnd(aSpan.at("text").get<std::string>());
         }
      }
   Flush(std::max(iEnd,iLastSpeech));
   aText.close();
   if(!aText) throw std::runtime_error("Transcript write failed");
   fs::rename(aOutput / "transcript.txt.partial",aOutput / "transcript.txt");
   Publish(aOutput / "manifest.json",{{"schemaVersion",1},{"complete",true},
      {"segment_count",uOutput},{"technical_segment_count",uCount},{"reconstruction_revision",4},{"segmentation","sentence-oriented-span-boundaries-v1"},{"trimmed_boundary_prefixes",uTrimmed},{"removed_overlapping_duplicates",uDuplicates},{"confirmed_edits",uApplied},{"model_proposals_applied",false},
      {"correction",aManifest}});
   }
}
