#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <sstream>
#include <cctype>
#include <initializer_list>
#include <utility>

namespace videodubb {
/// \brief Preferred spelling hints for German technical speech recognition.
inline constexpr char szGermanTechnicalPrompt[] =
   "Technischer Vortrag: C++Builder, Embarcadero, BuildEngine, adecc Scholar, DeckKernel, "
   "Clang, LLVM, GCC, GNU Make, Borland Make, MinGW, CMake, Ninja, GetIt, NuGet, vcpkg, "
   "CRA, NIS2, SBOM, CVE, SHA, Winres, Graphviz, ImGui, DNG, PNG, TAO, ACE, bzip2, "
   "raylib, Leptonica, Adobe Anti-Grain Geometry, Khronos Vulkan Loader, "
   "Alisdair Meredith, JT, Mangling, Executable, MIT licensing.";

inline std::string NormalizeTerminology(std::string strText) {
         std::istringstream aWords(strText);
         std::vector<std::string> vecWords;
         for(std::string strWord; aWords>>strWord;) {
            for(auto& ch:strWord) if(ch>='A' && ch<='Z') ch+= 'a'-'A';
            vecWords.push_back(strWord);
            }
         bool bTechnical=false;
         for(auto const& strWord:vecWords)
            if(strWord=="cache" || strWord=="buildengine" || strWord=="build" || strWord=="download" ||
               strWord=="paket" || strWord=="pakete" || strWord=="speicher" || strWord=="dateien" ||
               strWord=="compiler" || strWord=="package" || strWord=="memory" || strWord=="bibliotheken" ||
               strWord=="libraries" || strWord=="cmake" || strWord=="repository") bTechnical=true;
         auto IsWord=[](unsigned char ch) { return ch>=128 || std::isalnum(ch) || ch=='_'; };
         auto Replace=[&](std::string_view svFrom,std::string_view svTo) {
            for(std::size_t u=0;(u=strText.find(svFrom,u))!=std::string::npos;) {
               if((u && IsWord(strText[u-1])) || (u+svFrom.size()<strText.size() && IsWord(strText[u+svFrom.size()]))) {
                  u+=svFrom.size(); continue;
                  }
               strText.replace(u,svFrom.size(),svTo); u+=svTo.size();
               }
            };
         for(auto const& [svFrom,svTo]:std::initializer_list<std::pair<std::string_view,std::string_view>>{
            {"Gettet","GetIt"},
            {"C-Lenken","Clang"},
            {"C-Leng","Clang"},
            {"C-Lang","Clang"},
            {"CIMEG","CMake"},
            {"Zimek","CMake"},
            {"GNUMEG","GNU Make"},
            {"GNU-Meg","GNU Make"},
            {"Borland-Meg","Borland Make"},
            {"Ming-Way","MinGW"},
            {"Mink-Way","MinGW"},
            {"Mink-W-artige","MinGW-artige"},
            {"C++ Bilder","C++Builder"},
            {"C++-Böder","C++Builder"},
            {"C++-Bild","C++Builder"},
            {"Usahn-Stück","Husarenstück"},
            {"MIT-Leistungs","MIT licensing"},
            {"Bildarchitekturen","Build-Architekturen"},
            {"WinRest","Winres"},
            {"SR-Key","SHA-Key"},
            {"Mengling","Mangling"},
            {"Mengenling","Mangling"},
            {"Graphis","Graphviz"},
            {"Exeggutable","Executable"},
            {"Bild-Tools-Datei","Build-Tools-Datei"},
            {"Bildengine","BuildEngine"},
            {"Bild-Engine","BuildEngine"},
            {"Adobe Antiqueren-Gematrie","Adobe Anti-Grain Geometry"},
            {"BZIP 2","bzip2"},
            {"Relip","raylib"},
            {"Kronos Vulkan Loder","Khronos Vulkan Loader"},
            {"Lektoniker","Leptonica"},
            {"VCBKG","vcpkg"},
            {"Alistair Merides","Alisdair Meredith"},
            {"Bild-Skript","Build-Skript"},
            {"Zoom-Fernsehktum","zum Fernsehturm"},
            {"die Parallelbibliotheken übersetzen","die parallel Bibliotheken übersetzen"},
            {"ausgewachsener Ziel","ausgewachsener Clang"},
            {"Zielen-Bibliothek","Clang-Bibliothek"},
            {"von reinen Zielen","von reinen Clang"},
            {"Ziellängen","Clang"},
            {"Mark K","CRA"},
            {"Zielleng","Clang"},{"C-link","Clang"},{"ADEC","adecc"},{"Puki-XML","pugixml"},{"C-Make","CMake"},{"Brodly","Brotli"},{"Z-Lib","zlib"},{"Lib-Archiv","libarchive"},{"Get-It","GetIt"},{"M-Pagadero","Embarcadero"},{"C++ Builder","C++Builder"},{"C++-Bilder","C++Builder"},{"CIMIC","CMake"},
            {"Empagadero","Embarcadero"},{"Adek-Schular","adecc Scholar"},{"Deck-Körnel","DeckKernel"},
            {"Adecc Scholar","adecc Scholar"},{"ADECC Scholar","adecc Scholar"},{"adecc scholar","adecc Scholar"},
            {"AdeccScholar","adeccScholar"},{"ADECCScholar","adeccScholar"},
            {"Deck Kernel","DeckKernel"},{"Deck kernel","DeckKernel"},{"deck kernel","DeckKernel"},{"Deck-Kernel","DeckKernel"},{"Deckkernel","DeckKernel"},
            {"Adecc","adecc"},{"ADECC","adecc"},
            {"1TBB","oneTBB"},{"OneTBB","oneTBB"},{"One TBB","oneTBB"},{"S-BOM","SBOM"},{"S-Bomb","SBOM"}})
            Replace(svFrom,svTo);
         if(bTechnical) {
            for(auto const& [svFrom,svTo]:std::initializer_list<std::pair<std::string_view,std::string_view>>{
               {"Meg","Make"},{"Nougat","NuGet"},{"TAU","TAO"},{"Cash","Cache"},{"cash","cache"},{"CIMEG","CMake"},{"CMEG","CMake"},
               {"Puki XML","pugixml"},{"GNU-Meg","GNU Make"},{"Bildengine","BuildEngine"},
               {"Build engine","BuildEngine"},{"Build Engine","BuildEngine"},{"build engine","BuildEngine"},
               {"M-Pagadero","Embarcadero"},{"Include-Fade","Include-Pfade"}})
               Replace(svFrom,svTo);
            }
         return strText;
         }
}
