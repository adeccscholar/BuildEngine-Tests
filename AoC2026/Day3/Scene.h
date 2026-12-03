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
#include "Rotated.h"
#include "../Common/SkiaPrimitives.h"
#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkTypeface.h"
#include "include/core/SkFontStyle.h"
#if defined(SK_BUILD_FOR_WIN)
#include "include/ports/SkTypeface_win.h"
#endif
#include <format>
#include <memory>

namespace aoc::forest_scene {
   using namespace day3;
   using namespace aoc::graphics;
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


   struct Snapshot {
      Forest aGrid;
      Result aResult;
      double flMs{};
      RotatedResult aRotated;
      double flRotatedMs{};
      std::uint64_t uTotal{};
      std::string strSource;
      std::size_t uOverviewW{},uOverviewH{};
      std::vector<float> vecDensity;
      };

   // A screen-sized density pyramid base, computed once off the UI thread.
   inline void BuildOverview(Snapshot& aData) {
      auto const uW=aData.aGrid.Width(),uH=aData.aGrid.Height();
      aData.uOverviewW=std::min<std::size_t>(800,uW);
      aData.uOverviewH=std::min<std::size_t>(480,uH);
      aData.vecDensity.resize(aData.uOverviewW*aData.uOverviewH);
      oneapi::tbb::parallel_for(std::size_t{0},aData.uOverviewH,[&](std::size_t uY) {
         auto const uY0=uY*uH/aData.uOverviewH,uY1=(uY+1)*uH/aData.uOverviewH;
         for(std::size_t uX=0;uX<aData.uOverviewW;++uX) {
            auto const uX0=uX*uW/aData.uOverviewW,uX1=(uX+1)*uW/aData.uOverviewW;
            std::size_t uTrees=0;
            for(auto uRow=uY0;uRow<uY1;++uRow) {
               auto const aRow=aData.aGrid.Row(uRow);
               for(auto uCol=uX0;uCol<uX1;++uCol) uTrees+=aRow[uCol]==EForest::Tree;
               }
            aData.vecDensity[uY*aData.uOverviewW+uX]=static_cast<float>(static_cast<double>(uTrees)/((uY1-uY0)*(uX1-uX0)));
            }
         });
      }

   struct Camera {
      double flX{},flY{},flZoom{1};
      };

