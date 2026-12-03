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

#include "../Common/AboutSkia.h"
#include "Scene.h"
#include "Greedy.h"
#include "../Common/Input.h"
#include "../Common/Measure.h"
#include "include/core/SkImageInfo.h"
#include "include/core/SkSurface.h"
#include "include/core/SkPixmap.h"
#include <SDL.h>
#include <future>
#include <memory>
#include <optional>
#include <iostream>
#include <chrono>
#include <filesystem>

namespace {
   using namespace aoc::farm;
   /** \brief Analyze owned or borrowed program bytes and build a bounded preview. */
   Snapshot AnalyzeProgram(ProgramInput aInput,std::string strSource,bool bCalculateOnly) {
      Track const aTrack(aInput.strWaypoints);
      auto const svProgram=Trim(aInput.strProgram);
      auto [aResult,flMs]=aoc::Measure([&]{return Solve(aTrack,svProgram);});
      Snapshot aSnapshot;
      aSnapshot.aResult=aResult;
      aSnapshot.flMs=flMs;
      auto [aGreedy,flGreedyMs]=aoc::Measure([&]{return Rearrange(aTrack,svProgram);});
      aSnapshot.aGreedy=std::move(aGreedy);
      aSnapshot.flGreedyMs=flGreedyMs;
      aSnapshot.strSource=std::move(strSource);
      aSnapshot.strPeriod=aTrack.Period();
      auto Preview=[&](std::string_view svRoute,std::vector<Move>& vecMoves) {
         if(bCalculateOnly) return;
         auto const uPreview=std::min<std::size_t>(96,svRoute.size());
         vecMoves.reserve(uPreview);
         std::uint64_t uPosition=0;
         for(char ch:svRoute.substr(0,uPreview)) {
            unsigned const uNext=arrDecode[static_cast<unsigned char>(ch)];
            auto const uTarget=uPosition+aTrack.Next(uPosition,static_cast<unsigned char>(ch));
            vecMoves.push_back({uPosition,uTarget,uNext});
            uPosition=uTarget;
            }
         };
      Preview(svProgram,aSnapshot.vecPreview);
      Preview(aSnapshot.aGreedy.strProgram,aSnapshot.vecGreedyPreview);
      aSnapshot.bCalculateOnly=bCalculateOnly;
      aSnapshot.aInput=std::move(aInput);
      return aSnapshot;
      }

   Snapshot Analyze(std::string strPath,bool bCalculateOnly) {
      if(strPath.empty()) return AnalyzeProgram({std::string(svColors),std::string(svFixture)},"Independent synthetic route",bCalculateOnly);
      std::u8string const strUtf8(strPath.begin(),strPath.end());
      aoc::Input aInput{std::filesystem::path{strUtf8}};
      return AnalyzeProgram(ParseInput(aInput.Buffer()),std::move(strPath),bCalculateOnly);
      }

   void Require(bool bCondition) {
      if(!bCondition) throw std::runtime_error(SDL_GetError());
      }

