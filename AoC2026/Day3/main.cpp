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

   Snapshot Analyze(std::string strPath) {
      auto Load=[&]() -> Forest {
         if(strPath.empty()) return Synthetic();
         std::u8string const strUtf8(strPath.begin(),strPath.end());
         aoc::Input aInput{std::filesystem::path{strUtf8}};
         return ReadForest(aInput.Buffer());
         };
      auto aGrid=Load();
      auto [aResult,flMs]=aoc::Measure([&]{return Solve(aGrid);});
      Snapshot aData{std::move(aGrid),std::move(aResult),flMs,strPath.empty()?"Independent synthetic forest":std::move(strPath)};
      BuildOverview(aData);
      return aData;
      }

   void Require(bool bCondition) {
      if(!bCondition) throw std::runtime_error(SDL_GetError());
      }

   int Run(int iArgc,char** pszArgv) {
      if(iArgc==2 && std::string_view(pszArgv[1])=="--verify") return Verify()?0:1;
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
      auto Start=[&](std::string strPath) {
         if(aJob.valid()) return;
         optData.reset();
         aCamera={};
         uSelected=0;
         strStatus="Computing exact squares and density overview...";
         aJob=std::async(std::launch::async,[strPath=std::move(strPath)]{return Analyze(strPath);});
         bDirty=true;
         };
      Start(iArgc>1?pszArgv[1]:"");
      while(bRunning) {
         SDL_Event aEvent{};
         while(SDL_PollEvent(&aEvent)) {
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
                     case SDLK_t:Start("AoC2026/Data/Test/Day3.dat");break;
                     case SDLK_w:Start("AoC2026/Data/Work/Day3.dat");break;
                     case SDLK_s:Start("");break;
                     case SDLK_h:aCamera={};break;
                     case SDLK_f:bExamples=!bExamples;break;
                     case SDLK_RIGHT:
                        if(optData && !optData->aResult.vecExamples.empty())
                           uSelected=(uSelected+1)%optData->aResult.vecExamples.size();
                        break;
                     case SDLK_LEFT:
                        if(optData && !optData->aResult.vecExamples.empty())
                           uSelected=(uSelected+optData->aResult.vecExamples.size()-1)%optData->aResult.vecExamples.size();
                        break;
                     case SDLK_c:
                        if(optData) SDL_SetClipboardText(std::format("{}",optData->aResult.uSquares).c_str());
                        break;
                     case SDLK_F11:
                        if(SDL_SetWindowFullscreen(pWindow.get(),bFullscreen?0:SDL_WINDOW_FULLSCREEN_DESKTOP)==0)
                           bFullscreen=!bFullscreen;
                        break;
                     case SDLK_F1:
                        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Mistwood Square Explorer",
                           "BuildEngine / adecc Scholar\nGrid2D + oneTBB + SDL2 + Skia\n"
                           "T/W: local files. S: demo. Wheel/drag: zoom/pan. H: fit.\n"
                           "F: toggle samples. Arrows: select sample. C: copy answer.",pWindow.get());
                        break;
                     default:break;
                     }
                  break;
               default:break;
               }
            }
         if(aJob.valid() && aJob.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try {optData=aJob.get();strStatus="Part One / exact count ready";}
            catch(std::exception const& aError) {strStatus=aError.what();}
            bDirty=true;
            }
         if(!bDirty) {SDL_Delay(20);continue;}
         bDirty=false;
         Draw(*spSurface->getCanvas(),optData?&*optData:nullptr,aCamera,strStatus,bExamples,uSelected);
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