   inline void Draw(SkCanvas& aCanvas,Snapshot const* pData,Camera const& aCamera,
      std::string_view svStatus,bool bExamples,std::size_t uSelected,unsigned uMode,unsigned uChart) {
      aCanvas.clear(0xff0a1e22);
      Rect(aCanvas,0,0,1280,98,0xff102d32);
      Text(aCanvas,"MISTWOOD / SQUARE EXPLORER",24,12,4.6F,uIce,1100);
      Text(aCanvas,"T Test / W Work / S Demo / R Reload / Wheel Zoom / Drag Pan / H Fit / F Squares / Tab Mode / G Chart / Arrows Sample / 1 2 Copy / F11",24,66,2.1F,uWhite,1232);
      Text(aCanvas,svStatus,24,105,2.2F,uGold,1230);
      if(!pData) return;
      auto const& a=*pData;
      double const flFit=std::min(900.0/a.aGrid.Width(),540.0/a.aGrid.Height());
      double const flCell=flFit*aCamera.flZoom;
      double const flLeft=20+450-(a.aGrid.Width()/2.0+aCamera.flX)*flCell;
      double const flTop=145+270-(a.aGrid.Height()/2.0+aCamera.flY)*flCell;
      Rect(aCanvas,20,145,900,540,0xff233a37,8);
      aCanvas.save();
      aCanvas.clipRect(SkRect::MakeXYWH(20,145,900,540));
      if(flCell<2.0) {

         for(std::size_t uY=0;uY<a.uOverviewH;++uY) {
            auto const flY=flTop+(uY*a.aGrid.Height()/a.uOverviewH)*flCell;
            auto const flTileH=((uY+1)*a.aGrid.Height()/a.uOverviewH-uY*a.aGrid.Height()/a.uOverviewH)*flCell;
            if(flY+flTileH<145 || flY>685) continue;
            for(std::size_t uX=0;uX<a.uOverviewW;++uX) {
               auto const flX=flLeft+(uX*a.aGrid.Width()/a.uOverviewW)*flCell;
               auto const flTileW=((uX+1)*a.aGrid.Width()/a.uOverviewW-uX*a.aGrid.Width()/a.uOverviewW)*flCell;
               if(flX+flTileW<20 || flX>920) continue;
               float const flD=a.vecDensity[uY*a.uOverviewW+uX];
               Rect(aCanvas,static_cast<float>(flX),static_cast<float>(flY),
                  static_cast<float>(flTileW),static_cast<float>(flTileH),
                  SkColorSetRGB(35+static_cast<int>(25*flD),55+static_cast<int>(135*flD),47+static_cast<int>(65*flD)));
               }
            }
         }
      else {
         auto Bound=[](double flValue,std::size_t uMax) -> std::size_t {
            return static_cast<std::size_t>(std::clamp(flValue,0.0,static_cast<double>(uMax)));
            };
         auto const uX0=Bound(std::floor((20-flLeft)/flCell),a.aGrid.Width());
         auto const uX1=Bound(std::ceil((920-flLeft)/flCell),a.aGrid.Width());
         auto const uY0=Bound(std::floor((145-flTop)/flCell),a.aGrid.Height());
         auto const uY1=Bound(std::ceil((685-flTop)/flCell),a.aGrid.Height());
         for(auto uY=uY0;uY<uY1;++uY) {
            auto const aRow=a.aGrid.Row(uY);
            for(auto uX=uX0;uX<uX1;++uX) {
               float const flX=static_cast<float>(flLeft+uX*flCell),flY=static_cast<float>(flTop+uY*flCell);
               float const flS=static_cast<float>(flCell);
               Rect(aCanvas,flX,flY,flS,flS,0xff30443b);
               if(aRow[uX]==EForest::Tree) {
                  if(flS>=9) {
                     Rect(aCanvas,flX+flS*.46F,flY+flS*.61F,flS*.1F,flS*.27F,0xffa07a50);
                     Triangle(aCanvas,flX+flS*.5F,flY+flS*.08F,flS*.86F,flS*.7F,0xff1a9870);
                     Triangle(aCanvas,flX+flS*.5F,flY+flS*.08F,flS*.52F,flS*.28F,0xff8ad1ae);
                     }
                  else Circle(aCanvas,flX+flS*.5F,flY+flS*.5F,flS*.42F,0xff4bc58a);
                  }
               }
            }
         }
      if(bExamples) {
         SkPaint aPaint;
         aPaint.setAntiAlias(true);
         aPaint.setStyle(SkPaint::kStroke_Style);
         std::size_t uIndex=0;
         auto Outline=[&](std::array<GridPoint,4> const& arrCorners,SkColor uColor) {
            bool const bSelected=uIndex++==uSelected;
            aPaint.setColor(bSelected?uGold:uColor);
            aPaint.setStrokeWidth(bSelected?3.0F:1.0F);
            SkPathBuilder aPath;
            for(std::size_t uI=0;uI<arrCorners.size();++uI) {
               auto const& aCorner=arrCorners[uI];
               float const flX=static_cast<float>(flLeft+(aCorner.x+.5)*flCell);
               float const flY=static_cast<float>(flTop+(aCorner.y+.5)*flCell);
               if(!uI) aPath.moveTo(flX,flY);
               else aPath.lineTo(flX,flY);
               }
            aPath.close();
            aCanvas.drawPath(aPath.detach(),aPaint);
            };
         if(uMode!=1)
            for(auto const& aSquare:a.aResult.vecExamples) {
               auto const [uX,uY]=aSquare.aOrigin;
               auto const uD=aSquare.uSide;
               Outline({{{uX,uY},{uX+uD,uY},{uX+uD,uY+uD},{uX,uY+uD}}},0x7087e7d0);
               }
         if(uMode!=0)
            for(auto const& aSquare:a.aRotated.vecExamples)
               Outline(aSquare.Corners(),0x90f4a8f4);
         }
      aCanvas.restore();
      Rect(aCanvas,936,145,324,540,0xff102d32,12);
      Text(aCanvas,"PART ONE / AXIS ALIGNED",952,158,2.1F,uIce,292);
      Text(aCanvas,std::format("{}",a.aResult.uSquares),952,181,4.0F,uGold,292);
      Text(aCanvas,"PART TWO / ALL ROTATIONS",952,222,2.1F,uIce,292);
      Text(aCanvas,std::format("{}",a.uTotal),952,245,4.5F,0xff8ce6b8,292);
      Text(aCanvas,std::format("{} rotated only",a.aRotated.uSquares),952,294,2.2F,0xfff4a8f4,292);
      Text(aCanvas,std::format("{} x {} / {} trees",a.aGrid.Width(),a.aGrid.Height(),a.aResult.uTrees),952,322,2.0F,uWhite,292);
      Text(aCanvas,std::format("Axis {:.3f} / rotated {:.3f} ms",a.flMs,a.flRotatedMs),952,347,2.0F,uIce,292);
      Text(aCanvas,flCell<2?"Density overview":"Exact cell view",952,372,2.0F,uIce,292);
      Text(aCanvas,uMode==0?"Axis overlay":uMode==1?"Rotated overlay":"All overlays",952,397,2.1F,uGold,292);
      Text(aCanvas,"COUNTS BY BOUNDING EXTENT",952,423,2.0F,uGold,292);
      auto const& vec=uMode==1?a.aRotated.vecByExtent:a.aResult.vecBySide;
      auto Value=[&](std::size_t uI) -> std::uint64_t {
         return uMode==2?AddChecked(a.aResult.vecBySide[uI],a.aRotated.vecByExtent[uI]):vec[uI];
         };
      constexpr std::size_t uBars=96;
      std::array<long double,uBars> arrValues{};
      auto const uN=vec.size()>1?std::min(uBars,vec.size()-1):0;
      long double flMax=uChart==2?1.0L:0.0L;
      for(std::size_t uI=0;uI<uN;++uI) {
         auto const uFirst=1+uI*(vec.size()-1)/uN,uLast=1+(uI+1)*(vec.size()-1)/uN;
         std::uint64_t uSum=0,uPeak=0;
         long double flPossible=0;
         for(auto uD=uFirst;uD<uLast;++uD) {
            auto const uCount=Value(uD);
            uSum=AddChecked(uSum,uCount);
            uPeak=std::max(uPeak,uCount);
            auto const uOrientations=uMode==0?std::size_t{1}:uMode==1?uD-1:uD;
            flPossible+=static_cast<long double>(a.aGrid.Width()-uD)*
               static_cast<long double>(a.aGrid.Height()-uD)*uOrientations;
            }
         arrValues[uI]=uChart==0?static_cast<long double>(uSum):
            uChart==1?static_cast<long double>(uPeak):
            flPossible>0?static_cast<long double>(uSum)/flPossible:0.0L;
         flMax=std::max(flMax,arrValues[uI]);
         }
      if(flMax>0)
         for(std::size_t uI=0;uI<uN;++uI) {
            float const flH=88.0F*static_cast<float>(arrValues[uI]/flMax);
            if(flH>0) Rect(aCanvas,952+292.0F*uI/uN,548-flH,std::max(1.0F,292.0F/uN-1),flH,0xff4bc58a);
            }
      Text(aCanvas,uChart==0?"Sum per extent bin":uChart==1?"Peak per extent bin":"Normalized / 0-100%",952,555,1.9F,uIce,292);
      Text(aCanvas,uChart==2?"100% = every possible square":std::format("Max bin: {:.0f}",static_cast<double>(flMax)),952,572,1.7F,uIce,292);
      auto const uAxisCount=uMode==1?0:a.aResult.vecExamples.size();
      auto const uRotatedCount=uMode==0?0:a.aRotated.vecExamples.size();
      Text(aCanvas,std::format("{} sample overlays / not exhaustive",uAxisCount+uRotatedCount),952,590,2.0F,uWhite,292);
      if(uSelected<uAxisCount) {
         auto const& aSquare=a.aResult.vecExamples[uSelected];
         Text(aCanvas,std::format("Sample {} / side {}",uSelected+1,aSquare.uSide),952,620,2.1F,uGold,292);
         }
      else if(uSelected-uAxisCount<uRotatedCount) {
         auto const& aSquare=a.aRotated.vecExamples[uSelected-uAxisCount];
         Text(aCanvas,std::format("Sample {} / a={} b={}",uSelected+1,aSquare.uA,aSquare.uB),952,620,2.1F,uGold,292);
         }
      Text(aCanvas,a.strSource,952,655,1.8F,uIce,292);
      }
   }
