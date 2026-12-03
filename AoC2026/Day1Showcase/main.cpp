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

#include "../Common/AboutSkia.h"
#include "Scene.h"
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
   using namespace aoc::holiday;
   Snapshot Analyze(std::string strPath) {
      auto Calculate=[&](std::string_view svText) -> Snapshot {
         auto [aResult,flMs]=aoc::Measure([&]{
            return Solve<true>(Strategy::ThreadLocal,svText,16u*1024u);
            });
         Snapshot aSnapshot;
         aSnapshot.aMost=FinishTop(aResult.vecRanked);
         aSnapshot.aLeast=EvaluateLeast(aResult);
         aSnapshot.uRecords=adecc::domain::CountLines(svText);
         aSnapshot.uUnique=aResult.vecRanked.size();
         aSnapshot.flMs=flMs;
         aSnapshot.strSource=strPath.empty()?"Independent synthetic fixture":strPath;
         return aSnapshot;
         };
      if(strPath.empty()) {
         auto const strText=HolidayFixture();
         return Calculate(strText);
         }
      std::u8string const strUtf8(strPath.begin(),strPath.end());
      aoc::Input aInput{std::filesystem::path{strUtf8}};
      return Calculate(aInput.Buffer());
      }

   void Require(bool bCondition) {
      if(!bCondition) throw std::runtime_error(SDL_GetError());
      }

   int Run(int iArgc,char** pszArgv) {
      if(iArgc==2 && std::string_view(pszArgv[1])=="--verify") {
         auto const aResult=Analyze("");
         return VerifyHolidayAnswers() && aResult.aMost.uProduct==9361 &&
            aResult.aLeast.optResult && aResult.aLeast.optResult->uProduct==171749?0:1;
         }
      SDL_SetMainReady();
      Require(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
      struct SdlGuard {~SdlGuard(){SDL_Quit();}} aGuard;
      std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> pWindow(
         SDL_CreateWindow("BuildEngine | Holiday Cargo Showcase",SDL_WINDOWPOS_CENTERED,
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
      auto Start=[&](std::string strPath) {
         if(aJob.valid()) return;
         optSnapshot.reset();
         strStatus="ANALYZING";
         aJob=std::async(std::launch::async,[strPath=std::move(strPath)]{return Analyze(strPath);});
         };
      Start(iArgc>1?pszArgv[1]:"");
      bool bRunning=true,bFullscreen=false;
      aoc::about::Dialog aAbout;
      while(bRunning) {
         SDL_Event aEvent{};
         while(SDL_PollEvent(&aEvent)) {
            if(aAbout.Handle(aEvent)) {continue;}

            if(aEvent.type==SDL_QUIT) bRunning=false;
            if(aEvent.type==SDL_DROPFILE) {
               std::unique_ptr<char,decltype(&SDL_free)> pFile(aEvent.drop.file,SDL_free);
               if(pFile) Start(pFile.get());
               }
            if(aEvent.type!=SDL_KEYDOWN || aEvent.key.repeat) continue;
            switch(aEvent.key.keysym.sym) {
               case SDLK_ESCAPE:bRunning=false;break;
               case SDLK_t:Start("AoC2026/Data/Test/Day1.dat");break;
               case SDLK_w:Start("AoC2026/Data/Work/Day1.dat");break;
               case SDLK_s:Start("");break;
               case SDLK_r:aEpoch=std::chrono::steady_clock::now();break;
               case SDLK_F11:
                  if(SDL_SetWindowFullscreen(pWindow.get(),bFullscreen?0:SDL_WINDOW_FULLSCREEN_DESKTOP)==0)
                     bFullscreen=!bFullscreen;
                  break;
               case SDLK_1:
                  if(optSnapshot) SDL_SetClipboardText(std::format("{}",optSnapshot->aMost.uProduct).c_str());
                  break;
               case SDLK_2:
                  if(optSnapshot && optSnapshot->aLeast.optResult)
                     SDL_SetClipboardText(std::format("{}",optSnapshot->aLeast.optResult->uProduct).c_str());
                  break;
               default:break;
               }
            }
         if(aJob.valid() && aJob.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try {
               optSnapshot=aJob.get();
               strStatus="COMPLETE / 1 COPY PART ONE / 2 COPY PART TWO";
               }
            catch(std::exception const& aError) {strStatus=aError.what();}
            }
         float const flTime=std::chrono::duration<float>(std::chrono::steady_clock::now()-aEpoch).count();
         Draw(*spSurface->getCanvas(),optSnapshot?&*optSnapshot:nullptr,strStatus,flTime);
         aoc::about::DrawDialog(*spSurface->getCanvas(),aAbout,"Holiday Cargo Showcase / Day 1",aoc::about::arrDay1Showcase,"https://adventofcode.com/2026/day/1");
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
      SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Holiday Cargo Showcase",aError.what(),nullptr);
      return 2;
      }
   }
