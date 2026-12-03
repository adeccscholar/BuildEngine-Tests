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
#include "Solver.h"
#include <boost/unordered/unordered_flat_map.hpp>
#include <oneapi/tbb/blocked_range.h>
#include <oneapi/tbb/parallel_reduce.h>
#include <adecc/cpp_domain/text_blocks.h>
#include <type_lists.h>
#include <tuple>
#include <utility>
#include <oneapi/tbb/parallel_sort.h>
#include <oneapi/tbb/parallel_for.h>
#include <oneapi/tbb/enumerable_thread_specific.h>

namespace aoc::day1 {
   /// \brief Aggregate independent blocks with flat hash tables and oneTBB.
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> SolveParallel(std::span<std::string_view const> aLines) {
      using Map = boost::unordered_flat_map<ContainerId,Frequency>;
      auto mpCounts = oneapi::tbb::parallel_reduce(
         oneapi::tbb::blocked_range<std::size_t>(0,aLines.size(),16384),Map{},
         [aLines](oneapi::tbb::blocked_range<std::size_t> const& aRange,Map mpLocal) -> Map {
            for(auto uI=aRange.begin();uI<aRange.end();++uI) ++mpLocal[Parse(aLines[uI])];
            return mpLocal;
            },
         [](Map mpLeft,Map mpRight) -> Map {
            if(mpLeft.size()<mpRight.size()) mpLeft.swap(mpRight);
            for(auto const& [uId,uCount]:mpRight) mpLeft[uId]+=uCount;
            return mpLeft;
            });
      return Finish<Full>(mpCounts);
      }

   /// \brief Define the typed record at the text-to-domain boundary.
   using InputTypes = adecc::defined_type_list<ContainerId>;
   using InputRecord = adecc::defined_type_list_row_t<InputTypes>;
   static_assert(adecc::defined_type_list_row<InputTypes,InputRecord>);

   /// \brief Parse a text record into the declared input type space.
   /// \param svLine Complete decimal identifier.
   /// \returns A typed input record.
   /// \throw std::invalid_argument Malformed identifier.
   inline InputRecord ParseRecord(std::string_view svLine) {
      return InputRecord{Parse(svLine)};
      }

   /// \brief Aggregate text blocks without a per-line index.
   /// \details Partitioning and aggregation are part of the measured algorithm.
   /// \param svText Immutable complete input buffer.
   /// \param uBlockBytes Approximate byte block size.
   /// \returns Exact frequency ranking and checked product.
   /// \throw std::exception Invalid input, allocation failure or arithmetic overflow.
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> SolveBlocks(std::string_view svText,std::size_t uBlockBytes=1024u*1024u) {
      using Map = boost::unordered_flat_map<ContainerId,Frequency>;
      auto const vecBlocks=adecc::domain::PartitionLines(svText,uBlockBytes);
      auto mpCounts=oneapi::tbb::parallel_reduce(
         oneapi::tbb::blocked_range<std::size_t>(0,vecBlocks.size(),1),Map{},
         [&](oneapi::tbb::blocked_range<std::size_t> const& aRange,Map mpLocal) -> Map {
            for(auto uI=aRange.begin();uI<aRange.end();++uI)
               adecc::domain::ForEachLine(vecBlocks[uI].svText,[&](std::string_view svLine) {
                  auto const [uId]=ParseRecord(svLine);
                  ++mpLocal[uId];
                  });
            return mpLocal;
            },
         [](Map mpLeft,Map mpRight) -> Map {
            if(mpLeft.size()<mpRight.size()) mpLeft.swap(mpRight);
            for(auto const& [uId,uCount]:mpRight) mpLeft[uId]+=uCount;
            return mpLeft;
            });
      return Finish<Full>(mpCounts);
      }

   using FlatCounts=boost::unordered_flat_map<ContainerId,Frequency>;

   /** \brief Materialize line views only for indexed algorithms. */
   inline std::vector<std::string_view> MakeLines(std::string_view svText) {
      std::vector<std::string_view> vecLines;
      adecc::domain::ForEachLine(svText,[&](std::string_view svLine) {
         vecLines.push_back(svLine);
         });
      return vecLines;
      }

   /** \brief Sequential direct aggregation with a selectable map. */
   template<bool Full,class Map>
   std::conditional_t<Full,Result,TopResult> SolveDirect(std::string_view svText) {
      Map mpCounts;
      adecc::domain::ForEachLine(svText,[&](std::string_view svLine) {
         auto const [uId]=ParseRecord(svLine);
         ++mpCounts[uId];
         });
      return Finish<Full>(mpCounts);
      }

