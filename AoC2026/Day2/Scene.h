#pragma once
#include "Solver.h"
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
      std::vector<Move> vecPreview;
      double flMs{};
      std::string strSource;
      };
   inline constexpr std::array<SkColor,6> arrColors{
      0xffe64f55,0xffffa34e,0xffffdc61,0xff55d390,0xff59aaff,0xffad83f4};
   inline constexpr std::array<std::string_view,6> arrNames{
      "RED","ORANGE","YELLOW","GREEN","BLUE","VIOLET"};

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
      float flTime,double flPlayback,bool bPaused) {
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
      Text(aCanvas,"T TEST / W WORK / S DEMO / SPACE PAUSE / R REPLAY / F11 FULLSCREEN",36,110,2.2F,uWhite,1190);
      Text(aCanvas,svStatus,36,140,2.4F,uIce,760);
      if(!pSnapshot) return;
      auto const& aResult=pSnapshot->aResult;
      auto const& vecMoves=pSnapshot->vecPreview;
      double const flStep=std::min(flPlayback,static_cast<double>(vecMoves.size()));
      auto const uDone=static_cast<std::size_t>(flStep);
      bool const bComplete=uDone==vecMoves.size();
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
      auto const uLeft=uPosition>5?uPosition-5:0;
      float const flProgress=static_cast<float>(uPosition-uLeft)+
         flFraction*static_cast<float>(uTarget-uPosition);
      Rect(aCanvas,20,390,1240,126,0xff233a46,15);
      for(unsigned uI=0;uI<14;++uI) {
         if(uLeft>std::numeric_limits<std::uint64_t>::max()-uI) break;
         auto const uWaypoint=uLeft+uI;
         float const flX=64+uI*86.0F;
         Rect(aCanvas,flX-29,441,58,12,0xff58717a,4);
         Circle(aCanvas,flX,436,17,arrColors[uWaypoint%6]);
         Text(aCanvas,std::format("{}",uWaypoint),flX-28,470,1.8F,uWhite,70);
         }
      float const flRobotX=64+flProgress*86.0F;
      // Robot, treads, sensor eyes, watering nozzle and animated droplets.
      Rect(aCanvas,flRobotX-27,394,54,18,0xff101f2a,8);
      Rect(aCanvas,flRobotX-23,356,46,45,0xff94b9c9,7);
      Rect(aCanvas,flRobotX-18,361,36,21,0xff142e40,5);
      Circle(aCanvas,flRobotX-9,371,4,0xff83ffe0);
      Circle(aCanvas,flRobotX+9,371,4,0xff83ffe0);
      Rect(aCanvas,flRobotX-2,345,4,12,0xffd8e9ef);
      Circle(aCanvas,flRobotX,342,5,arrColors[uColor]);
      Rect(aCanvas,flRobotX+20,387,18,5,0xff7897aa,2);
      if(!bPaused && !bComplete)
         for(int i=0;i<5;++i)
            Circle(aCanvas,flRobotX+38+i*4,395+std::fmod(flTime*42+i*9,28.0F),2,0xff66cdfa);
      Rect(aCanvas,20,530,1240,170,0xff132b3b,14);
      Text(aCanvas,"EXACT TOTAL DISTANCE",38,547,2.8F,uGold);
      Text(aCanvas,std::format("{}",aResult.uDistance),38,580,6.0F,uGold,660);
      Text(aCanvas,std::format("INSTRUCTIONS {} / CYCLES {}",aResult.uInstructions,aResult.uCycles),38,633,2.4F,uWhite,670);
      Text(aCanvas,std::format("FINAL COLOR {} / {:.4f} MS",arrNames[aResult.uFinalColor],pSnapshot->flMs),38,659,2.2F,uIce,670);
      Text(aCanvas,bComplete?"ROUTE COMPLETE":bPaused?"PREVIEW PAUSED":"ROUTE PREVIEW",746,548,2.8F,uIce);
      if(bComplete) {
         Text(aCanvas,std::format("FINAL POSITION {}",aResult.uDistance),746,579,2.5F,uWhite,485);
         if(aResult.uInstructions>vecMoves.size())
            Text(aCanvas,"PREVIEW LIMIT / JUMP TO EXACT END",746,608,2.2F,uIce,485);
         }
      else {
         Text(aCanvas,std::format("STEP {} / {}",uDone+1,aResult.uInstructions),746,579,2.5F,uWhite,485);
         Text(aCanvas,std::format("{} TO {} / MOVE {}",uPosition,uTarget,uTarget-uPosition),746,608,2.4F,uWhite,485);
         }
      Text(aCanvas,"C COPY ANSWER / R REPLAY",746,650,2.3F,uGold,485);
      Text(aCanvas,pSnapshot->strSource,746,675,1.9F,uIce,485);
      }
   }
