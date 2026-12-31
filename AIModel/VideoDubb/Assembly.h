#pragma once
#include "Transcription.h"
#include "../knowledge/KnowledgeSelection.h"
#include <set>
#include <tuple>

/** \brief Assemble immutable transcription checkpoints.
\details Retains every span and reports temporal overlap and repeated segment text.
No inferred corrections or deletions are performed.
\param aInput Completed transcription directory.
\param aOutput New assembly directory.
\param aKnowledge Installed knowledge directory.
\throw std::exception On invalid input or persistence failure.
*/
namespace videodubb {
inline void Assemble(fs::path const& aInput, fs::path const& aOutput, fs::path const& aKnowledge) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("schemaVersion") != 1 || aManifest.at("complete") != true)
      throw std::runtime_error("Incomplete transcription");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   auto const aShared = adecc::knowledge::Load(aKnowledge / "technical-seed.json");
   auto const aInitial = adecc::knowledge::Load(aKnowledge / "initial-terminology.json");
   if(!uCount) throw std::runtime_error("Empty transcription");
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   std::ofstream aText(aOutput / "transcript.txt.partial");
   if(!aText) throw std::runtime_error("Cannot create transcript");
   std::set<std::string> aIds;
   std::string strPrevious;
   int64_t iPreviousEnd = 0;
   bool bPrevious = false;
   std::size_t uOverlaps = 0, uRepeats = 0, uSpans = 0;
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto aSegment = ReadRecord(aInput / ("segment-" + std::to_string(uId) + ".json"));
      if(aSegment.at("id") != uId) throw std::runtime_error("Segment ID mismatch");
      auto const iCoreStart = aSegment.at("start_sample").get<int64_t>();
      auto const iCoreEnd = aSegment.at("end_sample").get<int64_t>();
      if(iCoreEnd <= iCoreStart) throw std::runtime_error("Invalid segment interval");
      auto& aSpans = aSegment.at("spans");
      if(!aSpans.is_array()) throw std::runtime_error("Invalid spans");
      std::stable_sort(aSpans.begin(), aSpans.end(), [](json const& a, json const& b) {
         return a.at("start_sample").get<int64_t>() < b.at("start_sample").get<int64_t>();
         });
      std::string strText;
      json aFlags = json::array();
      for(auto const& aSpan : aSpans) {
         auto const strId = aSpan.at("id").get<std::string>();
         auto const iStart = aSpan.at("start_sample").get<int64_t>();
         auto const iEnd = aSpan.at("end_sample").get<int64_t>();
         if(!aIds.insert(strId).second || iEnd <= iStart)
            throw std::runtime_error("Invalid or duplicate span");
         if(bPrevious && iStart < iPreviousEnd) {
            ++uOverlaps;
            aFlags.push_back({{"kind","temporal_overlap"},{"span",strId},{"samples",iPreviousEnd-iStart}});
            }
         iPreviousEnd = iEnd;
         bPrevious = true;
         ++uSpans;
         if(!strText.empty()) strText += ' ';
         strText += aSpan.at("text").get<std::string>();
         }
      auto const strNormalized = adecc::knowledge::Normalize(strText);
      if(!strNormalized.empty() && strNormalized == strPrevious) {
         ++uRepeats;
         aFlags.push_back({{"kind","repeated_segment_text"},{"previous_segment",uId-1}});
         }
      strPrevious = strNormalized;
      aText << strText << '\n';
      auto aEvidence = adecc::knowledge::Select(aShared,aInitial,strText,"",60,16384);
      json aFiltered = json::array();
      for(auto const& aEntry : aEvidence) {
         auto const strDomain = aEntry.value("domain",std::string{});
         if(strDomain != "mtg") aFiltered.push_back(aEntry);
         }
      aEvidence = std::move(aFiltered);
      Publish(aOutput / ("segment-" + std::to_string(uId) + ".json"),
         {{"schemaVersion",1},{"segment",std::move(aSegment)},{"flags",std::move(aFlags)},
          {"evidence",std::move(aEvidence)}});
      }
   aText.close();
   if(!aText) throw std::runtime_error("Transcript write failed");
   fs::rename(aOutput / "transcript.txt.partial", aOutput / "transcript.txt");
   Publish(aOutput / "manifest.json", {{"schemaVersion",1},{"complete",true},
      {"transcription",aManifest},{"segment_count",uCount},{"span_count",uSpans},
      {"overlap_count",uOverlaps},{"repeated_segment_count",uRepeats},
      {"knowledge_directory",aKnowledge.string()},{"correction_applied",false}});
   }
}
