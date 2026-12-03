// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// 
// BuildEngine Algorithm Laboratory / adecc Scholar / Day 1
// Independent educational and technical showcase of BuildEngine and adecc-core-lib.
// External Advent of Code puzzle references demonstrate the managed native C++ stack,
// mathematical algorithms, performance, reusable architecture and visualization.
// Routines from previous years are reused and generalized where appropriate.
// Advent of Code is a registered trademark in the United States. Its original content,
// design elements, language, styles and concept are protected. This independent project
// only references individual puzzles; no original descriptions, supplied examples,
// personal inputs or protected design elements are reproduced or redistributed.
// Not affiliated with, sponsored by or endorsed by Advent of Code.
// Source: https://adventofcode.com/2026/day/1
// Legal: https://adventofcode.com/2026/about
// 
// Direct showcase component credits (not a complete binary dependency closure):
// adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
// Boost.Unordered 1.92.0 | Boost community | BSL-1.0
// oneTBB 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0
// SDL2 2.32.10 | Sam Lantinga and contributors | Zlib
// Skia 153 | Google and contributors | BSD-3-Clause; bundled notices apply
// Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

#pragma once
#include "../Day1/HolidayAnswers.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRect.h"
#include <cmath>
#include <cctype>
#include <format>

namespace aoc::holiday {
   using namespace day1;
   struct Snapshot {
      TopResult aMost;
      LeastAnswer aLeast;
      std::size_t uRecords{},uUnique{};
      double flMs{};
      std::string strSource;
      };

