// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// 
// BuildEngine Algorithm Laboratory / adecc Scholar / Day 2
// Independent educational and technical showcase of BuildEngine and adecc-core-lib.
// External Advent of Code puzzle references demonstrate the managed native C++ stack,
// mathematical algorithms, performance, reusable architecture and visualization.
// Routines from previous years are reused and generalized where appropriate.
// Advent of Code is a registered trademark in the United States. Its original content,
// design elements, language, styles and concept are protected. This independent project
// only references individual puzzles; no original descriptions, supplied examples,
// personal inputs or protected design elements are reproduced or redistributed.
// Not affiliated with, sponsored by or endorsed by Advent of Code.
// Source: https://adventofcode.com/2026/day/2
// Legal: https://adventofcode.com/2026/about
// 
// Direct showcase component credits (not a complete binary dependency closure):
// adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
// SDL2 2.32.10 | Sam Lantinga and contributors | Zlib
// Skia 153 | Google and contributors | BSD-3-Clause; bundled notices apply
// nlohmann/json 3.12.0 | Niels Lohmann and contributors | MIT
// Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

#pragma once
#include "Track.h"

namespace aoc::day2 {
   struct GreedyResult {
      Result aResult;
      std::string strProgram;
      };

   /**
   \brief Rearrange the existing instruction multiset by longest next move.
   \details On a six-color permutation the current color always wins until
   exhausted. Emit at most six runs and compute their distances arithmetically.
   Repeated-color periods use the actual next-occurrence table per instruction.
   \param aTrack Periodic track.
   \param svProgram Original validated program.
   \returns Exact result and rearranged instructions.
   \throw std::invalid_argument Invalid or unreachable color.
   \throw std::overflow_error Unrepresentable distance.
   */
   inline GreedyResult Rearrange(Track const& aTrack,std::string_view svProgram) {
      std::array<std::uint64_t,6> arrCounts{};
      for(unsigned char ch:svProgram) {
         unsigned const uColor=arrDecode[ch];
         if(uColor>=6 || !aTrack.Candidate(0,uColor))
            throw std::invalid_argument("Invalid or unreachable color instruction");
         ++arrCounts[uColor];
         }
      GreedyResult aAnswer;
      aAnswer.strProgram.reserve(svProgram.size());
      std::uint64_t uPosition=0;
      auto Add=[&](std::uint64_t uMove,std::uint64_t uCount) {
         if(uCount && uMove>(std::numeric_limits<std::uint64_t>::max()-uPosition)/uCount)
            throw std::overflow_error("Distance overflow");
         uPosition+=uMove*uCount;
         };
      auto const& strPeriod=aTrack.Period();
      bool const bPermutation=strPeriod.size()==6 &&
         std::ranges::all_of(svColors,[&](char ch){return strPeriod.find(ch)!=std::string::npos;});
      std::uint64_t uRemaining=svProgram.size();
      while(uRemaining) {
         unsigned uBest=0;
         std::size_t uBestMove=0;
         for(unsigned uColor=0;uColor<6;++uColor) {
            if(!arrCounts[uColor]) continue;
            auto const uMove=aTrack.Candidate(uPosition,uColor);
            if(uMove>uBestMove) {uBestMove=uMove;uBest=uColor;}
            }
         if(!uBestMove) throw std::logic_error("No reachable instruction");
         auto const uCount=bPermutation?arrCounts[uBest]:1;
         Add(uBestMove,1);
         if(uCount>1) Add(strPeriod.size(),uCount-1);
         aAnswer.strProgram.append(static_cast<std::size_t>(uCount),svColors[uBest]);
         arrCounts[uBest]-=uCount;
         uRemaining-=uCount;
         }
      aAnswer.aResult={uPosition,uPosition/strPeriod.size(),
         static_cast<std::uint64_t>(svProgram.size()),
         arrDecode[static_cast<unsigned char>(strPeriod[uPosition%strPeriod.size()])]};
      return aAnswer;
      }

   /** \brief Compare greedy output to a literal independent step simulator. */
   inline bool VerifyGreedy() {
      for(auto svPeriod:{"roygbv","rgrb","rvobgy"}) {
         Track const aTrack(svPeriod);
         auto const& strPeriod=aTrack.Period();
         for(unsigned uCode=0;uCode<1296;++uCode) {
            unsigned uValue=uCode;
            std::string strInput;
            for(unsigned uI=0;uI<4;++uI) {
               strInput+=strPeriod[uValue%strPeriod.size()];
               uValue/=static_cast<unsigned>(strPeriod.size());
               }
            auto strRemaining=strInput;
            std::string strExpected;
            std::uint64_t uPos=0;
            while(!strRemaining.empty()) {
               std::size_t uBest=0,uMax=0;
               for(std::size_t uI=0;uI<strRemaining.size();++uI) {
                  std::size_t uMove=1;
                  while(strPeriod[(uPos+uMove)%strPeriod.size()]!=strRemaining[uI]) ++uMove;
                  if(uMove>uMax) {uMax=uMove;uBest=uI;}
                  }
               uPos+=uMax;
               strExpected+=strRemaining[uBest];
               strRemaining.erase(uBest,1);
               }
            auto const aActual=Rearrange(aTrack,strInput);
            if(aActual.strProgram!=strExpected || aActual.aResult.uDistance!=uPos ||
               aActual.aResult!=Solve(aTrack,aActual.strProgram)) return false;
            }
         if(Rearrange(aTrack,"").aResult!=Solve(aTrack,"")) return false;
         }
      return true;
      }
   }
