#pragma once
#include "Solver.h"
#include <random>
#include <string>

namespace aoc::day1 {
   enum class Distribution { NearUniform, Concentrated, Sparse };

   /**
   \brief Independently generated deterministic benchmark text.
   \details All requested categories occur. The leading three have distinct
   counts above the remaining categories even in the near-uniform profile.
   Sparse IDs use a stride of 1009; leading IDs remain 101,203,307 so their
   checked product fits uint64_t. Generation and shuffle are not timed.
   \param uRecords Exact number of records.
   \param uUnique Exact number of unique identifiers.
   \param aDistribution Frequency/domain profile.
   \returns LF-separated decimal records.
   \throw std::invalid_argument Unsupported record/category combination.
   */
   inline std::string GenerateSynthetic(std::size_t uRecords,std::size_t uUnique,
      Distribution aDistribution) {
      if(uUnique<4 || uUnique>65536 || uRecords<uUnique+12)
         throw std::invalid_argument("Unsupported synthetic dimensions");
      std::vector<ContainerId> vecIds;
      vecIds.reserve(uRecords);
      auto Id=[&](std::size_t uI) -> ContainerId {
         if(uI<3) return std::array<ContainerId,3>{101,203,307}[uI];
         return 1000+(uI-3)*(aDistribution==Distribution::Sparse?1009ull:1ull);
         };
      if(aDistribution==Distribution::Concentrated) {
         for(std::size_t uI=3;uI<uUnique;++uI) vecIds.push_back(Id(uI));
         auto const uRest=uRecords-vecIds.size();
         auto const uFirst=uRest/2;
         auto const uSecond=uRest/3;
         vecIds.insert(vecIds.end(),uFirst,Id(0));
         vecIds.insert(vecIds.end(),uSecond,Id(1));
         vecIds.insert(vecIds.end(),uRest-uFirst-uSecond,Id(2));
         }
      else {
         auto const uTailBase=(uRecords-6)/uUnique;
         auto const uExtra=(uRecords-6)%uUnique;
         // Tail extras must not overtake the leading three.
         for(std::size_t uI=0;uI<uUnique;++uI) {
            auto const uCount=uTailBase+(uI<uExtra?1u:0u)+(uI==0?3u:uI==1?2u:uI==2?1u:0u);
            vecIds.insert(vecIds.end(),uCount,Id(uI));
            }
         // If remainder gives a tail extra while rank three has none,
         // the prefix distribution above guarantees rank three also has one.
         }
      if(vecIds.size()!=uRecords) throw std::logic_error("Synthetic size mismatch");
      std::mt19937_64 aRandom{0xadecc2026ULL};
      // Explicit Fisher-Yates with standardized engine output.
      for(std::size_t uI=vecIds.size();uI>1;--uI)
         std::swap(vecIds[uI-1],vecIds[static_cast<std::size_t>(aRandom()%uI)]);
      std::string strText;
      if(uRecords>strText.max_size()/22) throw std::length_error("Synthetic text too large");
      strText.reserve(uRecords*12);
      for(auto uId:vecIds) {
         char arrDigits[32];
         auto const [pEnd,aError]=std::to_chars(arrDigits,arrDigits+sizeof(arrDigits),uId);
         if(aError!=std::errc{}) throw std::logic_error("Synthetic conversion failed");
         strText.append(arrDigits,pEnd);
         strText.push_back('\n');
         }
      return strText;
      }
   }
