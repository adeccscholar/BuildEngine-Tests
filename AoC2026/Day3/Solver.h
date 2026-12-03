// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// 
// BuildEngine Algorithm Laboratory / adecc Scholar / Day 3
// Independent educational and technical showcase of BuildEngine and adecc-core-lib.
// External Advent of Code puzzle references demonstrate the managed native C++ stack,
// mathematical algorithms, performance, reusable architecture and visualization.
// Routines from previous years are reused and generalized where appropriate.
// Advent of Code is a registered trademark in the United States. Its original content,
// design elements, language, styles and concept are protected. This independent project
// only references individual puzzles; no original descriptions, supplied examples,
// personal inputs or protected design elements are reproduced or redistributed.
// Not affiliated with, sponsored by or endorsed by Advent of Code.
// Source: https://adventofcode.com/2026/day/3
// Legal: https://adventofcode.com/2026/about
// 
// Direct showcase component credits (not a complete binary dependency closure):
// adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
// SDL2 2.32.10 | Sam Lantinga and contributors | Zlib
// Skia 153 | Google and contributors | BSD-3-Clause; bundled notices apply
// oneTBB 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0
// Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

#pragma once
#include <adecc/cpp_domain/grid_2d.h>
#include <oneapi/tbb/blocked_range.h>
#include <oneapi/tbb/parallel_reduce.h>
#include <oneapi/tbb/parallel_for.h>
#include <bit>
#include <array>
#include <cstdint>
#include <numeric>
#include <string>

namespace aoc::day3 {
   using adecc::domain::Grid2D;
   using adecc::domain::GridPoint;
   enum class EForest : char { Ground='.', Tree='#' };
   using Forest=Grid2D<EForest>;

   /** \brief Decode exactly the two permitted map symbols. */
   inline Forest ReadForest(std::string_view svText) {
      return Forest::FromText(svText,[](char ch) -> EForest {
         switch(ch) {
            case '.':return EForest::Ground;
            case '#':return EForest::Tree;
            default:throw std::invalid_argument("Invalid forest cell");
            }
         });
      }

   struct Square {
      GridPoint aOrigin;
      std::size_t uSide{};
      };
   struct Result {
      std::uint64_t uSquares{},uTrees{};
      std::vector<std::uint64_t> vecBySide;
      std::vector<Square> vecExamples;
      };

   inline std::uint64_t AddChecked(std::uint64_t uA,std::uint64_t uB) {
      if(uB>std::numeric_limits<std::uint64_t>::max()-uA)
         throw std::overflow_error("Square count overflow");
      return uA+uB;
      }

   /**
   \brief Packed row-major occupancy index.
   \details Each row has an extra zero sentinel for cross-word shifts.
   The original typed grid remains the authoritative map.
   */
   class PackedForest {
      std::size_t uWords{},uStride{};
      std::vector<std::uint64_t> vecBits;
   public:
      explicit PackedForest(Forest const& aGrid)
         : uWords(aGrid.Width()/64+(aGrid.Width()%64!=0)),uStride(uWords+1) {
         if(aGrid.Height()>vecBits.max_size()/uStride)
            throw std::length_error("Packed forest too large");
         vecBits.resize(aGrid.Height()*uStride);
         oneapi::tbb::parallel_for(std::size_t{0},aGrid.Height(),[&](std::size_t uY) {
            auto const aRow=aGrid.Row(uY);
            auto* pBits=vecBits.data()+uY*uStride;
            for(std::size_t uX=0;uX<aRow.size();++uX)
               if(aRow[uX]==EForest::Tree) pBits[uX/64]|=std::uint64_t{1}<<(uX%64);
            });
         }
      std::uint64_t const* Row(std::size_t uY) const noexcept {
         return vecBits.data()+uY*uStride;
         }
      std::size_t Words() const noexcept {return uWords;}
      };

