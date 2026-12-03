// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include "MyProcess.h"
#include <adecc/cpp_domain/text_blocks.h>
#include <file_range.h>
#include <chrono>
#include <numeric>

namespace compare_blocks {
   using Clock = std::chrono::steady_clock;
   using Data = data_vector<double>;

   inline double Milliseconds(Clock::time_point aStart) {
      return std::chrono::duration<double,std::milli>(Clock::now()-aStart).count();
      }

   /// \brief Parse a block directly into its assigned result interval.
   inline void ParseRecord(TDataNew<double>& aRecord, std::string_view svLine) {
      std::size_t uField=0;
      for(auto const& aField : std::ranges::split_view(svLine,std::string_view{";"})) {
         std::string_view const svField{aField.begin(),aField.end()};
         switch(uField++) {
            case 0: aRecord.City(svField); break;
            case 1: aRecord.Street(svField); break;
            case 2: aRecord.StreetNumber(svField); break;
            case 3: aRecord.ZipCode(svField); break;
            case 4: aRecord.UrbanUnit(svField); break;
            case 5: aRecord.UrbanUnitOld(svField); break;
            case 6: aRecord.District(svField); break;
            case 7: aRecord.Latitude(svField); break;
            case 8: aRecord.Longitude(svField); break;
            default: throw std::runtime_error("Too many fields");
            }
         }
      if(uField!=9) throw std::runtime_error("Missing fields");
      }

   struct Timings {
      double flRead{},flPartition{},flCount{},flAllocate{},flParse{},flTotal{};
      };

   /// \brief Ordered parallel materialization without a per-line index.
   inline Timings ReadBlocks(Data& vecData, std::filesystem::path const& aPath,
                      std::size_t uBlockBytes) {
      auto const aTotal=Clock::now();
      auto aStart=Clock::now();
      adecc::FileLineRangeView<true,true> aFile(aPath);
      Timings aTimes;
      aTimes.flRead=Milliseconds(aStart);
      aStart=Clock::now();
      auto const vecBlocks=adecc::domain::PartitionLines(aFile.buffer(),uBlockBytes);
      aTimes.flPartition=Milliseconds(aStart);
      aStart=Clock::now();
      std::vector<std::size_t> vecOffsets(vecBlocks.size()+1);
      oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,vecBlocks.size()),
         [&](auto const& aRange) {
            for(std::size_t uI=aRange.begin();uI<aRange.end();++uI)
               vecOffsets[uI+1]=adecc::domain::CountLines(vecBlocks[uI].svText);
            });
      std::partial_sum(vecOffsets.begin(),vecOffsets.end(),vecOffsets.begin());
      aTimes.flCount=Milliseconds(aStart);
      aStart=Clock::now();
      vecData.resize(vecOffsets.back());
      aTimes.flAllocate=Milliseconds(aStart);
      aStart=Clock::now();
      oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,vecBlocks.size()),
         [&](auto const& aRange) {
            for(std::size_t uI=aRange.begin();uI<aRange.end();++uI) {
               std::size_t uRow=vecOffsets[uI];
               // Keep exactly the legacy field byte semantics; the coordinate
               // parser already handles the final CR in a CRLF record.
               adecc::domain::ForEachLine<false>(vecBlocks[uI].svText,
                  [&](std::string_view svLine) {
                     ParseRecord(vecData[uRow++].first,svLine);
                     });
               if(uRow!=vecOffsets[uI+1]) throw std::logic_error("Line count mismatch");
               }
            });
      aTimes.flParse=Milliseconds(aStart);
      aTimes.flTotal=Milliseconds(aTotal);
      return aTimes;
      }

}
