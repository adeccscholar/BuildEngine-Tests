#include "SpeakerCatalog.h"
#include <iostream>
#include <string>
#include <string_view>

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

int wmain(int iArgc, wchar_t* aArgv[]) {
   try {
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