   /**
   \brief Count every axis-aligned square exactly once.
   \details For side d, intersect rows y and y+d, then intersect that
   mask with itself shifted right by d. POPCOUNT counts all valid left
   corners in a machine word. Independent side lengths run in oneTBB.
   \param aGrid Rectangular typed forest.
   \returns Exact total, counts by side, and bounded representative examples.
   \throw std::overflow_error Count exceeds uint64_t.
   */
   inline Result Solve(Forest const& aGrid,PackedForest const& aBits) {
      Result aResult;
      auto const uW=aGrid.Width(),uH=aGrid.Height();
      if(!uW || !uH) return aResult;
      auto const uLimit=std::min(uW,uH);
      aResult.vecBySide.resize(uLimit);
      aResult.uTrees=oneapi::tbb::parallel_reduce(
         oneapi::tbb::blocked_range<std::size_t>(0,uH),std::uint64_t{0},
         [&](oneapi::tbb::blocked_range<std::size_t> const& aRange,std::uint64_t uSum) {
            for(auto uY=aRange.begin();uY<aRange.end();++uY)
               for(std::size_t uI=0;uI<aBits.Words();++uI)
                  uSum=AddChecked(uSum,std::popcount(aBits.Row(uY)[uI]));
            return uSum;
            },AddChecked);
      // Per-side ownership avoids atomics, locks and global result contention.
      std::vector<std::vector<Square>> vecSamples(uLimit);
      oneapi::tbb::parallel_for(std::size_t{1},uLimit,[&](std::size_t uD) {
         auto const uShift=uD%64,uOffset=uD/64;
         auto const uValid=uW-uD;
         auto const uWords=uValid/64+(uValid%64!=0);
         std::uint64_t uCount=0;
         auto& vecFound=vecSamples[uD];
         for(std::size_t uY=0;uY<uH-uD;++uY) {
            auto const* pTop=aBits.Row(uY);
            auto const* pBottom=aBits.Row(uY+uD);
            for(std::size_t uI=0;uI<uWords;++uI) {
               auto const uJ=uI+uOffset;
               auto const uCommon=pTop[uI]&pBottom[uI];
               auto uRight=(pTop[uJ]&pBottom[uJ])>>uShift;
               if(uShift)
                  uRight|=(pTop[uJ+1]&pBottom[uJ+1])<<(64-uShift);
               auto uHits=uCommon&uRight;
               if(uI+1==uWords && uValid%64)
                  uHits&=(std::uint64_t{1}<<(uValid%64))-1;
               uCount=AddChecked(uCount,std::popcount(uHits));
               while(uHits && vecFound.size()<4) {
                  vecFound.push_back({{uI*64+static_cast<std::size_t>(std::countr_zero(uHits)),uY},uD});
                  uHits&=uHits-1;
                  }
               }
            }
         aResult.vecBySide[uD]=uCount;
         });
      for(std::size_t uD=1;uD<uLimit;++uD) {
         aResult.uSquares=AddChecked(aResult.uSquares,aResult.vecBySide[uD]);
         for(auto const& aSquare:vecSamples[uD])
            if(aResult.vecExamples.size()<256) aResult.vecExamples.push_back(aSquare);
         }
      // Preserve a representative largest square even when the sample is full.
      for(std::size_t uD=uLimit;uD>1;) {
         --uD;
         if(!vecSamples[uD].empty()) {
            if(aResult.vecExamples.size()==256) aResult.vecExamples.back()=vecSamples[uD].front();
            else aResult.vecExamples.push_back(vecSamples[uD].front());
            break;
            }
         }
      return aResult;
      }

   inline Result Solve(Forest const& aGrid) {
      PackedForest const aBits(aGrid);
      return Solve(aGrid,aBits);
      }

   /** \brief Independent scalar reference, used only in verification. */
   inline std::uint64_t Reference(Forest const& aGrid) {
      auto const aView=aGrid.View();
      std::uint64_t uCount=0;
      for(std::size_t uD=1;uD<std::min(aGrid.Width(),aGrid.Height());++uD)
         for(std::size_t uY=0;uY<aGrid.Height()-uD;++uY)
            for(std::size_t uX=0;uX<aGrid.Width()-uD;++uX)
               if(aView[uY,uX]==EForest::Tree && aView[uY,uX+uD]==EForest::Tree &&
                  aView[uY+uD,uX]==EForest::Tree && aView[uY+uD,uX+uD]==EForest::Tree)
                  ++uCount;
      return uCount;
      }

   /** \brief Original deterministic synthetic map, independent of puzzle data. */
   inline Forest Synthetic(std::size_t uW=384,std::size_t uH=256) {
      Forest aGrid(uW,uH);
      for(std::size_t uY=0;uY<uH;++uY) {
         auto aRow=aGrid.Row(uY);
         for(std::size_t uX=0;uX<uW;++uX) {
            auto const uHash=(uX*73856093ull)^(uY*19349663ull)^((uX+uY)*83492791ull);
            aRow[uX]=((uHash%19<4) || (uX%17==0 && uY%17==0))?EForest::Tree:EForest::Ground;
            }
         }
      return aGrid;
      }

   inline bool Verify() {
      auto aSmall=ReadForest(".#.#..\r\n......\r\n.#.#..");
      if(aSmall.Width()!=6 || aSmall.Height()!=3 || Solve(aSmall).uSquares!=1) return false;
      for(auto uW:{1u,2u,63u,64u,65u,127u,128u,129u}) {
         auto aGrid=Synthetic(uW,73);
         auto const aResult=Solve(aGrid);
         if(aResult.uSquares!=Reference(aGrid)) return false;
         for(auto const& aSquare:aResult.vecExamples) {
            auto const [uX,uY]=aSquare.aOrigin;
            auto const uD=aSquare.uSide;
            if(!uD || aGrid.At({uX,uY})!=EForest::Tree || aGrid.At({uX+uD,uY})!=EForest::Tree ||
               aGrid.At({uX,uY+uD})!=EForest::Tree || aGrid.At({uX+uD,uY+uD})!=EForest::Tree) return false;
            }
         }
      Forest aDense(17,17);
      std::ranges::fill(aDense.Cells(),EForest::Tree);
      if(Solve(aDense).uSquares!=1496) return false;
      for(auto svBad:{"","..\n.","..\n\n","..x"}) {
         try {(void)ReadForest(svBad);return false;} catch(std::invalid_argument const&) {}
         }
      return true;
      }
   }
