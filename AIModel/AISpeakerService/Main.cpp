#include "SpeakerCatalog.h"
#include <iostream>
#include <string>
#include <string_view>
#include <chrono>

namespace {
std::string Utf8(std::filesystem::path const& aPath) {
   auto const aText = aPath.u8string();
   return {aText.begin(), aText.end()};
}

void Execute(std::filesystem::path const& aRoot, std::string_view svCommand,
             std::vector<std::string> const& vecArgs) {
   auto aCatalog = adecc::ai::speaker::Load(aRoot);
   auto Require = [&](std::size_t uExpected) {
      if(vecArgs.size() != uExpected) throw std::runtime_error("Invalid argument count");
   };
   if(svCommand == "list") {
      Require(0);
      std::cout << aCatalog.dump(2) << '\n';
      return;
   }
   if(svCommand == "register") {
      Require(2);
      adecc::ai::speaker::Register(aCatalog,vecArgs[0],vecArgs[1] == "-" ? "" : vecArgs[1]);
   }
   else if(svCommand == "qualify") {
      Require(2);
      adecc::ai::speaker::Qualify(aCatalog,vecArgs[0],vecArgs[1]);
   }
   else if(svCommand == "merge") {
      Require(2);
      adecc::ai::speaker::Merge(aCatalog,vecArgs[0],vecArgs[1]);
   }
   else if(svCommand == "observe") {
      Require(4);
      adecc::ai::speaker::Observe(aCatalog,vecArgs[0],vecArgs[1],vecArgs[2],vecArgs[3]);
   }
   else {
      throw std::runtime_error("Unknown speaker operation");
   }
   if(aCatalog != adecc::ai::speaker::Load(aRoot)) {
      adecc::ai::speaker::Save(aRoot,aCatalog);
      std::cout << "Updated speaker catalog\n";
   }
   else {
      std::cout << "Reuse speaker catalog (unchanged)\n";
   }
}
}

/** \brief Verify identity, persistence and reference-deduplication invariants.
\details Uses an isolated temporary catalog and cleans it after all checks.
\throw std::exception On a failed invariant or filesystem error.
*/
void SelfTest() {
   namespace fs=std::filesystem;
   auto const aRoot=fs::temp_directory_path()/
      ("AISpeakerService-selftest-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
   if(!fs::create_directory(aRoot)) throw std::runtime_error("Cannot create isolated self-test directory");
   try {
      auto aCatalog=adecc::ai::speaker::Load(aRoot);
      adecc::ai::speaker::Register(aCatalog,"known","Known Speaker");
      adecc::ai::speaker::Register(aCatalog,"candidate","");
      adecc::ai::speaker::Register(aCatalog,"candidate","");
      if(!adecc::ai::speaker::Observe(aCatalog,"candidate","test-sha","0-3200","embedding-model-v1") ||
         adecc::ai::speaker::Observe(aCatalog,"candidate","test-sha","0-3200","embedding-model-v1"))
         throw std::runtime_error("Duplicate observation not rejected");
      adecc::ai::speaker::Merge(aCatalog,"candidate","known");
      adecc::ai::speaker::Merge(aCatalog,"candidate","known");
      adecc::ai::speaker::Qualify(aCatalog,"known","Verified Name");
      if(adecc::ai::speaker::Observe(aCatalog,"candidate","test-sha","0-3200","embedding-model-v1") ||
         !adecc::ai::speaker::Observe(aCatalog,"candidate","test-sha","3200-6400","embedding-model-v1"))
         throw std::runtime_error("Alias observation deduplication failed");
      adecc::ai::speaker::Qualify(aCatalog,"candidate","Verified Name");
      if(aCatalog.at("speakers").size()!=2 || aCatalog.at("observations").size()!=2 ||
         aCatalog.at("observations").at(0).at("speaker")!="known" ||
         aCatalog.at("observations").at(1).at("speaker")!="known" ||
         aCatalog.at("speakers").at(1).at("aliasOf")!="known")
         throw std::runtime_error("Identity or merge contract violated");
      adecc::ai::speaker::Save(aRoot,aCatalog);
      if(adecc::ai::speaker::Load(aRoot)!=aCatalog)
         throw std::runtime_error("Speaker persistence round-trip failed");
   }
   catch(...) {
      fs::remove_all(aRoot);
      throw;
   }
   fs::remove_all(aRoot);
}

int wmain(int iArgc, wchar_t* aArgv[]) {
   try {
      if(iArgc==2 && std::wstring_view(aArgv[1])==L"--self-test") {
         SelfTest();
         std::cout << "AISpeakerService self-test PASS\n";
         return 0;
      }
      if(iArgc < 3) {
         std::cerr << "Usage: AISpeakerService <catalog-root> list\n"
                   << "       AISpeakerService <catalog-root> register <speaker-id> <name|->\n"
                   << "       AISpeakerService <catalog-root> qualify <speaker-id> <verified-name>\n"
                   << "       AISpeakerService <catalog-root> merge <candidate-id> <qualified-speaker-id>\n"
                   << "       AISpeakerService <catalog-root> observe <speaker-id> <media-sha256> <sample-range> <model-id>\n";
         return 2;
      }
      std::vector<std::string> vecArgs;
      for(int iIndex=3; iIndex<iArgc; ++iIndex) vecArgs.push_back(Utf8(aArgv[iIndex]));
      Execute(aArgv[1],Utf8(aArgv[2]),vecArgs);
      return 0;
   }
   catch(std::exception const& aError) {
      std::cerr << aError.what() << '\n';
      return 1;
   }
}
