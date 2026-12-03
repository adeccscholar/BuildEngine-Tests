#pragma once
#include <file_range.h>
#include <filesystem>
#include <string_view>
#include <vector>
#include <adecc/cpp_domain/text_blocks.h>

namespace aoc {
   /// \brief Own a file buffer and expose stable borrowed text.
   /// \details Copying and moving are disabled to preserve view lifetimes.
   class Input {
      adecc::FileLineRangeView<true,true> aFile;
   public:
      explicit Input(std::filesystem::path const& aPath) : aFile(aPath) {}
      Input(Input const&) = delete;
      Input& operator=(Input const&) = delete;
      /// \brief Borrow the immutable whole-file buffer.
      /// \returns A view valid for the lifetime of this input.
      std::string_view Buffer() const& noexcept { return aFile.buffer(); }
      std::string_view Buffer() const&& = delete;

      /// \brief Materialize line views only when explicitly requested.
      /// \returns Ordered line views borrowing the owned buffer.
      std::vector<std::string_view> Lines() const& {
         std::vector<std::string_view> vecLines;
         adecc::domain::ForEachLine(Buffer(),[&](std::string_view svLine) {
            vecLines.push_back(svLine);
            });
         return vecLines;
         }
      std::vector<std::string_view> Lines() const&& = delete;
      };
   }
