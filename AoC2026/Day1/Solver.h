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
#include <type_traits>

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

   /** \brief Result of the computational path without a full ranking. */
   struct TopResult {
      std::array<Entry,3> arrTop{};
      std::uint64_t uProduct{};
      bool operator==(TopResult const&) const = default;
      };

   /** \brief Deterministic frequency ordering. */
   inline bool Better(Entry const& aLeft,Entry const& aRight) noexcept {
      return aLeft.uCount!=aRight.uCount ? aLeft.uCount>aRight.uCount : aLeft.uId<aRight.uId;
      }

   /**
   \brief Validate the leading ranks and calculate the checked product.
   \param aRanked Up to four leading entries in frequency order.
   \returns Exact top three and their product.
   \throw std::invalid_argument Too few IDs or ambiguous third rank.
   \throw std::overflow_error Product cannot be represented.
   */
   inline TopResult FinishTop(std::span<Entry const> aRanked) {
      if(aRanked.size()<3) throw std::invalid_argument("Fewer than three IDs");
      if(aRanked.size()>3 && aRanked[2].uCount==aRanked[3].uCount)
         throw std::invalid_argument("Ambiguous third rank");
      TopResult aResult{{aRanked[0],aRanked[1],aRanked[2]},1};
      for(auto const& aEntry:aResult.arrTop)
         if(!aEntry.uId) {aResult.uProduct=0;return aResult;}
      for(auto const& aEntry:aResult.arrTop) {
         if(aResult.uProduct>std::numeric_limits<std::uint64_t>::max()/aEntry.uId)
            throw std::overflow_error("Product overflow");
         aResult.uProduct*=aEntry.uId;
         }
      return aResult;
      }

   /** \brief Retain only the four best entries in constant auxiliary storage. */
   class TopFour {
      std::array<Entry,4> arrRanked{};
      std::size_t uSize{};
   public:
      void Add(Entry aEntry) noexcept {
         std::size_t uPos=0;
         while(uPos<uSize && !Better(aEntry,arrRanked[uPos])) ++uPos;
         if(uPos==arrRanked.size()) return;
         if(uSize<arrRanked.size()) ++uSize;
         for(auto uI=uSize-1;uI>uPos;--uI) arrRanked[uI]=arrRanked[uI-1];
         arrRanked[uPos]=aEntry;
         }
      TopResult Get() const {return FinishTop(std::span(arrRanked).first(uSize));}
      };

   /** \brief Rank exact counts or select the four best in linear time. */
   template<bool Full=true,class Map>
   std::conditional_t<Full,Result,TopResult> Finish(Map const& mpCounts) {
      if constexpr(Full) {
         Result aResult;
         aResult.vecRanked.reserve(mpCounts.size());
         for(auto const& [uId,uCount]:mpCounts) aResult.vecRanked.push_back({uId,uCount});
         std::ranges::sort(aResult.vecRanked,Better);
         aResult.uProduct=FinishTop(aResult.vecRanked).uProduct;
         return aResult;
         }
      else {
         TopFour aTop;
         for(auto const& [uId,uCount]:mpCounts) aTop.Add({uId,uCount});
         return aTop.Get();
         }
      }

   /// \brief Standard-library reference, independent of all external libraries.
   template<bool Full=true>
   std::conditional_t<Full,Result,TopResult> SolveStandard(std::span<std::string_view const> aLines) {
      Counts mpCounts;
      for(auto svLine:aLines) ++mpCounts[Parse(svLine)];
      return Finish<Full>(mpCounts);
      }
   }
