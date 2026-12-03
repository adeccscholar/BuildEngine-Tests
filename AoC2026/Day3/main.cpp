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

#include "../Common/AboutSkia.h"
#include "Scene.h"
#include "../Common/Input.h"
#include "../Common/Measure.h"
#include "include/core/SkImageInfo.h"
#include "include/core/SkSurface.h"
#include "include/core/SkPixmap.h"
#include <SDL.h>
#include <future>
#include <optional>
#include <iostream>
#include <filesystem>
#include <memory>

namespace {
   using namespace aoc::forest_scene;

   /** \brief Resolve local shortcut files independently of the launch directory. */
   std::string LocalPath(std::string_view svKind) {
      auto const aRelative=std::filesystem::path("AoC2026")/"Data"/svKind/"Day3.dat";
      auto Find=[&](std::filesystem::path aRoot) -> std::optional<std::filesystem::path> {
         while(!aRoot.empty()) {
            for(auto const& aCandidate:{aRoot/aRelative,aRoot/"tests"/aRelative})
               if(std::filesystem::is_regular_file(aCandidate)) return aCandidate;
            auto const aParent=aRoot.parent_path();
            if(aParent==aRoot) break;
            aRoot=aParent;
            }
         return {};
         };
      auto optPath=Find(std::filesystem::current_path());
      if(!optPath) {
         std::unique_ptr<char,decltype(&SDL_free)> pBase(SDL_GetBasePath(),SDL_free);
         if(pBase) {
            std::string_view const svBase(pBase.get());
            optPath=Find(std::filesystem::path(std::u8string(svBase.begin(),svBase.end())));
            }
         }
      auto const strUtf8=(optPath?*optPath:std::filesystem::absolute(aRelative)).u8string();
      return std::string(strUtf8.begin(),strUtf8.end());
      }

   Snapshot Analyze(std::string strPath) {
      if(!strPath.empty()) {
         std::u8string const strUtf8(strPath.begin(),strPath.end());
         auto const strAbsolute=std::filesystem::absolute(std::filesystem::path{strUtf8}).lexically_normal().u8string();
         strPath.assign(strAbsolute.begin(),strAbsolute.end());
         }
      auto Load=[&]() -> Forest {
         if(strPath.empty()) return Synthetic();
         std::u8string const strUtf8(strPath.begin(),strPath.end());
         aoc::Input aInput{std::filesystem::path{strUtf8}};
         return ReadForest(aInput.Buffer());
         };
      auto aGrid=Load();
      PackedForest const aBits(aGrid);
      auto [aResult,flMs]=aoc::Measure([&]{return Solve(aGrid,aBits);});
      auto [aRotated,flRotatedMs]=aoc::Measure([&]{return SolveRotated(aGrid,aBits);});
      auto const uTotal=AddChecked(aResult.uSquares,aRotated.uSquares);
      Snapshot aData{std::move(aGrid),std::move(aResult),flMs,std::move(aRotated),flRotatedMs,uTotal,
         strPath.empty()?"Independent synthetic forest":std::move(strPath)};
      BuildOverview(aData);
      return aData;
      }

   void Require(bool bCondition) {
      if(!bCondition) throw std::runtime_error(SDL_GetError());
      }

