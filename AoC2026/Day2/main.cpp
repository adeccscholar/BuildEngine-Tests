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
   using namespace aoc::farm;
   Snapshot Analyze(std::string strPath) {
      auto Calculate=[&](std::string_view svText) -> Snapshot {
         auto const svProgram=Trim(svText);
         auto [aResult,flMs]=aoc::Measure([&]{return Solve(svProgram);});
         Snapshot aSnapshot;
         aSnapshot.aResult=aResult;
         aSnapshot.flMs=flMs;
         aSnapshot.strSource=strPath.empty()?"Independent synthetic route":strPath;
         auto const uPreview=std::min<std::size_t>(96,svProgram.size());
         aSnapshot.vecPreview.reserve(uPreview);
         std::uint64_t uPosition=0;
         unsigned uPrevious=0;
         for(char ch:svProgram.substr(0,uPreview)) {
            unsigned const uNext=arrDecode[static_cast<unsigned char>(ch)];
            auto const uTarget=uPosition+Distance(uPrevious,uNext);
            aSnapshot.vecPreview.push_back({uPosition,uTarget,uNext});
            uPosition=uTarget;
            uPrevious=uNext;
            }
         return aSnapshot;
         };
      if(strPath.empty()) return Calculate(svFixture);
      std::u8string const strUtf8(strPath.begin(),strPath.end());
      aoc::Input aInput{std::filesystem::path{strUtf8}};
      return Calculate(aInput.Buffer());
      }

   void Require(bool bCondition) {
      if(!bCondition) throw std::runtime_error(SDL_GetError());
      }

   int Run(int iArgc,char** pszArgv) {
      if(iArgc==2 && std::string_view(pszArgv[1])=="--verify") return Verify()?0:1;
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
      bool bPaused=false;
      auto Start=[&](std::string strPath) {
         if(aJob.valid()) return;
         optSnapshot.reset();
         flPlayback=0;
         bPaused=false;
         strStatus="ANALYZING";
         aJob=std::async(std::launch::async,[strPath=std::move(strPath)]{return Analyze(strPath);});
         };
      Start(iArgc>1?pszArgv[1]:"");
      bool bRunning=true,bFullscreen=false;
      while(bRunning) {
         SDL_Event aEvent{};
         while(SDL_PollEvent(&aEvent)) {
            if(aEvent.type==SDL_QUIT) bRunning=false;
            if(aEvent.type==SDL_DROPFILE) {
               std::unique_ptr<char,decltype(&SDL_free)> pFile(aEvent.drop.file,SDL_free);
               if(pFile) Start(pFile.get());
               }
            if(aEvent.type!=SDL_KEYDOWN || aEvent.key.repeat) continue;
            switch(aEvent.key.keysym.sym) {
               case SDLK_ESCAPE:bRunning=false;break;
               case SDLK_t:Start("AoC2026/Data/Test/Day2.dat");break;
               case SDLK_w:Start("AoC2026/Data/Work/Day2.dat");break;
               case SDLK_s:Start("");break;
               case SDLK_r:flPlayback=0;bPaused=false;break;
               case SDLK_SPACE:bPaused=!bPaused;break;
               case SDLK_F11:
                  if(SDL_SetWindowFullscreen(pWindow.get(),bFullscreen?0:SDL_WINDOW_FULLSCREEN_DESKTOP)==0)
                     bFullscreen=!bFullscreen;
                  break;
               case SDLK_F1:
                  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Winter Field Runner",
                     "BuildEngine / adecc Scholar\nSDL2 + Skia + C++23\n"
                     "T: local test / W: local work / S: demo / R: replay / Space: pause\n"
                     "Drop a local input file. C: copy answer. F11: fullscreen.",pWindow.get());
                  break;
               case SDLK_c:
                  if(optSnapshot) SDL_SetClipboardText(std::format("{}",optSnapshot->aResult.uDistance).c_str());
                  break;
               default:break;
               }
            }
         if(aJob.valid() && aJob.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try {
               optSnapshot=aJob.get();
               strStatus="EXACT ANSWER READY / PLAYING ROUTE PREVIEW";
               flPlayback=0;
               bPaused=false;
               }
            catch(std::exception const& aError) {strStatus=aError.what();}
            }
         auto const aNow=std::chrono::steady_clock::now();
         double const flDelta=std::chrono::duration<double>(aNow-aPrevious).count();
         aPrevious=aNow;
         if(optSnapshot && !bPaused) flPlayback=std::min(static_cast<double>(optSnapshot->vecPreview.size()),flPlayback+std::min(flDelta,0.1)*3.0);
         float const flTime=std::chrono::duration<float>(aNow-aEpoch).count();
         Draw(*spSurface->getCanvas(),optSnapshot?&*optSnapshot:nullptr,strStatus,flTime,flPlayback,bPaused);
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
