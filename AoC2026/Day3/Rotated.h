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
#include "Solver.h"

namespace aoc::day3 {
   struct RotatedSquare {
      GridPoint aOrigin; // upper-left corner of the bounding box, not a vertex
      std::size_t uA{},uB{};
      std::array<GridPoint,4> Corners() const noexcept {
         auto const [uX,uY]=aOrigin;
         return {{{uX+uB,uY},{uX+uA+uB,uY+uB},
                  {uX+uA,uY+uA+uB},{uX,uY+uA}}};
         }
      };
   struct RotatedResult {
      std::uint64_t uSquares{};
      std::vector<std::uint64_t> vecByExtent;
      std::vector<RotatedSquare> vecExamples;
      };

   /** \brief Read 64 consecutive occupancy bits starting at a nonnegative column. */
   inline std::uint64_t Shifted(std::uint64_t const* pRow,std::size_t uWord,
      std::size_t uOffset) noexcept {
      auto const uIndex=uWord+uOffset/64;
      auto const uShift=uOffset%64;
      auto uBits=pRow[uIndex]>>uShift;
      if(uShift) uBits|=pRow[uIndex+1]<<(64-uShift);
      return uBits;
      }

   /**
   \brief Count non-axis-aligned squares exactly once by their bounding box.
   \details For positive a,b and d=a+b, use vertices (b,0), (d,b),
   (a,d), (0,a), translated by the bounding box origin. Every rotated
   lattice square has a unique such representation. Intersect four shifted
   row masks and popcount the valid origins. Parallelize bounding extents
   with oneTBB. No enumeration or allocation per matching square.
   \param aGrid Original typed grid.
   \param aBits Shared packed occupancy index.
   \returns Rotated-only total and distribution by bounding extent.
   \throw std::overflow_error Count exceeds uint64_t.
   */
   inline RotatedResult SolveRotated(Forest const& aGrid,PackedForest const& aBits) {
      RotatedResult aResult;
      auto const uW=aGrid.Width(),uH=aGrid.Height();
      auto const uLimit=std::min(uW,uH);
      aResult.vecByExtent.resize(uLimit);
      if(uLimit<=2) return aResult;
      std::vector<std::vector<RotatedSquare>> vecSamples(uLimit);
      oneapi::tbb::parallel_for(std::size_t{2},uLimit,[&](std::size_t uD) {
         auto const uValid=uW-uD;
         auto const uWords=uValid/64+(uValid%64!=0);
         auto const uLastMask=uValid%64?(std::uint64_t{1}<<(uValid%64))-1:~std::uint64_t{0};
         auto& vecFound=vecSamples[uD];
         std::uint64_t uCount=0;
         for(std::size_t uA=1;uA<uD;++uA) {
            auto const uB=uD-uA;
            for(std::size_t uY=0;uY<uH-uD;++uY) {
               auto const* pTop=aBits.Row(uY);
               auto const* pRight=aBits.Row(uY+uB);
               auto const* pBottom=aBits.Row(uY+uD);
               auto const* pLeft=aBits.Row(uY+uA);
               for(std::size_t uI=0;uI<uWords;++uI) {
                  auto uHits=pLeft[uI] & Shifted(pTop,uI,uB);
                  if(!uHits) continue;
                  uHits&=Shifted(pRight,uI,uD);
                  if(!uHits) continue;
                  uHits&=Shifted(pBottom,uI,uA);
                  if(uI+1==uWords) uHits&=uLastMask;
                  uCount=AddChecked(uCount,std::popcount(uHits));
                  while(uHits && vecFound.size()<4) {
                     vecFound.push_back({{uI*64+static_cast<std::size_t>(std::countr_zero(uHits)),uY},uA,uB});
                     uHits&=uHits-1;
                     }
                  }
               }
            }
         aResult.vecByExtent[uD]=uCount;
         });
      for(std::size_t uD=2;uD<uLimit;++uD) {
         aResult.uSquares=AddChecked(aResult.uSquares,aResult.vecByExtent[uD]);
         for(auto const& aSquare:vecSamples[uD])
            if(aResult.vecExamples.size()<256) aResult.vecExamples.push_back(aSquare);
         }
      for(std::size_t uD=uLimit;uD>2;) {
         --uD;
         if(!vecSamples[uD].empty()) {
            if(aResult.vecExamples.size()==256) aResult.vecExamples.back()=vecSamples[uD].front();
            else aResult.vecExamples.push_back(vecSamples[uD].front());
            break;
            }
         }
      return aResult;
      }

   /** \brief Independent scalar reference using a directed edge from the top vertex. */
   inline std::uint64_t ReferenceRotated(Forest const& aGrid) {
      auto const aView=aGrid.View();
      std::uint64_t uCount=0;
      auto const uW=aGrid.Width(),uH=aGrid.Height();
      for(std::size_t uY=0;uY<uH;++uY)
         for(std::size_t uX=0;uX<uW;++uX) {
            if(aView[uY,uX]!=EForest::Tree) continue;
            for(std::size_t uA=1;uA<uW-uX && uA<uH-uY;++uA)
               for(std::size_t uB=1;uB<=uX && uB<uH-uY-uA;++uB)
                  if(aView[uY+uB,uX+uA]==EForest::Tree &&
                     aView[uY+uA,uX-uB]==EForest::Tree &&
                     aView[uY+uA+uB,uX+uA-uB]==EForest::Tree)
                     ++uCount;
            }
      return uCount;
      }

   inline bool VerifyRotated() {
      // Exhaust every possible occupancy of an independent 3x4 rectangle.
      for(unsigned uMask=0;uMask<4096;++uMask) {
         Forest aGrid(4,3);
         auto aCells=aGrid.Cells();
         for(std::size_t uI=0;uI<aCells.size();++uI)
            aCells[uI]=(uMask&(1u<<uI))?EForest::Tree:EForest::Ground;
         PackedForest const aBits(aGrid);
         auto const aResult=SolveRotated(aGrid,aBits);
         if(aResult.uSquares!=ReferenceRotated(aGrid)) return false;
         }
      for(auto uW:{63u,64u,65u,127u,128u,129u}) {
         auto aGrid=Synthetic(uW,19);
         PackedForest const aBits(aGrid);
         auto const aResult=SolveRotated(aGrid,aBits);
         if(aResult.uSquares!=ReferenceRotated(aGrid)) return false;
         for(auto const& aSquare:aResult.vecExamples)
            for(auto const& aCorner:aSquare.Corners())
               if(aGrid.At(aCorner)!=EForest::Tree) return false;
         }
      // Large offsets crossing word boundaries in both dimensions.
      Forest aGrid(140,140);
      std::ranges::fill(aGrid.Cells(),EForest::Ground);
      RotatedSquare const aSquare{{2,3},65,66};
      for(auto const& aCorner:aSquare.Corners()) aGrid.At(aCorner)=EForest::Tree;
      PackedForest const aBits(aGrid);
      if(SolveRotated(aGrid,aBits).uSquares!=1 || Solve(aGrid,aBits).uSquares!=0) return false;
      // Dense rectangle: d orientations including the axis-aligned one.
      Forest aDense(9,8);
      std::ranges::fill(aDense.Cells(),EForest::Tree);
      PackedForest const aDenseBits(aDense);
      std::uint64_t uExpected=0;
      for(std::uint64_t uD=1;uD<8;++uD) uExpected+=uD*(9-uD)*(8-uD);
      return AddChecked(Solve(aDense,aDenseBits).uSquares,
         SolveRotated(aDense,aDenseBits).uSquares)==uExpected;
      }
   }
