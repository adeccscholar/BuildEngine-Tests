// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// BuildEngine Algorithm Laboratory / adecc Scholar / Shared infrastructure
// Independent technical showcase using the managed BuildEngine stack and
// adecc-core-lib; reuse and generalization of earlier routines.
// Advent of Code is referenced only; no protected source content or design
// is reproduced. Not affiliated with or endorsed by Advent of Code.
// Legal: https://adventofcode.com/2026/about
// Skia 153 | Google and contributors | BSD-3-Clause; bundled notices apply
// See AoC2026/ATTRIBUTION.md.

#pragma once
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRect.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <string_view>

namespace aoc::graphics {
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

   }
