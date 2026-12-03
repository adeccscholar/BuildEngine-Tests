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
#include "Greedy.h"
#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkTypeface.h"
#include "include/core/SkFontStyle.h"
#if defined(SK_BUILD_FOR_WIN)
#include "include/ports/SkTypeface_win.h"
#endif
#include "../Common/SkiaPrimitives.h"
#include <format>
#include <string>
#include <vector>

namespace aoc::farm {
   using namespace day2;
   using namespace aoc::graphics;
   struct Move {
      std::uint64_t uFrom{},uTo{};
      unsigned uColor{};
      };
   struct Snapshot {
      Result aResult;
      std::vector<Move> vecPreview,vecGreedyPreview;
      GreedyResult aGreedy;
      double flGreedyMs{};
      bool bCalculateOnly{};
      double flMs{};
      std::string strSource,strPeriod;
      ProgramInput aInput;
      };
   inline constexpr std::array<SkColor,6> arrColors{
      0xffe64f55,0xffffa34e,0xffffdc61,0xff55d390,0xff59aaff,0xffad83f4};
   inline constexpr std::array<std::string_view,6> arrNames{
      "RED","ORANGE","YELLOW","GREEN","BLUE","VIOLET"};

   /** \brief Local system typeface, using the existing Skia DirectWrite path. */
   inline sk_sp<SkTypeface>& Typeface() {
      static sk_sp<SkTypeface> aFace=[] {
#if defined(SK_BUILD_FOR_WIN)
         auto aManager=SkFontMgr_New_DirectWrite();
         if(aManager) return aManager->matchFamilyStyle("Segoe UI",SkFontStyle());
#endif
         return sk_sp<SkTypeface>{};
         }();
      return aFace;
      }

   /** \brief Antialiased system font fitted to the available width. */
   inline void Text(SkCanvas& aCanvas,std::string_view svText,float flX,float flY,float flScale,
      SkColor uColor,float flMaxWidth=1200) {
      if(svText.empty()) return;
      if(!Typeface()) {
         aoc::graphics::Text(aCanvas,svText,flX,flY,flScale,uColor,flMaxWidth);
         return;
         }
      float flSize=flScale*9.0F;
      SkFont aFont(Typeface(),flSize);
      aFont.setEdging(SkFont::Edging::kAntiAlias);
      aFont.setSubpixel(true);
      auto const flWidth=aFont.measureText(svText.data(),svText.size(),SkTextEncoding::kUTF8);
      if(flWidth>flMaxWidth) {flSize*=flMaxWidth/flWidth;aFont.setSize(flSize);}
      SkPaint aPaint;
      aPaint.setAntiAlias(true);
      aPaint.setColor(uColor);
      aCanvas.drawSimpleText(svText.data(),svText.size(),SkTextEncoding::kUTF8,
         flX,flY+flSize*0.8F,aFont,aPaint);
      }

   /** \brief Local editable ASCII program, never persisted or logged. */
   struct ProgramEditor {
      std::string strProgram,strError;
      std::size_t uCursor{};
      bool bActive{},bSelectAll{};
      void Clear() {
         strProgram.clear();
         uCursor=0;
         bSelectAll=false;
         }
      void Insert(std::string_view svText) {
         if(!std::ranges::all_of(svText,[](unsigned char ch){return arrDecode[ch]<6;})) {
            strError="ONLY LOWERCASE R O Y G B V ARE VALID";
            return;
            }
         if(bSelectAll) Clear();
         strProgram.insert(uCursor,svText);
         uCursor+=svText.size();
         strError.clear();
         }
      };