   int Run(int iArgc,char** pszArgv) {
      if(iArgc==2 && std::string_view(pszArgv[1])=="--verify") return Verify() && VerifyRotated()?0:1;
      SDL_SetMainReady();
      Require(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
      struct SdlGuard {~SdlGuard(){Typeface().reset();SDL_Quit();}} aGuard;
      std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> pWindow(
         SDL_CreateWindow("BuildEngine | Mistwood Square Explorer",SDL_WINDOWPOS_CENTERED,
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
      if(!spSurface) throw std::runtime_error("Skia surface creation failed");
      std::future<Snapshot> aJob;
      std::optional<Snapshot> optData;
      Camera aCamera;
      std::string strStatus;
      bool bDirty=true,bRunning=true,bFullscreen=false,bExamples=true,bDrag=false;
      std::size_t uSelected=0;
      unsigned uMode=2,uChart=0;
      auto SampleCount=[&]() -> std::size_t {
         if(!optData) return 0;
         return (uMode==1?0:optData->aResult.vecExamples.size())+
            (uMode==0?0:optData->aRotated.vecExamples.size());
         };
      std::uint64_t uRequest=0,uActive=0;
      std::optional<std::string> optPending;
      std::string strLastPath;
      auto Launch=[&](std::string strPath) {
         uActive=uRequest;
         aJob=std::async(std::launch::async,[strPath=std::move(strPath)]{return Analyze(strPath);});
         };
      auto Start=[&](std::string strPath) {
         ++uRequest;
         strLastPath=strPath;
         optData.reset();
         aCamera={};
         bDrag=false;
         uSelected=0;
         strStatus=std::format("Load {}: {}",uRequest,strPath.empty()?"synthetic forest":strPath);
         SDL_SetWindowTitle(pWindow.get(),("Mistwood | "+strStatus).c_str());
         if(aJob.valid()) optPending=std::move(strPath);
         else Launch(std::move(strPath));
         bDirty=true;
         };
      Start(iArgc>1?pszArgv[1]:"");
      aoc::about::Dialog aAbout;
      while(bRunning) {
         SDL_Event aEvent{};
         while(SDL_PollEvent(&aEvent)) {
            if(aAbout.Handle(aEvent)) {bDirty=true;continue;}

            bDirty=true;
            switch(aEvent.type) {
               case SDL_QUIT:bRunning=false;break;
               case SDL_DROPFILE: {
                  std::unique_ptr<char,decltype(&SDL_free)> pFile(aEvent.drop.file,SDL_free);
                  if(pFile) Start(pFile.get());
                  break;
                  }
               case SDL_MOUSEWHEEL:
                  aCamera.flZoom=std::clamp(aCamera.flZoom*std::pow(1.25,static_cast<double>(aEvent.wheel.y)),1.0,1e9);
                  break;
               case SDL_MOUSEBUTTONDOWN:
                  if(aEvent.button.button==SDL_BUTTON_LEFT && aEvent.button.x>=20 && aEvent.button.x<=920 &&
                     aEvent.button.y>=145 && aEvent.button.y<=685) bDrag=true;
                  break;
               case SDL_MOUSEBUTTONUP:bDrag=false;break;
               case SDL_MOUSEMOTION:
                  if(bDrag && optData) {
                     double const flCell=std::min(900.0/optData->aGrid.Width(),540.0/optData->aGrid.Height())*aCamera.flZoom;
                     aCamera.flX=std::clamp(aCamera.flX-aEvent.motion.xrel/flCell,-static_cast<double>(optData->aGrid.Width())/2.0, optData->aGrid.Width()/2.0);
                     aCamera.flY=std::clamp(aCamera.flY-aEvent.motion.yrel/flCell,-static_cast<double>(optData->aGrid.Height())/2.0, optData->aGrid.Height()/2.0);
                     }
                  break;
               case SDL_KEYDOWN:
                  if(aEvent.key.repeat) break;
                  switch(aEvent.key.keysym.sym) {
                     case SDLK_ESCAPE:bRunning=false;break;
                     case SDLK_t:Start(LocalPath("Test"));break;
                     case SDLK_w:Start(LocalPath("Work"));break;
                     case SDLK_s:Start("");break;
                     case SDLK_r:Start(strLastPath);break;
                     case SDLK_h:aCamera={};break;
                     case SDLK_f:bExamples=!bExamples;break;
                     case SDLK_TAB:uMode=(uMode+1)%3;uSelected=0;break;
                     case SDLK_g:uChart=(uChart+1)%3;break;
                     case SDLK_RIGHT:
                        if(auto const uCount=SampleCount();uCount)
                           uSelected=(uSelected+1)%uCount;
                        break;
                     case SDLK_LEFT:
                        if(auto const uCount=SampleCount();uCount)
                           uSelected=(uSelected+uCount-1)%uCount;
                        break;
                     case SDLK_1:
                        if(optData) SDL_SetClipboardText(std::format("{}",optData->aResult.uSquares).c_str());
                        break;
                     case SDLK_2:case SDLK_c:
                        if(optData) SDL_SetClipboardText(std::format("{}",optData->uTotal).c_str());
                        break;
                     case SDLK_F11:
                        if(SDL_SetWindowFullscreen(pWindow.get(),bFullscreen?0:SDL_WINDOW_FULLSCREEN_DESKTOP)==0)
                           bFullscreen=!bFullscreen;
                        break;
                     default:break;
                     }
                  break;
               default:break;
               }
            }
         if(aJob.valid() && aJob.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try {
               auto aData=aJob.get();
               if(uActive==uRequest) {
                  optData=std::move(aData);
                  strStatus=std::format("Load {} complete / {} x {} / {} trees / {} squares",
                     uRequest,optData->aGrid.Width(),optData->aGrid.Height(),optData->aResult.uTrees,optData->uTotal);
                  SDL_SetWindowTitle(pWindow.get(),("Mistwood | "+optData->strSource).c_str());
                  }
               }
            catch(std::exception const& aError) {
               if(uActive==uRequest) {
                  strStatus=std::format("Load {} failed: {}",uRequest,aError.what());
                  SDL_SetWindowTitle(pWindow.get(),"Mistwood | load failed");
                  }
               }
            if(optPending && bRunning) {
               auto strNext=std::move(*optPending);
               optPending.reset();
               Launch(std::move(strNext));
               }
            bDirty=true;
            }
         if(!bDirty) {SDL_Delay(20);continue;}
         bDirty=false;
         Draw(*spSurface->getCanvas(),optData?&*optData:nullptr,aCamera,strStatus,bExamples,uSelected,uMode,uChart);
         aoc::about::DrawDialog(*spSurface->getCanvas(),aAbout,"Mistwood Square Explorer / Day 3",aoc::about::arrDay3,"https://adventofcode.com/2026/day/3");
         SkPixmap aPixels;
         if(!spSurface->peekPixels(&aPixels)) throw std::runtime_error("Skia pixel access failed");
         Require(SDL_UpdateTexture(pTexture.get(),nullptr,aPixels.addr(),static_cast<int>(aPixels.rowBytes()))==0);
         Require(SDL_RenderClear(pRenderer.get())==0);
         Require(SDL_RenderCopy(pRenderer.get(),pTexture.get(),nullptr,nullptr)==0);
         SDL_RenderPresent(pRenderer.get());
         }
      return 0;
      }
   }

int main(int iArgc,char** pszArgv) {
   try {return Run(iArgc,pszArgv);}
   catch(std::exception const& aError) {
      std::cerr<<aError.what()<<'\n';
      SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Mistwood Square Explorer",aError.what(),nullptr);
      return 2;
      }
   }
