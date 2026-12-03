// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// 
// BuildEngine Algorithm Laboratory / adecc Scholar / Day 1
// Independent educational and technical showcase of BuildEngine and adecc-core-lib.
// External Advent of Code puzzle references demonstrate the managed native C++ stack,
// mathematical algorithms, performance, reusable architecture and visualization.
// Routines from previous years are reused and generalized where appropriate.
// Advent of Code is a registered trademark in the United States. Its original content,
// design elements, language, styles and concept are protected. This independent project
// only references individual puzzles; no original descriptions, supplied examples,
// personal inputs or protected design elements are reproduced or redistributed.
// Not affiliated with, sponsored by or endorsed by Advent of Code.
// Source: https://adventofcode.com/2026/day/1
// Legal: https://adventofcode.com/2026/about
// 
// Direct showcase component credits (not a complete binary dependency closure):
// adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
// Boost.Unordered 1.92.0 | Boost community | BSL-1.0
// oneTBB 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0
// Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

#pragma once
#include "ParallelSolver.h"
#include <optional>
#include <string>
#include <format>

namespace aoc::day1 {
   /**
   \brief Select the least frequent IDs from a complete descending ranking.
   \details Reject a tie at the third/fourth boundary. Order selected ties by ID.
   \param aRanked Complete frequency ranking.
   \returns Three least frequent IDs and checked product.
   \throw std::invalid_argument Too few IDs or ambiguous boundary.
   \throw std::overflow_error Unrepresentable product.
   */
   inline TopResult Least(std::span<Entry const> aRanked) {
      if(aRanked.size()<3) throw std::invalid_argument("Fewer than three IDs");
      std::array<Entry,4> arrLowest{};
      auto const uCount=std::min<std::size_t>(4,aRanked.size());
      for(std::size_t uI=0;uI<uCount;++uI)
         arrLowest[uI]=aRanked[aRanked.size()-1-uI];
      std::ranges::sort(std::span(arrLowest).first(uCount),[](Entry const& a,Entry const& b) {
         return a.uCount!=b.uCount ? a.uCount<b.uCount : a.uId<b.uId;
         });
      return FinishTop(std::span(arrLowest).first(uCount));
      }

   /** \brief Independent second-part result or explicit failure diagnostic. */
   struct LeastAnswer {
      std::optional<TopResult> optResult;
      std::string strError;
      };

   inline LeastAnswer EvaluateLeast(Result const& aResult) {
      try {return {Least(aResult.vecRanked),{}};}
      catch(std::invalid_argument const& aError) {return {{},aError.what()};}
      catch(std::overflow_error const& aError) {return {{},aError.what()};}
      }

   /** \brief Independently generated six-category holiday fixture. */
   inline std::string HolidayFixture() {
      std::string strText;
      constexpr std::array<Entry,6> arrEntries{{{11,9},{23,7},{37,5},{41,3},{59,2},{71,1}}};
      for(auto const& aEntry:arrEntries)
         for(Frequency uI=0;uI<aEntry.uCount;++uI)
            strText+=std::format("{}\n",aEntry.uId);
      return strText;
      }

   /** \brief Validate both products and an ambiguous least-common boundary. */
   inline bool VerifyHolidayAnswers() {
      auto const strText=HolidayFixture();
      auto const aResult=Solve<true>(Strategy::StandardIndexed,strText);
      auto const aTop=FinishTop(aResult.vecRanked);
      auto const aLeast=Least(aResult.vecRanked);
      if(aTop!=TopResult{{Entry{11,9},Entry{23,7},Entry{37,5}},9361} ||
         aLeast!=TopResult{{Entry{71,1},Entry{59,2},Entry{41,3}},171749})
         return false;
      for(auto const& [aStrategy,svName]:arrStrategies) {
         (void)svName;
         auto const aActual=Solve<true>(aStrategy,strText,5);
         if(aActual!=aResult || Least(aActual.vecRanked)!=aLeast) return false;
         }
      auto const aAmbiguous=Solve<true>(Strategy::StandardIndexed,
         "11\n11\n11\n11\n23\n23\n23\n37\n37\n41\n59\n71\n83\n");
      return !EvaluateLeast(aAmbiguous).optResult;
      }
   }