   /** \brief Draw a bounded view of one editable field. */
   inline void DrawEditor(SkCanvas& aCanvas,ProgramEditor const& aEditor,
      std::string_view svLabel,float flY,float flTime) {
      Rect(aCanvas,36,flY,1000,40,aEditor.bActive?0xff6090ac:0xff38566a,7);
      Rect(aCanvas,38,flY+2,996,36,0xff0c2234,6);
      Text(aCanvas,svLabel,48,flY+11,2.1F,uIce,132);
      constexpr std::size_t uVisible=57;
      auto const uOffset=aEditor.uCursor>=uVisible?aEditor.uCursor-uVisible+1:0;
      std::string_view const svVisible=std::string_view(aEditor.strProgram).substr(uOffset,uVisible);
      if(aEditor.bSelectAll) Rect(aCanvas,190,flY+7,static_cast<float>(svVisible.size())*14.4F,25,0xff355e85,3);
      if(svVisible.empty()) Text(aCanvas,"ENTER SEQUENCE",190,flY+11,2.4F,uIce,830);
      else for(std::size_t uI=0;uI<svVisible.size();++uI) {
         unsigned const uColor=arrDecode[static_cast<unsigned char>(svVisible[uI])];
         Text(aCanvas,svVisible.substr(uI,1),190+static_cast<float>(uI)*14.4F,flY+11,2.4F,
            uColor<6?arrColors[uColor]:uWhite,14.4F);
         }
      if(aEditor.bActive && !aEditor.bSelectAll && std::fmod(flTime,1.0F)<0.6F)
         Rect(aCanvas,190+static_cast<float>(aEditor.uCursor-uOffset)*14.4F,flY+7,2,25,uWhite);
      }

   inline void DrawRun(SkCanvas& aCanvas,ProgramEditor const& aEditor,bool bBusy,bool bCalculateOnly,bool bGreedy) {
      Rect(aCanvas,1048,151,196,84,bBusy?0xff45515c:0xff216653,7);
      Text(aCanvas,bBusy?"BUSY":"RUN / ENTER",1062,180,2.6F,uWhite,170);
      Rect(aCanvas,810,240,220,38,bCalculateOnly?0xff216653:0xff38566a,6);
      Text(aCanvas,bCalculateOnly?"Calculate only: ON":"Calculate only: OFF",822,249,2.2F,uWhite,198);
      Rect(aCanvas,1040,240,204,38,0xff38566a,6);
      Text(aCanvas,bGreedy?"Route: Part Two":"Route: Part One",1052,249,2.2F,uWhite,180);
      Rect(aCanvas,36,240,760,28,0xd90c2234,4);
      Text(aCanvas,aEditor.strError.empty()?std::format("{} CHARACTERS / CTRL V PASTE / CTRL A SELECT ALL",aEditor.strProgram.size()):aEditor.strError,
         45,247,2.1F,aEditor.strError.empty()?uIce:0xffffa34e,740);
      }

   /** \brief Draw a snow-covered pine, independent of the route model. */
   inline void Pine(SkCanvas& aCanvas,float flX,float flY,float flScale) {
      Rect(aCanvas,flX-8*flScale,flY+95*flScale,16*flScale,35*flScale,0xff795941);
      for(int i=0;i<3;++i) {
         float const flTop=flY+i*26*flScale;
         Triangle(aCanvas,flX,flTop,(55+i*26)*flScale,65*flScale,0xff216653);
         Triangle(aCanvas,flX,flTop,(55+i*26)*flScale,22*flScale,0xffd9eef5);
         }
      }

