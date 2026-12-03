// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// BuildEngine Algorithm Laboratory / adecc Scholar / Shared infrastructure
// Independent technical showcase using the managed BuildEngine stack and
// adecc-core-lib; reuse and generalization of earlier routines.
// Advent of Code is referenced only; no protected source content or design
// is reproduced. Not affiliated with or endorsed by Advent of Code.
// Legal: https://adventofcode.com/2026/about
// adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md
// See AoC2026/ATTRIBUTION.md.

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
