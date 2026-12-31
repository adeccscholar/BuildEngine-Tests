#pragma once
#include "Subtitles.h"
#include <array>

namespace videodubb {
/** \brief Collect publication artifacts in one directory.
\details Copies completed stage outputs without changing their content.
\param aRoot Production workspace.
\throw std::exception On incomplete coverage or missing artifacts.
*/
inline void PublishProduction(fs::path const& aRoot) {
   auto const aTranslation=ReadRecord(aRoot/"07-translation"/"manifest.json");
   if(aTranslation.at("complete")!=true || !aTranslation.value("coverage_complete",false))
      throw std::runtime_error("Incomplete translation coverage");
   for(auto const* szStage:{"10-synchronization","11-video","12-subtitles"})
      if(ReadRecord(aRoot/szStage/"manifest.json").at("complete")!=true)
         throw std::runtime_error("Incomplete publication stage");
   std::array<std::pair<fs::path,fs::path>,6> const arrFiles {{
      {"11-video/lecture-multilingual.mp4","lecture-multilingual.mp4"},
      {"10-synchronization/english.m4a","english.m4a"},
      {"07-translation/manuscript-de.txt","manuscript-de.txt"},
      {"07-translation/manuscript-en.txt","manuscript-en.txt"},
      {"12-subtitles/subtitles-de.srt","subtitles-de.srt"},
      {"12-subtitles/subtitles-en.srt","subtitles-en.srt"}
      }};
   auto const aOutput=aRoot/"production";
   auto const aStaging=aRoot/"production.partial";
   if(fs::exists(aOutput)) {
      auto const aManifest=ReadRecord(aOutput/"manifest.json");
      if(aManifest.at("complete")!=true || aManifest.at("translation")!=aTranslation)
         throw std::runtime_error("Existing production differs; archive it before publishing");
      for(auto const& [aSource,aTarget]:arrFiles)
         if(!fs::is_regular_file(aRoot/aSource) || !fs::is_regular_file(aOutput/aTarget) ||
            fs::file_size(aRoot/aSource)!=fs::file_size(aOutput/aTarget))
            throw std::runtime_error("Existing production file missing or size changed");
      return;
      }
   for(auto const& [aSource,aTarget]:arrFiles)
      if(!fs::is_regular_file(aRoot/aSource) || fs::file_size(aRoot/aSource)==0)
         throw std::runtime_error("Missing or empty publication artifact: "+aSource.string());
   if(!fs::create_directory(aStaging))
      throw std::runtime_error("Incomplete production staging; archive or remove production.partial");
   json aFiles=json::array();
   for(auto const& [aSource,aTarget]:arrFiles) {
      fs::copy_file(aRoot/aSource,aStaging/aTarget);
      if(fs::file_size(aRoot/aSource)!=fs::file_size(aStaging/aTarget))
         throw std::runtime_error("Publication copy size mismatch");
      aFiles.push_back({{"file",aTarget.string()},{"bytes",fs::file_size(aStaging/aTarget)}});
      }
   Publish(aStaging/"manifest.json",{{"schemaVersion",1},{"complete",true},
      {"files",aFiles},{"translation",aTranslation},{"subtitle_timing","estimated within segment"}});
   fs::rename(aStaging,aOutput);
   }
}
