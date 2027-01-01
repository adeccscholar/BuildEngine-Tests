#include "Analysis.h"
#include <iostream>
#include <string_view>
#include <chrono>
#include <vector>
#include <ranges>
#include <algorithm>

/** \brief Exercise deterministic acoustic boundaries and idempotent media preparation.
\details Creates synthetic PCM and checks repeated analysis, WAV creation,
source import, and acoustic trim-plan generation without model inference.
\throw std::exception On failed assertions or filesystem errors.
*/
void SelfTest() {
   namespace fs=std::filesystem;
   namespace prep=videodubb::preparation;
   auto const aRoot=fs::temp_directory_path()/
      ("AISpeakerAnalysis-selftest-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
   if(!fs::create_directory(aRoot)) throw std::runtime_error("Cannot create isolated self-test directory");
   try {
      auto const aPCM=aRoot/"01-pcm";
      fs::create_directory(aPCM);
      std::vector<int16_t> vecSamples(64000,0);
      for(std::size_t u=16000;u<32000;++u) vecSamples[u]=4000;
      for(std::size_t u=48000;u<64000;++u) vecSamples[u]=4000;
      std::ofstream aFile(aPCM/"segment-0.pcm",std::ios::binary);
      aFile.write(reinterpret_cast<char const*>(vecSamples.data()),
         static_cast<std::streamsize>(vecSamples.size()*sizeof(int16_t)));
      aFile.close();
      if(!aFile) throw std::runtime_error("Synthetic PCM write failed");
      prep::Publish(aPCM/"segment-0.pcm.json",
         {{"id",0},{"start_sample",0},{"end_sample",64000},{"sample_count",64000}});
      prep::Publish(aPCM/"manifest.json",
         {{"schemaVersion",1},{"complete",true},{"segment_count",1},
          {"sample_rate",16000},{"channels",1},{"format","s16le"}});
      auto const aOutput=aRoot/"analysis.json";
      adecc::ai::speaker_analysis::AnalyzeTo(aPCM,aOutput);
      adecc::ai::speaker_analysis::AnalyzeTo(aPCM,aOutput);
      auto const aResult=prep::Load(aOutput);
      if(aResult.at("candidate_intervals").size()!=2 ||
         !aResult.at("candidate_intervals").at(0).at("speaker_id").is_null() ||
         aResult.at("candidate_intervals").at(0).at("start_sample")!=16000 ||
         aResult.at("candidate_intervals").at(1).at("start_sample")!=48000)
         throw std::runtime_error("Acoustic activity detector produced invalid intervals");
      auto const aWave=aRoot/"02-audio.wav";
      prep::ExportWave(aPCM,aWave);
      prep::ExportWave(aPCM,aWave);
      if(fs::file_size(aWave)!=44+64000*2)
         throw std::runtime_error("WAV header or sample count mismatch");
      // A trimmed MP4 may have audio that starts after presentation zero.
      // Its WAV must retain that leading silence and the exact video endpoint.
      auto const aDelayedPCM=aRoot/"delayed-pcm";
      fs::create_directory(aDelayedPCM);
      fs::copy_file(aPCM/"segment-0.pcm",aDelayedPCM/"segment-0.pcm");
      prep::Publish(aDelayedPCM/"segment-0.pcm.json",
         {{"id",0},{"start_sample",8000},{"end_sample",72000},{"sample_count",64000}});
      prep::Publish(aDelayedPCM/"manifest.json",
         {{"schemaVersion",1},{"complete",true},{"segment_count",1},
          {"sample_rate",16000},{"channels",1},{"format","s16le"}});
      auto const aSynced=aRoot/"sync.wav";
      prep::ExportWave(aDelayedPCM,aSynced,80000);
      prep::ExportWave(aDelayedPCM,aSynced,80000);
      if(fs::file_size(aSynced)!=44+80000*2)
         throw std::runtime_error("Synchronized WAV length differs from MP4");
      std::ifstream aSyncedInput(aSynced,std::ios::binary);
      aSyncedInput.seekg(44,std::ios::beg);
      std::vector<char> vecSilence(8000*2);
      aSyncedInput.read(vecSilence.data(),static_cast<std::streamsize>(vecSilence.size()));
      if(!aSyncedInput || !std::ranges::all_of(vecSilence,[](char ch){return ch==0;}))
         throw std::runtime_error("Video zero-point silence not preserved");
      aSyncedInput.seekg(44+72000*2,std::ios::beg);
      aSyncedInput.read(vecSilence.data(),static_cast<std::streamsize>(vecSilence.size()));
      if(!aSyncedInput || !std::ranges::all_of(vecSilence,[](char ch){return ch==0;}))
         throw std::runtime_error("Video end-point silence not preserved");
      auto const aImported=aRoot/"00-source"/"source.wav";
      prep::Import(aWave,aImported);
      prep::Import(aWave,aImported);
      if(prep::Fingerprint(aImported)!=prep::Fingerprint(aWave))
         throw std::runtime_error("Imported WAV content differs");
      auto const aPlan=aRoot/"03-trim-plan.json";
      prep::PlanTrim(aPCM,aPlan);
      prep::PlanTrim(aPCM,aPlan);
      if(prep::Load(aPlan).at("first_active_sample")!=16000 ||
         prep::Load(aPlan).at("trim_start_sample")!=0)
         throw std::runtime_error("Five-second trim margin not respected");
   }
   catch(...) {
      fs::remove_all(aRoot);
      throw;
   }
   fs::remove_all(aRoot);
}

int wmain(int iArgc,wchar_t* aArgv[]) {
   try {
      if(iArgc==2 && std::wstring_view(aArgv[1])==L"--self-test") {
         SelfTest();
         std::cout << "AISpeakerAnalysis self-test PASS\n";
         return 0;
      }
      if(iArgc!=4 || std::wstring_view(aArgv[1])!=L"analyze") {
         std::cerr << "Usage: AISpeakerAnalysis analyze <pcm-directory> <analysis.json>\n";
         return 2;
      }
      adecc::ai::speaker_analysis::AnalyzeTo(aArgv[2],aArgv[3]);
      std::cout << "Acoustic analysis complete or reused; speaker identification NOT qualified\n";
      return 0;
   }
   catch(std::exception const& aError) {
      std::cerr << aError.what() << '\n';
      return 1;
   }
}
