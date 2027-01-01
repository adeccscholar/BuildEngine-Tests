#include "Analysis.h"
#include <iostream>
#include <string_view>
#include <chrono>
#include <vector>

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
