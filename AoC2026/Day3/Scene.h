#pragma once
#include "Solver.h"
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
      std::string_view svStatus,bool bExamples,std::size_t uSelected) {
      aCanvas.clear(0xff0a1e22);
      Rect(aCanvas,0,0,1280,98,0xff102d32);
      Text(aCanvas,"MISTWOOD / SQUARE EXPLORER",24,12,4.6F,uIce,1100);
      Text(aCanvas,"T Test / W Work / S Demo / R Reload / Wheel Zoom / Drag Pan / H Fit / F Squares / Arrows Sample / C Copy / F11",24,66,2.1F,uWhite,1232);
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
         for(std::size_t uI=0;uI<a.aResult.vecExamples.size();++uI) {
            auto const& aSquare=a.aResult.vecExamples[uI];
            float const flX=static_cast<float>(flLeft+(aSquare.aOrigin.x+.5)*flCell);
            float const flY=static_cast<float>(flTop+(aSquare.aOrigin.y+.5)*flCell);
            float const flSide=static_cast<float>(aSquare.uSide*flCell);
            aPaint.setColor(uI==uSelected?uGold:0x7087e7d0);
            aPaint.setStrokeWidth(uI==uSelected?3.0F:1.0F);
            aCanvas.drawRect(SkRect::MakeXYWH(flX,flY,flSide,flSide),aPaint);
            }
         }
      aCanvas.restore();
      Rect(aCanvas,936,145,324,540,0xff102d32,12);
      Text(aCanvas,"EXACT SQUARE COUNT",952,162,2.5F,uIce,292);
      Text(aCanvas,std::format("{}",a.aResult.uSquares),952,198,5.2F,uGold,292);
      Text(aCanvas,std::format("{} x {} cells",a.aGrid.Width(),a.aGrid.Height()),952,260,2.4F,uWhite,292);
      Text(aCanvas,std::format("{} trees",a.aResult.uTrees),952,290,2.4F,uWhite,292);
      Text(aCanvas,std::format("{:.3f} ms / oneTBB",a.flMs),952,320,2.4F,uIce,292);
      Text(aCanvas,flCell<2?"Density overview":"Exact cell view",952,350,2.3F,uIce,292);
      Text(aCanvas,std::format("Zoom {:.2f}x",aCamera.flZoom),952,380,2.3F,uWhite,292);
      Text(aCanvas,"SQUARES BY SIDE LENGTH",952,416,2.2F,uGold,292);
      auto const& vec=a.aResult.vecBySide;
      auto const uMax=vec.empty()?0:*std::ranges::max_element(vec);
      if(uMax && vec.size()>1) {
         constexpr std::size_t uBars=96;
         auto const uN=std::min(uBars,vec.size()-1);
         for(std::size_t uI=0;uI<uN;++uI) {
            auto const uFirst=1+uI*(vec.size()-1)/uN,uLast=1+(uI+1)*(vec.size()-1)/uN;
            auto const uPeak=*std::max_element(vec.begin()+uFirst,vec.begin()+uLast);
            float const flH=100.0F*static_cast<float>(static_cast<double>(uPeak)/uMax);
            Rect(aCanvas,952+292.0F*uI/uN,548-flH,std::max(1.0F,292.0F/uN-1),flH,0xff4bc58a);
            }
         }
      Text(aCanvas,"Peak count per side bin",952,555,1.9F,uIce,292);
      Text(aCanvas,std::format("{} sample overlays / not exhaustive",a.aResult.vecExamples.size()),952,590,2.1F,uWhite,292);
      if(!a.aResult.vecExamples.empty()) {
         auto const& aSquare=a.aResult.vecExamples[std::min(uSelected,a.aResult.vecExamples.size()-1)];
         Text(aCanvas,std::format("Sample {} / side {}",uSelected+1,aSquare.uSide),952,620,2.1F,uGold,292);
         }
      Text(aCanvas,a.strSource,952,655,1.8F,uIce,292);
      }
   }
