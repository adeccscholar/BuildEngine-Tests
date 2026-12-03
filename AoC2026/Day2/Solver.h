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
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <algorithm>

namespace aoc::day2 {
   inline constexpr std::string_view svColors="roygbv";
   inline constexpr auto arrDecode=[] {
      std::array<unsigned char,256> arr{};
      arr.fill(255);
      for(unsigned char uI=0;uI<svColors.size();++uI)
         arr[static_cast<unsigned char>(svColors[uI])]=uI;
      return arr;
      }();

   /** \brief One exact forward move on the six-color periodic track. */
   constexpr unsigned Distance(unsigned uFrom,unsigned uTo) noexcept {
      return uTo+6u*(uTo<=uFrom)-uFrom;
      }

   struct Result {
      std::uint64_t uDistance{},uCycles{},uInstructions{};
      unsigned uFinalColor{};
      bool operator==(Result const&) const=default;
      };

   /**
   \brief Calculate the exact travel distance in one allocation-free pass.
   \details Each transition contributes b-a plus six when b<=a.
   The differences telescope, leaving six times the wrap count plus
   the final color index. The starting color index is zero.
   \param svProgram Strict lowercase color sequence.
   \returns Distance, full cycles, instruction count and final color.
   \throw std::invalid_argument Invalid instruction.
   \throw std::overflow_error Input exceeds the safe distance bound.
   */
   inline Result Solve(std::string_view svProgram) {
      if(svProgram.size()>std::numeric_limits<std::uint64_t>::max()/6)
         throw std::overflow_error("Program too long");
      unsigned uPrevious=0;
      std::uint64_t uCycles=0;
      for(unsigned char ch:svProgram) {
         unsigned const uNext=arrDecode[ch];
         if(uNext>=6) throw std::invalid_argument("Invalid color instruction");
         uCycles+=uNext<=uPrevious;
         uPrevious=uNext;
         }
      return {6*uCycles+uPrevious,uCycles,static_cast<std::uint64_t>(svProgram.size()),uPrevious};
      }

   /** \brief Remove surrounding ASCII whitespace, never internal instructions. */
   inline std::string_view Trim(std::string_view svText) noexcept {
      constexpr std::string_view svWhitespace=" \t\r\n";
      auto const uFirst=svText.find_first_not_of(svWhitespace);
      if(uFirst==std::string_view::npos) return {};
      return svText.substr(uFirst,svText.find_last_not_of(svWhitespace)-uFirst+1);
      }

   /** \brief Independent synthetic route, not derived from source examples. */
   inline constexpr std::string_view svFixture="yrovggoryvrb";

   /** \brief Check all transitions and the telescoping identity independently. */
   inline bool Verify() {
      if(Solve("")!=Result{}) return false;
      for(unsigned uA=0;uA<6;++uA)
         for(unsigned uB=0;uB<6;++uB) {
            unsigned uExpected=1;
            while((uA+uExpected)%6!=uB) ++uExpected;
            if(Distance(uA,uB)!=uExpected) return false;
            char const arrPair[]{svColors[uA],svColors[uB]};
            auto const aResult=Solve(std::string_view(arrPair,2));
            if(aResult.uDistance!=Distance(0,uA)+uExpected) return false;
            }
      // Exhaust all length-four programs against an independent step simulator.
      for(unsigned uCode=0;uCode<1296;++uCode) {
         unsigned uValue=uCode;
         std::array<char,4> arrProgram{};
         std::uint64_t uPosition=0;
         for(auto& ch:arrProgram) {
            ch=svColors[uValue%6];
            uValue/=6;
            do {++uPosition;} while(svColors[uPosition%6]!=ch);
            }
         auto const aResult=Solve(std::string_view(arrProgram.data(),arrProgram.size()));
         if(aResult.uDistance!=uPosition || aResult.uFinalColor!=uPosition%6 ||
            aResult.uCycles!=uPosition/6 || aResult.uInstructions!=4) return false;
         }
      if(Solve(Trim(" \t\r\n"))!=Result{} || Trim(" \tyr\r\n")!="yr") return false;
      for(auto svBad:{"x","R","r\nb","r b"}) {
         try {(void)Solve(svBad);return false;}
         catch(std::invalid_argument const&) {}
         }
      return true;
      }
   }
