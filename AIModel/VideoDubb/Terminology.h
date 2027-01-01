#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <sstream>
#include <cctype>
#include <initializer_list>
#include <utility>

namespace videodubb {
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
               {"Cash","Cache"},{"cash","cache"},{"CIMEG","CMake"},{"CMEG","CMake"},
               {"Puki XML","pugixml"},{"GNU-Meg","GNU Make"},{"Bildengine","BuildEngine"},
               {"Build engine","BuildEngine"},{"Build Engine","BuildEngine"},{"build engine","BuildEngine"},
               {"M-Pagadero","Embarcadero"},{"Include-Fade","Include-Pfade"}})
               Replace(svFrom,svTo);
            }
         return strText;
         }
}
