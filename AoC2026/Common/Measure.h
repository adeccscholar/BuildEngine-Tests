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
#include <chrono>
#include <functional>
#include <utility>

namespace aoc {
   /// \brief Measure one invocation without rendering or reporting overhead.
   /// \tparam F Callable returning a result by value.
   /// \param aFunction Callable to measure.
   /// \returns Result and elapsed milliseconds.
   template<class F>
   auto Measure(F&& aFunction) {
      auto const aStart = std::chrono::steady_clock::now();
      auto aResult = std::invoke(std::forward<F>(aFunction));
      auto const aEnd = std::chrono::steady_clock::now();
      return std::pair{std::move(aResult),
         std::chrono::duration<double,std::milli>(aEnd-aStart).count()};
      }
   }
