#pragma once
#include <file_range.h>
#include <filesystem>
#include <string_view>
#include <vector>

namespace aoc {
   /// \brief Own a file buffer and expose stable, indexable line views.
   /// \details Copying and moving are disabled to preserve view lifetimes.
   class Input {
      adecc::FileLineRangeView<true,true> aFile;
      std::vector<std::string_view> vecLines;
   public:
      explicit Input(std::filesystem::path const& aPath) : aFile(aPath) {
         for(std::string_view svLine : aFile) vecLines.push_back(svLine);
         }
      Input(Input const&) = delete;
      Input& operator=(Input const&) = delete;
      std::vector<std::string_view> const& Lines() const& noexcept { return vecLines; }
      std::vector<std::string_view> const& Lines() const&& = delete;
      };
   }