   int Run(int iArgc,char** pszArgv) {
      if(iArgc==2 && std::string_view(pszArgv[1])=="--verify") return Verify() && VerifyTrack() && VerifyGreedy()?0:1;
      SDL_SetMainReady();
      Require(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
      struct SdlGuard {~SdlGuard(){SDL_Quit();}} aGuard;
      std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> pWindow(
         SDL_CreateWindow("BuildEngine | Winter Field Runner",SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,1280,720,SDL_WINDOW_RESIZABLE),SDL_DestroyWindow);
      Require(static_cast<bool>(pWindow));
      SDL_SetWindowMinimumSize(pWindow.get(),640,360);
      std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> pRenderer(
         SDL_CreateRenderer(pWindow.get(),-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC),SDL_DestroyRenderer);
      if(!pRenderer) pRenderer.reset(SDL_CreateRenderer(pWindow.get(),-1,SDL_RENDERER_SOFTWARE));
      Require(static_cast<bool>(pRenderer));
      Require(SDL_RenderSetLogicalSize(pRenderer.get(),1280,720)==0);
      std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> pTexture(
         SDL_CreateTexture(pRenderer.get(),SDL_PIXELFORMAT_BGRA32,SDL_TEXTUREACCESS_STREAMING,1280,720),SDL_DestroyTexture);
      Require(static_cast<bool>(pTexture));
      auto spSurface=SkSurfaces::Raster(SkImageInfo::Make(1280,720,kBGRA_8888_SkColorType,kPremul_SkAlphaType));
      if(!spSurface) throw std::runtime_error("Skia raster surface creation failed");
      std::future<Snapshot> aJob;
      std::optional<Snapshot> optSnapshot;
      std::string strStatus="READY";
      auto aEpoch=std::chrono::steady_clock::now();
      auto aPrevious=aEpoch;
      double flPlayback=0;
      ProgramEditor aProgram,aWaypoints;
      aProgram.strProgram=svFixture;
      aWaypoints.strProgram=svColors;
      aProgram.uCursor=aProgram.strProgram.size();
      aWaypoints.uCursor=aWaypoints.strProgram.size();
      ProgramEditor* pEditor=&aProgram;
      SDL_StopTextInput();
      bool bPaused=false,bCalculateOnly=false,bGreedy=false;
      bool bDirty=true;
      auto BeginJob=[&](auto aFunction) {
         if(aJob.valid()) return;
         optSnapshot.reset();
         flPlayback=0;
         bPaused=false;
         strStatus="ANALYZING";
         aJob=std::async(std::launch::async,std::move(aFunction));
         };
      auto Start=[&](std::string strPath) {
         BeginJob([strPath=std::move(strPath),bCalculateOnly]{return Analyze(strPath,bCalculateOnly);});
         };
      auto Edit=[&](bool bActive) {
         aProgram.bActive=false;
         aWaypoints.bActive=false;
         pEditor->bActive=bActive;
         pEditor->bSelectAll=false;
         pEditor->strError.clear();
         if(bActive) SDL_StartTextInput();
         else SDL_StopTextInput();
         };
      auto Execute=[&] {
         if(aJob.valid()) {
            pEditor->strError="WAIT FOR CURRENT CALCULATION";
            return;
            }
         auto const svText=Trim(aProgram.strProgram);
         if(!std::ranges::all_of(svText,[](unsigned char ch){return arrDecode[ch]<6;})) {
            pEditor->strError="ONLY R O Y G B V ARE VALID";
            return;
            }
         Edit(false);
         BeginJob([aInput=ProgramInput{aWaypoints.strProgram,std::string(svText)},bCalculateOnly]() mutable {
            return AnalyzeProgram(std::move(aInput),"Manual program",bCalculateOnly);
            });
         };
      if(iArgc>1 && std::string_view(pszArgv[1])=="--calculate-only") {
         bCalculateOnly=true;
         Start(iArgc>2?pszArgv[2]:"");
         }
      else Start(iArgc>1?pszArgv[1]:"");
      bool bRunning=true,bFullscreen=false;
      aoc::about::Dialog aAbout;
      while(bRunning) {
         SDL_Event aEvent{};
         while(SDL_PollEvent(&aEvent)) {
            if(aAbout.Handle(aEvent)) {bDirty=true;continue;}

            bDirty=true;
            if(aEvent.type==SDL_QUIT) bRunning=false;
            if(aEvent.type==SDL_MOUSEBUTTONDOWN && aEvent.button.button==SDL_BUTTON_LEFT) {
               float const flX=static_cast<float>(aEvent.button.x),flY=static_cast<float>(aEvent.button.y);
               if(!aJob.valid() && flY>=240 && flY<=278 && flX>=810) {
                  if(flX<1040) {bCalculateOnly=!bCalculateOnly;Execute();}
                  else {bGreedy=!bGreedy;flPlayback=0;}
                  }
               if(!aJob.valid() && flY>=151 && flY<=235) {
                  if(flX>=36 && flX<1036) {Edit(false);pEditor=flY<192?&aWaypoints:&aProgram;Edit(true);}
                  else if(flX>=1048 && flX<=1244) Execute();
                  }
               }
            if(pEditor->bActive && aEvent.type==SDL_TEXTINPUT) {
               if(!(SDL_GetModState()&KMOD_CTRL)) pEditor->Insert(aEvent.text.text);
               continue;
               }
            if(aEvent.type==SDL_DROPFILE) {
               std::unique_ptr<char,decltype(&SDL_free)> pFile(aEvent.drop.file,SDL_free);
               if(pFile) {Edit(false);Start(pFile.get());}
               }
            if(aEvent.type!=SDL_KEYDOWN) continue;
            if(pEditor->bActive && aEvent.key.keysym.sym!=SDLK_F11 && aEvent.key.keysym.sym!=SDLK_F1) {
               auto const bCtrl=(aEvent.key.keysym.mod&KMOD_CTRL)!=0;
               switch(aEvent.key.keysym.sym) {
                  case SDLK_ESCAPE:Edit(false);break;
                  case SDLK_RETURN:case SDLK_KP_ENTER:if(!aEvent.key.repeat) Execute();break;
                  case SDLK_LEFT:if(pEditor->bSelectAll) pEditor->uCursor=0;else if(pEditor->uCursor) --pEditor->uCursor;pEditor->bSelectAll=false;break;
                  case SDLK_RIGHT:if(pEditor->bSelectAll) pEditor->uCursor=pEditor->strProgram.size();else if(pEditor->uCursor<pEditor->strProgram.size()) ++pEditor->uCursor;pEditor->bSelectAll=false;break;
                  case SDLK_HOME:pEditor->uCursor=0;pEditor->bSelectAll=false;break;
                  case SDLK_END:pEditor->uCursor=pEditor->strProgram.size();pEditor->bSelectAll=false;break;
                  case SDLK_BACKSPACE:
                     if(pEditor->bSelectAll) pEditor->Clear();
                     else if(pEditor->uCursor) pEditor->strProgram.erase(--pEditor->uCursor,1);
                     pEditor->strError.clear();
                     break;
                  case SDLK_DELETE:
                     if(pEditor->bSelectAll) pEditor->Clear();
                     else if(pEditor->uCursor<pEditor->strProgram.size()) pEditor->strProgram.erase(pEditor->uCursor,1);
                     pEditor->strError.clear();
                     break;
                  case SDLK_a:
                     if(bCtrl) pEditor->bSelectAll=true;
                     break;
                  case SDLK_v:
                     if(bCtrl) {
                        std::unique_ptr<char,decltype(&SDL_free)> pText(SDL_GetClipboardText(),SDL_free);
                        if(pText) {
                           pEditor->Insert(Trim(std::string_view{pText.get()}));
                           }
                        }
                     break;
                  default:break;
                  }
               continue;
               }
            if(aEvent.key.repeat) continue;
            switch(aEvent.key.keysym.sym) {
               case SDLK_ESCAPE:bRunning=false;break;
               case SDLK_e:if(!aJob.valid()) {pEditor=&aProgram;Edit(true);}break;
               case SDLK_t:Start("AoC2026/Data/Test/Day2.json");break;
               case SDLK_w:Start("AoC2026/Data/Work/Day2.json");break;
               case SDLK_s:Start("");break;
               case SDLK_r:flPlayback=0;bPaused=false;break;
               case SDLK_m:if(!aJob.valid()) {bCalculateOnly=!bCalculateOnly;Execute();}break;
               case SDLK_TAB:bGreedy=!bGreedy;flPlayback=0;break;
               case SDLK_1:if(optSnapshot) SDL_SetClipboardText(std::format("{}",optSnapshot->aResult.uDistance).c_str());break;
               case SDLK_2:if(optSnapshot) SDL_SetClipboardText(std::format("{}",optSnapshot->aGreedy.aResult.uDistance).c_str());break;
               case SDLK_p:if(optSnapshot) SDL_SetClipboardText(optSnapshot->aGreedy.strProgram.c_str());break;
               case SDLK_SPACE:bPaused=!bPaused;break;
               case SDLK_F11:
                  if(SDL_SetWindowFullscreen(pWindow.get(),bFullscreen?0:SDL_WINDOW_FULLSCREEN_DESKTOP)==0)
                     bFullscreen=!bFullscreen;
                  break;
               case SDLK_c:
                  if(optSnapshot) SDL_SetClipboardText(std::format("{}",bGreedy?optSnapshot->aGreedy.aResult.uDistance:optSnapshot->aResult.uDistance).c_str());
                  break;
               default:break;
               }
            }
         if(aJob.valid() && aJob.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try {
               optSnapshot=aJob.get();
               bDirty=true;
               Edit(false);
               aProgram.strProgram=optSnapshot->aInput.strProgram;
               aWaypoints.strProgram=optSnapshot->aInput.strWaypoints;
               aProgram.uCursor=aProgram.strProgram.size();
               aWaypoints.uCursor=aWaypoints.strProgram.size();
               strStatus=bCalculateOnly?"BOTH ANSWERS READY / CALCULATE ONLY":"BOTH ANSWERS READY / ROUTE PREVIEW";
               flPlayback=0;
               bPaused=false;
               }
            catch(std::exception const& aError) {strStatus=aError.what();bDirty=true;}
            }
         auto const aNow=std::chrono::steady_clock::now();
         double const flDelta=std::chrono::duration<double>(aNow-aPrevious).count();
         aPrevious=aNow;
         if(optSnapshot && !bCalculateOnly && !bPaused && !pEditor->bActive) {
            auto const& vecMoves=bGreedy?optSnapshot->vecGreedyPreview:optSnapshot->vecPreview;
            flPlayback=std::min(static_cast<double>(vecMoves.size()),flPlayback+std::min(flDelta,0.1)*3.0);
            }
         if(bCalculateOnly && !bDirty && !pEditor->bActive) {SDL_Delay(20);continue;}
         bDirty=false;
         float const flTime=std::chrono::duration<float>(aNow-aEpoch).count();
         Draw(*spSurface->getCanvas(),optSnapshot?&*optSnapshot:nullptr,strStatus,bCalculateOnly?0.0F:flTime,flPlayback,bPaused,bGreedy,bCalculateOnly);
         DrawEditor(*spSurface->getCanvas(),aWaypoints,"WAYPOINTS",151,flTime);
         DrawEditor(*spSurface->getCanvas(),aProgram,"PROGRAM",195,flTime);
         DrawRun(*spSurface->getCanvas(),*pEditor,aJob.valid(),bCalculateOnly,bGreedy);
         aoc::about::DrawDialog(*spSurface->getCanvas(),aAbout,"Winter Field Runner / Day 2",aoc::about::arrDay2,"https://adventofcode.com/2026/day/2");
         SkPixmap aPixels;
         if(!spSurface->peekPixels(&aPixels)) throw std::runtime_error("Skia pixel access failed");
         Require(SDL_UpdateTexture(pTexture.get(),nullptr,aPixels.addr(),static_cast<int>(aPixels.rowBytes()))==0);
         Require(SDL_RenderClear(pRenderer.get())==0);
         Require(SDL_RenderCopy(pRenderer.get(),pTexture.get(),nullptr,nullptr)==0);
         SDL_RenderPresent(pRenderer.get());
         SDL_Delay(8);
         }
      return 0;
      }
   }

int main(int iArgc,char** pszArgv) {
   try {return Run(iArgc,pszArgv);}
   catch(std::exception const& aError) {
      std::cerr<<aError.what()<<'\n';
      SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Winter Field Runner",aError.what(),nullptr);
      return 2;
      }
   }
