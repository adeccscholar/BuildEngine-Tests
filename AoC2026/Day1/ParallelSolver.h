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

namespace aoc::day1 {
   /// \brief Aggregate independent blocks with flat hash tables and oneTBB.
   inline Result SolveParallel(std::span<std::string_view const> aLines) {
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
      return Finish(mpCounts);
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
   inline Result SolveBlocks(std::string_view svText,std::size_t uBlockBytes=1024u*1024u) {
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
      return Finish(mpCounts);
      }
   }