   /** \brief Render the immutable answer and a bounded exact route preview. */
   inline void Draw(SkCanvas& aCanvas,Snapshot const* pSnapshot,std::string_view svStatus,
      float flTime,double flPlayback,bool bPaused,bool bGreedy,bool bCalculateOnly) {
      aCanvas.clear(0xff081a2b);
      for(int i=0;i<24;++i)
         Rect(aCanvas,0,i*17,1280,17,SkColorSetRGB(9+i,25+i*2,44+i*2));
      Circle(aCanvas,1050,100,54,0xfff9e4b7);
      Circle(aCanvas,1070,87,49,0xff172d43);
      for(int i=0;i<9;++i) Pine(aCanvas,35+i*150,195+(i%3)*15,0.75F);
      Rect(aCanvas,0,350,1280,370,0xffd1e5ed);
      for(int i=0;i<7;++i) {
         Rect(aCanvas,0,365+i*22,1280,9,i%2?0xffaecbd4:0xffbfd8e1);
         }
      // Barn and a lit greenhouse in the original winter landscape.
      Rect(aCanvas,820,170,182,155,0xff8a484b,5);
      Triangle(aCanvas,911,115,214,65,0xffcbdfe8);
      Rect(aCanvas,875,239,70,86,0xff412e39,4);
      Rect(aCanvas,839,194,30,30,0xffffd78a,3);
      Rect(aCanvas,952,194,30,30,0xffffd78a,3);
      Rect(aCanvas,1030,245,200,75,0xff568c84,8);
      for(int i=0;i<5;++i) Rect(aCanvas,1040+i*37,252,31,54,0xffb7e5d1,3);
      for(int i=0;i<110;++i)
         Circle(aCanvas,std::fmod(i*173.7F+flTime*(4+i%5),1280.0F),
            std::fmod(i*67.3F+flTime*(12+i%13),350.0F),1.0F+i%3*0.5F,0xa0eafaff);
      Text(aCanvas,"WINTER FIELD RUNNER",34,25,5.4F,uGold,900);
      Text(aCanvas,"BUILDENGINE / DAY 02",36,77,2.8F,uIce);
      Text(aCanvas,"E EDIT / T TEST / W WORK / S DEMO / SPACE PAUSE / R REPLAY / F11 FULLSCREEN",36,110,2.2F,uWhite,1190);
      Text(aCanvas,svStatus,36,132,2.1F,uIce,760);
      if(!pSnapshot) return;
      auto const& aResult=bGreedy?pSnapshot->aGreedy.aResult:pSnapshot->aResult;
      auto const& vecMoves=bGreedy?pSnapshot->vecGreedyPreview:pSnapshot->vecPreview;
      double const flStep=std::min(flPlayback,static_cast<double>(vecMoves.size()));
      auto const uDone=static_cast<std::size_t>(flStep);
      bool const bComplete=bCalculateOnly || uDone==vecMoves.size();
      std::uint64_t uPosition=0,uTarget=0;
      unsigned uColor=0;
      float flFraction=0;
      if(!bComplete) {
         auto const& aMove=vecMoves[uDone];
         uPosition=aMove.uFrom;
         uTarget=aMove.uTo;
         uColor=aMove.uColor;
         flFraction=static_cast<float>(flStep-static_cast<double>(uDone));
         }
      else {
         // For long routes the preview is explicitly bounded, not fabricated.
         uPosition=aResult.uDistance;
         uTarget=uPosition;
         uColor=aResult.uFinalColor;
         }
      auto const uTravelled=uPosition+static_cast<std::uint64_t>(flFraction*static_cast<long double>(uTarget-uPosition));
      auto const uLeft=uTravelled>5?uTravelled-5:0;
      float const flProgress=static_cast<float>(uTravelled-uLeft);
      Rect(aCanvas,20,390,1240,126,0xff233a46,15);
      for(unsigned uI=0;uI<14;++uI) {
         if(uLeft>std::numeric_limits<std::uint64_t>::max()-uI) break;
         auto const uWaypoint=uLeft+uI;
         float const flX=64+uI*86.0F;
         Rect(aCanvas,flX-29,441,58,12,0xff58717a,4);
         Circle(aCanvas,flX,436,21,0xffd0e5ed);
         Circle(aCanvas,flX,436,17,arrColors[arrDecode[static_cast<unsigned char>(pSnapshot->strPeriod[uWaypoint%pSnapshot->strPeriod.size()])]]);
         Circle(aCanvas,flX-5,431,4,0x90ffffff);
         Text(aCanvas,std::format("{}",uWaypoint),flX-28,470,1.8F,uWhite,70);
         }
      float const flRobotX=64+flProgress*86.0F;
      // Detailed robot chassis, tread wheels, sensor eyes and watering nozzle.
      Rect(aCanvas,flRobotX-32,389,64,28,0xff101f2a,12);
      for(int i=0;i<5;++i) {
         Circle(aCanvas,flRobotX-24+i*12,403,7,0xff526879);
         Circle(aCanvas,flRobotX-24+i*12,403,3,0xff9cb9c7);
         }
      Rect(aCanvas,flRobotX-30,379,60,15,0xff527b90,5);
      Rect(aCanvas,flRobotX-27,394,54,4,0xffa4c5d3,2);
      Rect(aCanvas,flRobotX-23,356,46,40,0xff94b9c9,7);
      Rect(aCanvas,flRobotX-20,358,40,6,0xffe1f1f5,3);
      Rect(aCanvas,flRobotX-18,361,36,21,0xff142e40,5);
      Circle(aCanvas,flRobotX-9,371,4,0xff83ffe0);
      Circle(aCanvas,flRobotX+9,371,4,0xff83ffe0);
      Rect(aCanvas,flRobotX-2,345,4,12,0xffd8e9ef);
      Circle(aCanvas,flRobotX,342,5,arrColors[uColor]);
      Rect(aCanvas,flRobotX+20,387,18,5,0xff7897aa,2);
      if(!bPaused && !bComplete)
         for(int i=0;i<5;++i)
            Circle(aCanvas,flRobotX+38+i*4,395+std::fmod(flTime*42+i*9,28.0F),2,0xff66cdfa);
      // Both exact answers remain visible, independently of playback mode.
      Rect(aCanvas,20,530,605,170,0xff132b3b,14);
      Rect(aCanvas,635,530,625,170,0xff132b3b,14);
      Text(aCanvas,"Part One - original program",38,540,2.8F,uIce,565);
      Text(aCanvas,std::format("{}",pSnapshot->aResult.uDistance),38,570,6.0F,uGold,565);
      Text(aCanvas,std::format("{} instructions / {:.4f} ms",pSnapshot->aResult.uInstructions,pSnapshot->flMs),38,628,2.3F,uWhite,565);
      Text(aCanvas,std::format("Final color: {} / 1 copies answer",arrNames[pSnapshot->aResult.uFinalColor]),38,655,2.1F,uIce,565);
      Text(aCanvas,"Part Two - rearranged program",653,540,2.8F,uIce,585);
      Text(aCanvas,std::format("{}",pSnapshot->aGreedy.aResult.uDistance),653,570,6.0F,0xff8ce6b8,585);
      Text(aCanvas,std::format("{} instructions / {:.4f} ms",pSnapshot->aGreedy.aResult.uInstructions,pSnapshot->flGreedyMs),653,628,2.3F,uWhite,585);
      Text(aCanvas,"2 copies answer / P copies rearranged program",653,655,2.1F,uIce,585);
      // Bounded program previews; clipboard always copies the complete output.
      auto PreviewText=[](std::string_view svProgram) -> std::string {
         constexpr std::size_t uLimit=68;
         if(svProgram.size()<=uLimit) return std::string(svProgram);
         return std::string(svProgram.substr(0,uLimit))+"...";
         };
      Rect(aCanvas,20,282,1240,62,0xee132b3b,9);
      Text(aCanvas,"Original: "+PreviewText(Trim(pSnapshot->aInput.strProgram)),35,289,2.4F,uWhite,1210);
      Text(aCanvas,"Reordered: "+PreviewText(pSnapshot->aGreedy.strProgram),35,317,2.4F,0xff8ce6b8,1210);
      Text(aCanvas,bCalculateOnly?"Calculate only - final position":
         bComplete?(aResult.uInstructions>vecMoves.size()?"Preview limit - exact end":"Route complete"):
         std::format("Step {} / {}   Move {} to {}",uDone+1,aResult.uInstructions,uPosition,uTarget),
         35,492,2.1F,uIce,1210);
      }
   }
