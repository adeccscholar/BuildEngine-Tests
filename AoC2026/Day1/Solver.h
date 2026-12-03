#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aoc::day1 {
   using ContainerId = std::uint64_t;
   using Frequency = std::uint64_t;
   struct Entry {
      ContainerId uId {};
      Frequency uCount {};
      bool operator==(Entry const&) const = default;
      };
   struct Result {
      std::vector<Entry> vecRanked;
      std::uint64_t uProduct {};
      bool operator==(Result const&) const = default;
      };
   using Counts = std::unordered_map<ContainerId,Frequency>;

   /// \brief Parse a complete decimal identifier with no allocation.
   inline ContainerId Parse(std::string_view svLine) {
      if(svLine.empty()) throw std::invalid_argument("Empty ID");
      ContainerId uId {};
      auto const [pEnd,aError] = std::from_chars(svLine.data(),svLine.data()+svLine.size(),uId);
      if(aError != std::errc{} || pEnd != svLine.data()+svLine.size())
         throw std::invalid_argument("Invalid ID");
      return uId;
      }

   /// \brief Rank exact counts with deterministic ID tie-breaking.
   /// \details A tie at rank three is rejected as an ambiguous puzzle input.
   template<class Map>
   Result Finish(Map const& mpCounts) {
      Result aResult;
      aResult.vecRanked.reserve(mpCounts.size());
      for(auto const& [uId,uCount] : mpCounts) aResult.vecRanked.push_back({uId,uCount});
      std::ranges::sort(aResult.vecRanked,[](Entry const& a,Entry const& b) {
         return a.uCount != b.uCount ? a.uCount > b.uCount : a.uId < b.uId;
         });
      if(aResult.vecRanked.size()<3) throw std::invalid_argument("Fewer than three IDs");
      if(aResult.vecRanked.size()>3 && aResult.vecRanked[2].uCount==aResult.vecRanked[3].uCount)
         throw std::invalid_argument("Ambiguous third rank");
      aResult.uProduct=1;
      for(std::size_t uI=0;uI<3;++uI) {
         auto const uId=aResult.vecRanked[uI].uId;
         if(uId==0) { aResult.uProduct=0; break; }
         }
      if(aResult.uProduct)
         for(std::size_t uI=0;uI<3;++uI) {
            auto const uId=aResult.vecRanked[uI].uId;
            if(aResult.uProduct>std::numeric_limits<std::uint64_t>::max()/uId)
               throw std::overflow_error("Product overflow");
            aResult.uProduct*=uId;
            }
      return aResult;
      }

   /// \brief Standard-library reference, independent of all external libraries.
   inline Result SolveStandard(std::span<std::string_view const> aLines) {
      Counts mpCounts;
      for(auto svLine:aLines) ++mpCounts[Parse(svLine)];
      return Finish(mpCounts);
      }
   }
