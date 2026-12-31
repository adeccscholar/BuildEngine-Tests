#pragma once
#include "Translation.h"
#include <iomanip>

namespace videodubb {
/** \brief Export UTF-8 SRT subtitles for original and synchronized speech.
\details Cue timing within each segment is estimated by text length, not word alignment.
\param aTranslation Completed translation directory.
\param aSync Completed synchronization directory.
\param aOutput New subtitle directory.
\throw std::exception On invalid timing or output failure.
*/
inline void ExportSubtitles(fs::path const& aTranslation, fs::path const& aSync, fs::path const& aOutput) {
   auto const aManifest=ReadRecord(aTranslation/"manifest.json");
   auto const aTiming=ReadRecord(aSync/"manifest.json");
   auto const uCount=aManifest.at("segment_count").get<std::size_t>();
   if(aManifest.at("complete")!=true || aTiming.at("complete")!=true ||
      !aManifest.value("coverage_complete",false) || aTiming.at("segment_count")!=uCount ||
      aTiming.at("sample_rate")!=48000) throw std::runtime_error("Incomplete subtitle inputs");
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Subtitle directory must be new");
   std::ofstream aGerman(aOutput/"subtitles-de.srt",std::ios::binary);
   std::ofstream aEnglish(aOutput/"subtitles-en.srt",std::ios::binary);
   auto Timestamp=[](int64_t iMs) {
      std::ostringstream aStream;
      aStream << std::setfill('0') << std::setw(2) << iMs/3600000 << ':'
         << std::setw(2) << iMs/60000%60 << ':' << std::setw(2) << iMs/1000%60
         << ',' << std::setw(3) << iMs%1000;
      return aStream.str();
      };
   std::size_t uGerman=0,uEnglish=0;
   int64_t iGermanEnd=0,iEnglishEnd=0;
   auto Emit=[&](std::ostream& aOut,std::size_t& uCue,int64_t& iPrior,std::string const& strText,int64_t iStart,int64_t iEnd) {
      std::istringstream aWords(strText);
      std::vector<std::string> vecLines;
      std::string strLine;
      for(std::string strWord;aWords>>strWord;) {
         if(!strLine.empty() && strLine.size()+1+strWord.size()>42) {
            vecLines.push_back(std::move(strLine)); strLine.clear();
            }
         if(!strLine.empty()) strLine+=' ';
         strLine+=strWord;
         }
      if(!strLine.empty()) vecLines.push_back(std::move(strLine));
      if(vecLines.empty()) return;
      iStart=std::max(iStart,iPrior);
      auto const uCues=(vecLines.size()+1)/2;
      if(iEnd-iStart<static_cast<int64_t>(uCues)) throw std::runtime_error("Invalid subtitle interval");
      std::size_t uTotal=0,uDone=0;
      for(auto const& str:vecLines) uTotal+=str.size();
      auto iFrom=iStart;
      for(std::size_t u=0;u<vecLines.size();u+=2) {
         uDone+=vecLines[u].size();
         if(u+1<vecLines.size()) uDone+=vecLines[u+1].size();
         auto const iTo=std::max(iFrom+1,iStart+(iEnd-iStart)*static_cast<int64_t>(uDone)/static_cast<int64_t>(uTotal));
         if(iTo>iEnd) throw std::runtime_error("Subtitle interval exhausted");
         aOut << ++uCue << '\n' << Timestamp(iFrom) << " --> " << Timestamp(iTo) << '\n' << vecLines[u] << '\n';
         if(u+1<vecLines.size()) aOut << vecLines[u+1] << '\n';
         aOut << '\n'; iFrom=iTo;
         }
      iPrior=iEnd;
      };
   for(std::size_t u=0;u<uCount;++u) {
      auto const strName="segment-"+std::to_string(u)+".json";
      auto const aText=ReadRecord(aTranslation/strName);
      auto const aSlot=ReadRecord(aSync/strName);
      if(aText.at("id")!=u || aSlot.at("id")!=u) throw std::runtime_error("Subtitle ID mismatch");
      Emit(aGerman,uGerman,iGermanEnd,aText.at("source_text").get<std::string>(),
         aText.at("start_sample").get<int64_t>()/16,aText.at("end_sample").get<int64_t>()/16);
      if(aText.at("status")=="review") {
         auto const iStart=aSlot.at("placed_start_sample").get<int64_t>();
         Emit(aEnglish,uEnglish,iEnglishEnd,aText.at("target_text").get<std::string>(),
            iStart/48,(iStart+aSlot.at("speech_samples").get<int64_t>())/48);
         }
      }
   aGerman.flush(); aEnglish.flush();
   if(!aGerman || !aEnglish) throw std::runtime_error("Subtitle write failed");
   Publish(aOutput/"manifest.json",{{"schemaVersion",1},{"complete",true},{"segment_count",0},
      {"german_cues",uGerman},{"english_cues",uEnglish},{"timing","estimated within segment"}});
   }
}
