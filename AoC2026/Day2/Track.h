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
#include "Solver.h"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace aoc::day2 {
   struct ProgramInput {
      std::string strWaypoints,strProgram;
      };

   /** \brief Read both required JSON strings without assuming a fixed period. */
   inline ProgramInput ParseInput(std::string_view svJson) {
      auto const aJson=nlohmann::json::parse(svJson.begin(),svJson.end());
      return {aJson.at("waypoints").get<std::string>(),
              aJson.at("program").get<std::string>()};
      }

   /**
   \brief Own a periodic track and its next-occurrence lookup table.
   \details Normalize complete repetitions, rotate to the first red waypoint,
   and precompute strictly forward distances for all available colors.
   A period can contain repeated colors and need not contain all six.
   \throw std::invalid_argument Empty track, invalid color or no red waypoint.
   */
   class Track {
      std::string strPeriod;
      std::vector<std::array<std::size_t,6>> vecNext;
   public:
      explicit Track(std::string_view svWaypoints) {
         if(svWaypoints.empty() ||
            !std::ranges::all_of(svWaypoints,[](unsigned char ch){return arrDecode[ch]<6;}))
            throw std::invalid_argument("Invalid waypoint sequence");
         // Prefix function gives the shortest exact repeating period in O(n).
         std::vector<std::size_t> vecPrefix(svWaypoints.size());
         for(std::size_t uI=1;uI<svWaypoints.size();++uI) {
            auto uJ=vecPrefix[uI-1];
            while(uJ && svWaypoints[uI]!=svWaypoints[uJ]) uJ=vecPrefix[uJ-1];
            if(svWaypoints[uI]==svWaypoints[uJ]) ++uJ;
            vecPrefix[uI]=uJ;
            }
         auto uPeriod=svWaypoints.size()-vecPrefix.back();
         if(svWaypoints.size()%uPeriod) uPeriod=svWaypoints.size();
         strPeriod=svWaypoints.substr(0,uPeriod);
         auto const uRed=strPeriod.find('r');
         if(uRed==std::string::npos) throw std::invalid_argument("Track has no red start");
         std::rotate(strPeriod.begin(),strPeriod.begin()+uRed,strPeriod.end());
         if(uPeriod>std::numeric_limits<std::size_t>::max()/2)
            throw std::overflow_error("Track too long");
         vecNext.resize(uPeriod);
         std::array<std::size_t,6> arrNext;
         arrNext.fill(std::numeric_limits<std::size_t>::max());
         for(std::size_t uI=2*uPeriod;uI>0;) {
            --uI;
            auto const uPos=uI%uPeriod;
            if(uI<uPeriod)
               for(std::size_t uColor=0;uColor<6;++uColor)
                  vecNext[uPos][uColor]=arrNext[uColor]==std::numeric_limits<std::size_t>::max()
                     ?0:arrNext[uColor]-uI;
            arrNext[arrDecode[static_cast<unsigned char>(strPeriod[uPos])]]=uI;
            }
         }
      std::string const& Period() const noexcept {return strPeriod;}
      std::size_t Candidate(std::uint64_t uPosition,unsigned uColor) const noexcept {
         return vecNext[uPosition%strPeriod.size()][uColor];
         }
      std::size_t Next(std::uint64_t uPosition,unsigned char ch) const {
         unsigned const uColor=arrDecode[ch];
         if(uColor>=6) throw std::invalid_argument("Invalid color instruction");
         auto const uMove=vecNext[uPosition%strPeriod.size()][uColor];
         if(!uMove) throw std::invalid_argument("Program requests color absent from track");
         return uMove;
         }
      };

   /** \brief Exact distance on the supplied period, with checked accumulation. */
   inline Result Solve(Track const& aTrack,std::string_view svProgram) {
      // Preserve the measured-design fast path for the original period.
      if(aTrack.Period()==svColors) return Solve(svProgram);
      std::uint64_t uPosition=0;
      for(unsigned char ch:svProgram) {
         auto const uMove=aTrack.Next(uPosition,ch);
         if(uMove>std::numeric_limits<std::uint64_t>::max()-uPosition)
            throw std::overflow_error("Distance overflow");
         uPosition+=uMove;
         }
      return {uPosition,uPosition/aTrack.Period().size(),
         static_cast<std::uint64_t>(svProgram.size()),
         arrDecode[static_cast<unsigned char>(aTrack.Period()[uPosition%aTrack.Period().size()])]};
      }

   /** \brief Test JSON schema, normalization and nonuniform periodic tracks. */
   inline bool VerifyTrack() {
      auto const aInput=ParseInput(R"({"waypoints":"rgrbrgrb","program":"grbb"})");
      Track const aTrack(aInput.strWaypoints);
      if(aTrack.Period()!="rgrb" || Solve(aTrack,aInput.strProgram).uDistance!=7) return false;
      Track const aStandard("roygbvroygbv");
      if(aStandard.Period()!=svColors || Solve(aStandard,svFixture)!=Solve(svFixture)) return false;
      Track const aRotated("gbr");
      if(aRotated.Period()!="rgb" || Solve(aRotated,"gr").uDistance!=3) return false;
      try {(void)Solve(aTrack,"v");return false;} catch(std::invalid_argument const&) {}
      try {(void)ParseInput(R"({"program":"r"})");return false;} catch(nlohmann::json::exception const&) {}
      try {(void)Track("gb");return false;} catch(std::invalid_argument const&) {}
      return true;
      }
   }
