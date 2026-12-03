#pragma once
#include "Solver.h"
#include <boost/unordered/unordered_flat_map.hpp>
#include <oneapi/tbb/blocked_range.h>
#include <oneapi/tbb/parallel_reduce.h>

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
   }
