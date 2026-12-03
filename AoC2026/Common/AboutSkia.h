// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// BuildEngine Algorithm Laboratory / adecc Scholar
// Independent showcase; see AoC2026/ATTRIBUTION.md for legal information and credits.

#pragma once
#include "AboutInfo.h"
#include "SkiaPrimitives.h"
#include <cmath>
#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkTypeface.h"
#include "include/core/SkFontStyle.h"
#if defined(SK_BUILD_FOR_WIN)
#include "include/ports/SkTypeface_win.h"
#endif

namespace aoc::about {
   /** \brief Reusable scrollable modal with fixed heading and clipped annotations. */
   inline void DrawDialog(SkCanvas& aCanvas,Dialog& aDialog,std::string_view svTitle,
      std::span<Library const> aLibraries,std::string_view svPuzzle) {
      using aoc::graphics::Rect;
      if(!aDialog.bOpen) return;
      Rect(aCanvas,0,0,1280,720,0xd0081725);
      Rect(aCanvas,112,54,1056,612,0xff142b3b,14);
      sk_sp<SkTypeface> aFace;
#if defined(SK_BUILD_FOR_WIN)
      if(auto aManager=SkFontMgr_New_DirectWrite())
         aFace=aManager->matchFamilyStyle("Segoe UI",SkFontStyle());
#endif
      auto Text=[&](std::string_view svText,float flX,float flY,float flSize,SkColor uColor,float flMax=950) {
         if(!aFace) {
            aoc::graphics::Text(aCanvas,svText,flX,flY,flSize/9,uColor,flMax);
            return;
            }
         SkFont aFont(aFace,flSize);
         aFont.setEdging(SkFont::Edging::kAntiAlias);
         aFont.setSubpixel(true);
         auto const flWidth=aFont.measureText(svText.data(),svText.size(),SkTextEncoding::kUTF8);
         if(flWidth>flMax) {flSize*=flMax/flWidth;aFont.setSize(flSize);}
         SkPaint aPaint;
         aPaint.setColor(uColor);
         aPaint.setAntiAlias(true);
         aCanvas.drawSimpleText(svText.data(),svText.size(),SkTextEncoding::kUTF8,
            flX,flY+flSize*.8F,aFont,aPaint);
         };
      Text("BuildEngine / adecc Scholar",140,70,23,0xff8ce6b8);
      Text(svTitle,140,100,34,0xffffd78a);
      Text("About this showcase | Library annotations and attribution",140,145,20,0xffd5efff);
      // Measure and draw with identical wrapping. Scroll range follows actual content.
      auto Content=[&](bool bDraw,float flY) -> float {
         auto Wrap=[&](std::string_view svText,SkColor uColor) {
            while(!svText.empty()) {
               auto uEnd=std::min<std::size_t>(95,svText.size());
               if(uEnd<svText.size()) {
                  auto const uSpace=svText.rfind(' ',uEnd);
                  if(uSpace!=std::string_view::npos && uSpace) uEnd=uSpace;
                  }
               if(bDraw) Text(svText.substr(0,uEnd),150,flY,20,uColor);
               flY+=25;
               svText.remove_prefix(uEnd);
               if(!svText.empty() && svText.front()==' ') svText.remove_prefix(1);
               }
            };
         Wrap(svMission,0xffe6f0f3);
         flY+=10;
         Wrap(svPolicy,0xffd5efff);
         if(bDraw) Text(svPuzzle,150,flY,18,0xff8ce6b8);
         flY+=36;
         for(auto const& aLib:aLibraries) {
            if(bDraw) {
               Rect(aCanvas,145,flY-4,976,116,0xff203d4e,8);
               Text(std::string(aLib.svName)+" / "+std::string(aLib.svVersion),160,flY+3,23,0xffffd78a);
               Text(aLib.svAuthor,160,flY+31,19,0xffe6f0f3);
               Text(aLib.svLicense,160,flY+53,19,0xff8ce6b8);
               Text(aLib.svUse,160,flY+75,18,0xffe6f0f3);
               Text(aLib.svUrl,160,flY+95,16,0xffb0d7e3);
               }
            flY+=126;
            }
         Wrap(svNotices,0xffb0d7e3);
         return flY+10;
         };
      float const flTotal=Content(false,0);
      aDialog.iMaxScroll=std::max(0,static_cast<int>(std::ceil(flTotal-414)));
      aDialog.iScroll=std::clamp(aDialog.iScroll,0,aDialog.iMaxScroll);
      aCanvas.save();
      aCanvas.clipRect(SkRect::MakeXYWH(140,184,1000,420));
      Content(true,190-static_cast<float>(aDialog.iScroll));
      aCanvas.restore();
      Rect(aCanvas,1137,184,5,420,0xff375366,2);
      float const flThumb=420*std::min(1.0F,414/flTotal);
      float const flOffset=aDialog.iMaxScroll?(420-flThumb)*aDialog.iScroll/aDialog.iMaxScroll:0;
      Rect(aCanvas,1137,184+flOffset,5,flThumb,0xff8ce6b8,2);
      Text("Wheel / arrows / Page Up / Page Down to scroll | F1 / Esc / Enter to close",140,626,19,0xffd5efff);
      }
   }