   /** \brief Accumulate worker-local maps, then merge exact counts. */
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> SolveThreadLocal(std::string_view svText,
      std::size_t uBlockBytes=1024u*1024u) {
      auto const vecBlocks=adecc::domain::PartitionLines(svText,uBlockBytes);
      oneapi::tbb::enumerable_thread_specific<FlatCounts> aWorkers;
      oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,vecBlocks.size(),1),
         [&](auto const& aRange) {
            auto& mpCounts=aWorkers.local();
            for(auto uI=aRange.begin();uI<aRange.end();++uI)
               adecc::domain::ForEachLine(vecBlocks[uI].svText,[&](std::string_view svLine) {
                  auto const [uId]=ParseRecord(svLine);
                  ++mpCounts[uId];
                  });
            });
      FlatCounts mpCounts;
      for(auto& mpLocal:aWorkers) {
         if(mpCounts.size()<mpLocal.size()) mpCounts.swap(mpLocal);
         for(auto const& [uId,uCount]:mpLocal) mpCounts[uId]+=uCount;
         }
      return Finish<Full>(mpCounts);
      }

   /**
   \brief Direct histogram for bounded nonnegative IDs.
   \details The fixed limit bounds memory at 8 MiB. On larger IDs the
   algorithm switches to exact flat-map counting without re-parsing.
   \param svText Complete input.
   \returns Exact result, including sparse-domain fallback.
   */
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> SolveDense(std::string_view svText) {
      constexpr std::size_t uLimit=1024u*1024u;
      std::vector<Frequency> vecCounts;
      FlatCounts mpSparse;
      bool bSparse=false;
      adecc::domain::ForEachLine(svText,[&](std::string_view svLine) {
         auto const [uId]=ParseRecord(svLine);
         if(!bSparse && uId>=uLimit) {
            for(std::size_t uI=0;uI<vecCounts.size();++uI)
               if(vecCounts[uI]) mpSparse.emplace(uI,vecCounts[uI]);
            bSparse=true;
            }
         if(bSparse) ++mpSparse[uId];
         else {
            if(uId>=vecCounts.size()) {
               auto const uRequired=static_cast<std::size_t>(uId)+1;
               vecCounts.resize(std::min(uLimit,std::max(uRequired,vecCounts.size()*2)));
               }
            ++vecCounts[static_cast<std::size_t>(uId)];
            }
         });
      if(bSparse) return Finish<Full>(mpSparse);
      if constexpr(Full) {
         Result aResult;
         for(std::size_t uI=0;uI<vecCounts.size();++uI)
            if(vecCounts[uI]) aResult.vecRanked.push_back({uI,vecCounts[uI]});
         std::ranges::sort(aResult.vecRanked,Better);
         aResult.uProduct=FinishTop(aResult.vecRanked).uProduct;
         return aResult;
         }
      else {
         TopFour aTop;
         for(std::size_t uI=0;uI<vecCounts.size();++uI)
            if(vecCounts[uI]) aTop.Add({uI,vecCounts[uI]});
         return aTop.Get();
         }
      }

   /** \brief Materialize IDs, parallel sort, then count equal runs. */
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> SolveSorted(std::string_view svText) {
      std::vector<ContainerId> vecIds;
      adecc::domain::ForEachLine(svText,[&](std::string_view svLine) {
         vecIds.push_back(Parse(svLine));
         });
      oneapi::tbb::parallel_sort(vecIds.begin(),vecIds.end());
      Result aResult;
      TopFour aTop;
      for(std::size_t uI=0;uI<vecIds.size();) {
         auto uEnd=uI+1;
         while(uEnd<vecIds.size() && vecIds[uEnd]==vecIds[uI]) ++uEnd;
         Entry const aEntry{vecIds[uI],static_cast<Frequency>(uEnd-uI)};
         if constexpr(Full) aResult.vecRanked.push_back(aEntry);
         else aTop.Add(aEntry);
         uI=uEnd;
         }
      if constexpr(Full) {
         std::ranges::sort(aResult.vecRanked,Better);
         aResult.uProduct=FinishTop(aResult.vecRanked).uProduct;
         return aResult;
         }
      else return aTop.Get();
      }

   enum class Strategy { StandardIndexed,StandardDirect,FlatSequential,
      FlatIndexed,FlatBlocks,ThreadLocal,Dense,ParallelSort };

   /** \brief Shared GUI and benchmark dispatch; strategy selected once per solve. */
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> Solve(Strategy aStrategy,std::string_view svText,
      std::size_t uBlockBytes=1024u*1024u) {
      switch(aStrategy) {
         case Strategy::StandardIndexed:return SolveStandard<Full>(MakeLines(svText));
         case Strategy::StandardDirect:return SolveDirect<Full,Counts>(svText);
         case Strategy::FlatSequential:return SolveDirect<Full,FlatCounts>(svText);
         case Strategy::FlatIndexed:return SolveParallel<Full>(MakeLines(svText));
         case Strategy::FlatBlocks:return SolveBlocks<Full>(svText,uBlockBytes);
         case Strategy::ThreadLocal:return SolveThreadLocal<Full>(svText,uBlockBytes);
         case Strategy::Dense:return SolveDense<Full>(svText);
         case Strategy::ParallelSort:return SolveSorted<Full>(svText);
         }
      throw std::invalid_argument("Unknown strategy");
      }

   inline constexpr std::array<std::pair<Strategy,std::string_view>,8> arrStrategies{{
      {Strategy::StandardIndexed,"StandardIndexed"},{Strategy::StandardDirect,"StandardDirect"},
      {Strategy::FlatSequential,"FlatSequential"},{Strategy::FlatIndexed,"FlatIndexed"},
      {Strategy::FlatBlocks,"FlatBlocks"},{Strategy::ThreadLocal,"ThreadLocal"},
      {Strategy::Dense,"Dense"},{Strategy::ParallelSort,"ParallelSort"}}};
   }
