#include "Analysis.h"
#include <iostream>
#include <string_view>

int wmain(int iArgc,wchar_t* aArgv[]) {
   try {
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
