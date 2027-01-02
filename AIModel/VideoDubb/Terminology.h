#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <sstream>
#include <cctype>
#include <initializer_list>
#include <utility>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace videodubb {
/// \brief Preferred spelling hints for German technical speech recognition.
inline constexpr char szGermanTechnicalPrompt[] =
   "Technischer Vortrag: C++Builder, Embarcadero, BuildEngine, adecc Scholar, DeckKernel, "
   "Clang, LLVM, GCC, GNU Make, Borland Make, MinGW, CMake, Ninja, GetIt, NuGet, vcpkg, "
   "CRA, NIS2, SBOM, CVE, SHA, Winres, Graphviz, ImGui, DNG, PNG, TAO, ACE, bzip2, "
   "raylib, Leptonica, Adobe Anti-Grain Geometry, Khronos Vulkan Loader, "
   "Alisdair Meredith, JT, Mangling, Executable, MIT licensing.";

inline nlohmann::json aTerminologyRules;

inline void LoadTerminologyRules(std::filesystem::path const& aPath) {
   std::ifstream aInput(aPath);
   if(!aInput) throw std::runtime_error("Cannot open terminology rules");
   auto aRules=nlohmann::json::parse(aInput);
   if(aRules.at("schemaVersion")!=1 || !aRules.at("rules").is_array() ||
      !aRules.at("technical_context").is_array())
      throw std::runtime_error("Invalid terminology rules schema");
   for(auto const& aWord:aRules.at("technical_context"))
      if(!aWord.is_string()) throw std::runtime_error("Invalid terminology context");
   for(auto const& aRule:aRules.at("rules")) {
      if(aRule.at("from").get<std::string>().empty() ||
         !aRule.at("to").is_string() || !aRule.at("technical_only").is_boolean())
         throw std::runtime_error("Invalid terminology replacement");
      }
   aTerminologyRules=std::move(aRules);
   }

inline std::string NormalizeTerminology(std::string strText) {
         std::istringstream aWords(strText);
         std::vector<std::string> vecWords;
         for(std::string strWord; aWords>>strWord;) {
            for(auto& ch:strWord) if(ch>='A' && ch<='Z') ch+= 'a'-'A';
            vecWords.push_back(strWord);
            }
         bool bTechnical=false;
         for(auto const& strWord:vecWords)
            for(auto const& aWord:aTerminologyRules.at("technical_context"))
               if(aWord.get<std::string>()==strWord) bTechnical=true;
         auto IsWord=[](unsigned char ch) { return ch>=128 || std::isalnum(ch) || ch=='_'; };
         auto Replace=[&](std::string_view svFrom,std::string_view svTo) {
            for(std::size_t u=0;(u=strText.find(svFrom,u))!=std::string::npos;) {
               if((u && IsWord(strText[u-1])) || (u+svFrom.size()<strText.size() && IsWord(strText[u+svFrom.size()]))) {
                  u+=svFrom.size(); continue;
                  }
               strText.replace(u,svFrom.size(),svTo); u+=svTo.size();
               }
            };
         for(auto const& aRule:aTerminologyRules.at("rules"))
            if(!aRule.at("technical_only").get<bool>() || bTechnical)
               Replace(aRule.at("from").get<std::string>(),aRule.at("to").get<std::string>());
         return strText;
         }
}
