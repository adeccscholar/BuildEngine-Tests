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
         json aLocal=json::array();
         for(auto const& aEdit:aRecord.value("local_edits",json::array()))
            if(aEdit.at("id")==aSpan.at("id") && aEdit.value("model_validated",false)) aLocal.push_back(aEdit);
         std::sort(aLocal.begin(),aLocal.end(),[](json const& a,json const& b) {
            return a.at("offset").get<std::size_t>()>b.at("offset").get<std::size_t>();
            });
         std::size_t uLimit=strOriginal.size();
         for(auto const& aEdit:aLocal) {
            auto const uPos=aEdit.at("offset").get<std::size_t>();
            auto const strFrom=aEdit.at("original").get<std::string>();
            if(uPos>uLimit || strFrom.size()>uLimit-uPos || strText.substr(uPos,strFrom.size())!=strFrom)
               throw std::runtime_error("Invalid local correction provenance");
            strText.replace(uPos,strFrom.size(),aEdit.at("replacement").get<std::string>());
            uLimit=uPos;
            }
         aSpan["local_edits"]=aLocal;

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
   // Export the immutable German reference before any target-language work.
   json aTimeline=json::array();
   std::ofstream aSrt(aOutput/"subtitles-de.srt",std::ios::binary);
   std::ofstream aVtt(aOutput/"subtitles-de.vtt",std::ios::binary);
   std::ofstream aManuscript(aOutput/"manuscript-de.txt",std::ios::binary);
   aVtt << "WEBVTT\n\n";
   auto Timestamp=[](int64_t iSample,char chSeparator) {
      auto const iMs=iSample/16;
      std::ostringstream aStream;
      aStream << std::setfill('0') << std::setw(2) << iMs/3600000 << ':'
         << std::setw(2) << iMs/60000%60 << ':' << std::setw(2) << iMs/1000%60
         << chSeparator << std::setw(3) << iMs%1000;
      return aStream.str();
      };
   std::size_t uCue=0;
   int64_t iPrior=0,iSentenceStart=-1,iSentenceEnd=0;
   json aIssues=json::array(),aReferences=json::array();
   std::string strSentence;
   auto EmitSentence=[&](bool bComplete) {
      auto const uFirst=strSentence.find_first_not_of(" \t\r\n");
      if(uFirst==std::string::npos) { strSentence.clear(); aReferences=json::array(); iSentenceStart=-1; return; }
      auto const strText=strSentence.substr(uFirst,strSentence.find_last_not_of(" \t\r\n")-uFirst+1);
      auto const iFrom=iSentenceStart,iTo=iSentenceEnd;
      aTimeline.push_back({{"id",uCue},{"start_sample",iFrom},{"end_sample",iTo},
         {"text",strText},{"source_spans",aReferences},{"speaker_id",nullptr},
         {"sentence_complete",bComplete},{"timing_precision","whisper_token_or_span"}});
      aManuscript << strText << '\n';
      if(iFrom<iPrior || iTo<=iFrom || iFrom<0)
         aIssues.push_back({{"sentence_id",uCue},{"kind","invalid_or_overlapping_cue"}});
      else {
         aSrt << uCue+1 << '\n' << Timestamp(iFrom,',') << " --> " << Timestamp(iTo,',') << '\n' << strText << "\n\n";
         aVtt << Timestamp(iFrom,'.') << " --> " << Timestamp(iTo,'.') << '\n' << strText << "\n\n";
         }
      ++uCue; iPrior=std::max(iPrior,iTo);
      strSentence.clear(); aReferences=json::array(); iSentenceStart=-1;
      };
   for(std::size_t u=0;u<uOutput;++u) {
      auto const aRecord=ReadRecord(aOutput/("segment-"+std::to_string(u)+".json"));
      for(auto const& aSpan:aRecord.at("segment").at("spans")) {
         auto const strText=aSpan.at("text").get<std::string>();
         auto const iFrom=aSpan.at("start_sample").get<int64_t>();
         auto const iTo=aSpan.at("end_sample").get<int64_t>();
         // Match sentence punctuation in corrected text to original token punctuation.
         std::vector<int64_t> vecEnds;
         std::string strRaw;
         for(auto const& aToken:aSpan.value("tokens",json::array())) {
            auto const strToken=aToken.at("text").get<std::string>();
            for(char ch:strToken) {
               strRaw+=ch;
               if((ch=='.'||ch=='!'||ch=='?') && SentenceEnd(strRaw) &&
                  aToken.at("end_sample").is_number_integer())
                  vecEnds.push_back(aToken.at("end_sample").get<int64_t>());
               }
            }
         std::vector<std::size_t> vecCuts;
         for(std::size_t v=0;v<strText.size();++v)
            if((strText[v]=='.'||strText[v]=='!'||strText[v]=='?') &&
               (v+1==strText.size() || std::isspace(static_cast<unsigned char>(strText[v+1]))) &&
               SentenceEnd(strText.substr(0,v+1))) vecCuts.push_back(v+1);
         bool const bAligned=vecCuts.size()==vecEnds.size();
         if(!bAligned && !vecCuts.empty())
            aIssues.push_back({{"span_id",aSpan.at("id")},{"kind","sentence_token_alignment_unresolved"}});
         std::size_t uOffset=0;
         int64_t iPartStart=iFrom;
         auto Append=[&](std::size_t uEnd,int64_t iEnd) {
            auto const strPart=strText.substr(uOffset,uEnd-uOffset);
            if(strPart.find_first_not_of(" \t\r\n")!=std::string::npos) {
               if(iSentenceStart<0) iSentenceStart=iPartStart;
               if(!strSentence.empty() && !std::isspace(static_cast<unsigned char>(strPart.front()))) strSentence+=' ';
               strSentence+=strPart;
               iSentenceEnd=iEnd;
               aReferences.push_back(aSpan.at("id"));
               }
            uOffset=uEnd; iPartStart=iEnd;
            };
         if(bAligned) for(std::size_t v=0;v<vecCuts.size();++v) {
            Append(vecCuts[v],std::clamp(vecEnds[v],iPartStart,iTo));
            EmitSentence(true);
            }
         if(uOffset<strText.size()) Append(strText.size(),iTo);
         if(!bAligned && SentenceEnd(strText)) EmitSentence(true);
         }
      }
   EmitSentence(false);
   aSrt.close(); aVtt.close(); aManuscript.close();
   if(!aSrt || !aVtt || !aManuscript) throw std::runtime_error("German reference export failed");
   Publish(aOutput/"transcript-de.json",{{"schemaVersion",1},{"language","de"},
      {"sample_rate",16000},{"timeline","canonical-trimmed-audio"},{"sentences",aTimeline},{"cues",aTimeline},
      {"issues",aIssues},{"timing_valid",aIssues.empty()},{"speaker_identification_qualified",false}});

   aText.close();
   if(!aText) throw std::runtime_error("Transcript write failed");
   fs::rename(aOutput / "transcript.txt.partial",aOutput / "transcript.txt");
   Publish(aOutput / "manifest.json",{{"schemaVersion",1},{"complete",true},
      {"segment_count",uOutput},{"technical_segment_count",uCount},{"reconstruction_revision",7},{"terminology_rules",aTerminologyRules},{"segmentation","sentence-oriented-span-boundaries-v1"},{"trimmed_boundary_prefixes",uTrimmed},{"removed_overlapping_duplicates",uDuplicates},{"confirmed_edits",uApplied},{"model_proposals_applied",true},
      {"correction",aManifest}});
   }
}