   // Self-contained original bitmap lettering, independent of installed fonts.
   inline constexpr std::array<std::array<unsigned char,7>,36> arrGlyphs{{
      {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
      {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
      {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
      {14,17,17,15,1,1,14},
      {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
      {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
      {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
      {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
      {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
      {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
      {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
      {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
      {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}}};

   inline void Rect(SkCanvas& aCanvas,float flX,float flY,float flW,float flH,SkColor uColor,float flRadius=0) {
      SkPaint aPaint;
      aPaint.setAntiAlias(true);
      aPaint.setColor(uColor);
      aCanvas.drawRoundRect(SkRect::MakeXYWH(flX,flY,flW,flH),flRadius,flRadius,aPaint);
      }

   inline void Circle(SkCanvas& aCanvas,float flX,float flY,float flR,SkColor uColor) {
      SkPaint aPaint;
      aPaint.setAntiAlias(true);
      aPaint.setColor(uColor);
      aCanvas.drawCircle(flX,flY,flR,aPaint);
      }

   inline void Triangle(SkCanvas& aCanvas,float flX,float flY,float flW,float flH,SkColor uColor) {
      SkPathBuilder aPath;
      aPath.moveTo(flX,flY);
      aPath.lineTo(flX-flW/2,flY+flH);
      aPath.lineTo(flX+flW/2,flY+flH);
      aPath.close();
      SkPaint aPaint;
      aPaint.setAntiAlias(true);
      aPaint.setColor(uColor);
      aCanvas.drawPath(aPath.detach(),aPaint);
      }

   inline void Text(SkCanvas& aCanvas,std::string_view svText,float flX,float flY,float flScale,
      SkColor uColor,float flMaxWidth=1200) {
      if(svText.empty()) return;
      flScale=std::min(flScale,flMaxWidth/(6.0F*static_cast<float>(svText.size())));
      for(char ch:svText) {
         char const chUpper=static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
         std::array<unsigned char,7> arrRows{};
         if(chUpper>='0' && chUpper<='9') arrRows=arrGlyphs[chUpper-'0'];
         else if(chUpper>='A' && chUpper<='Z') arrRows=arrGlyphs[10+chUpper-'A'];
         else if(chUpper=='-') arrRows={0,0,0,31,0,0,0};
         else if(chUpper=='=') arrRows={0,0,31,0,31,0,0};
         else if(chUpper=='.') arrRows={0,0,0,0,0,6,6};
         else if(chUpper==':') arrRows={0,6,6,0,6,6,0};
         else if(chUpper=='/') arrRows={1,2,2,4,8,8,16};
         else if(chUpper=='?') arrRows={14,17,1,2,4,0,4};
         else if(chUpper!=' ') arrRows={0,0,0,0,0,0,4};
         for(int iY=0;iY<7;++iY)
            for(int iX=0;iX<5;++iX)
               if(arrRows[iY]&(1u<<(4-iX)))
                  Rect(aCanvas,flX+iX*flScale,flY+iY*flScale,flScale,flScale,uColor);
         flX+=6*flScale;
         }
      }

   inline constexpr SkColor uGold=0xffffd78a,uIce=0xffd5efff,uWhite=0xfff8f3e5;

   inline void Tree(SkCanvas& aCanvas,float flX,float flY,float flTime) {
      Rect(aCanvas,flX-12,flY+168,24,45,0xff784e37);
      for(int i=0;i<4;++i)
         Triangle(aCanvas,flX,flY+i*36,90+i*42,90, i%2?0xff145649:0xff207560);
      for(int i=0;i<15;++i) {
         float const flY2=flY+40+(i*29%145);
         float const flX2=flX+((i*71%100)-50)*(flY2-flY)/150;
         Circle(aCanvas,flX2,flY2,4+std::sin(flTime*2+i),i%2?uGold:0xffed7276);
         }
      Circle(aCanvas,flX,flY,10,uGold);
      }

   inline void Candle(SkCanvas& aCanvas,float flX,float flY,float flTime) {
      Rect(aCanvas,flX-8,flY,16,44,0xffc8464a,4);
      float const flR=8+2*std::sin(flTime*8+flX);
      Circle(aCanvas,flX,flY-12,flR*2,0x24ffbd68);
      Circle(aCanvas,flX,flY-10,flR,0xffffa43a);
      Circle(aCanvas,flX,flY-9,flR*0.5F,0xfffff0a3);
      }

   inline void Group(SkCanvas& aCanvas,float flX,TopResult const& aAnswer,bool bRare) {
      auto const uAccent=bRare?uIce:uGold;
      Rect(aCanvas,flX,200,600,370,0xe8152639,18);
      Text(aCanvas,bRare?"PART TWO / RARE CARGO":"PART ONE / COMMON CARGO",flX+24,222,3,uAccent,552);
      for(std::size_t uI=0;uI<3;++uI) {
         auto const& aEntry=aAnswer.arrTop[uI];
         float const flLeft=flX+24+188*static_cast<float>(uI);
         // Equal-sized crates keep all IDs legible; the bar encodes counts.
         Rect(aCanvas,flLeft,290,176,112,bRare?0xff356479:0xff9a5c35,8);
         Rect(aCanvas,flLeft+8,298,160,96,bRare?0xff497e92:0xffb77947,5);
         Rect(aCanvas,flLeft+76,290,24,112,bRare?0xffb1d6e5:0xffe6bd77);
         Rect(aCanvas,flLeft+12,320,152,45,0xff182d3e,4);
         Text(aCanvas,std::format("{}",aEntry.uId),flLeft+20,330,3.8F,uWhite,136);
         Text(aCanvas,std::format("COUNT {}",aEntry.uCount),flLeft+4,414,2.4F,uWhite,168);
         auto const uMax=std::max({aAnswer.arrTop[0].uCount,aAnswer.arrTop[1].uCount,aAnswer.arrTop[2].uCount});
         Rect(aCanvas,flLeft,443,176,6,0xff33485a,3);
         Rect(aCanvas,flLeft,443,176*static_cast<float>(static_cast<double>(aEntry.uCount)/uMax),6,uAccent,3);
         }
      Text(aCanvas,std::format("{} X {} X {}",aAnswer.arrTop[0].uId,aAnswer.arrTop[1].uId,aAnswer.arrTop[2].uId),flX+24,472,3,uWhite,552);
      Text(aCanvas,std::format("= {}",aAnswer.uProduct),flX+24,510,5,uAccent,552);
      }

   inline void Draw(SkCanvas& aCanvas,Snapshot const* pSnapshot,std::string_view svStatus,float flTime) {
      aCanvas.clear(0xff081827);
      for(int i=0;i<22;++i)
         Rect(aCanvas,0,i*30,1280,30,SkColorSetRGB(8+i/2,24+i,39+i));
      for(int i=0;i<120;++i) {
         float const flX=std::fmod(i*173.7F+flTime*(4+i%5),1280.0F);
         float const flY=std::fmod(i*67.3F+flTime*(12+i%13),720.0F);
         Circle(aCanvas,flX,flY,1.0F+i%3*0.55F,0x90d5efff);
         }
      Text(aCanvas,"HOLIDAY CARGO",36,26,6,uGold,850);
      Text(aCanvas,"BUILDENGINE / DAY 01",38,84,3,uIce);
      Tree(aCanvas,1150,5,flTime);
      Candle(aCanvas,1000,100,flTime);
      Candle(aCanvas,1040,112,flTime+1);
      Text(aCanvas,"T TEST / W WORK / S SYNTHETIC / R REPLAY / F11 FULLSCREEN",38,145,2.5F,uWhite,940);
      Text(aCanvas,svStatus,38,176,2.4F,uIce,1180);
      if(pSnapshot) {
         Group(aCanvas,28,pSnapshot->aMost,false);
         if(pSnapshot->aLeast.optResult) Group(aCanvas,652,*pSnapshot->aLeast.optResult,true);
         else {
            Rect(aCanvas,652,200,600,370,0xe8152639,18);
            Text(aCanvas,"PART TWO / RARE CARGO",676,222,3,uIce,552);
            Text(aCanvas,"NO UNIQUE ANSWER",676,320,4,uGold,552);
            Text(aCanvas,pSnapshot->aLeast.strError,676,380,2.5F,uWhite,552);
            }
         Text(aCanvas,std::format("RECORDS {} / UNIQUE {} / {:.3f} MS",pSnapshot->uRecords,pSnapshot->uUnique,pSnapshot->flMs),38,600,3,uWhite,1200);
         Text(aCanvas,"THREADLOCAL / BOOST / ONETBB / 16 KIB / SDL2 / SKIA",38,636,2.8F,uIce,1200);
         Text(aCanvas,pSnapshot->strSource,38,674,2.2F,uWhite,1200);
         }
      }
   }
