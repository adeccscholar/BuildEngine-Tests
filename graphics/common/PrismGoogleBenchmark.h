#pragma once

#include "FullscreenEffect.h"
#include "ManagedMesaWglProbe.h"
#include "VulkanDeviceEvidence.h"
#include "../tensor-nebula/MesaBackend.h"

#include <benchmark/benchmark.h>
#include <GL/glew.h>
#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <optional>

/**
\brief Google Benchmark adapter for the real DirectX Prism GPU workload.
\details Google Benchmark measures a synchronized per-pass host/wall duration.
   The optional GL_TIME_ELAPSED query independently measures submitted GPU
   draw-pass time. A CPU-based renderer may not supply GPU timer results.
*/
namespace adecc::graphics {

/**
\brief Defines one comparable workload shared by all Mesa drivers.
\details Quick and full are separate profiles. Never combine their timings.
*/
struct PrismBenchmarkProfile final {
   std::string_view svName;
   int iWidth;
   int iHeight;
   int iWarmupFrames;
   int iSamples;
};

/**
\brief Selects an identical workload for every backend under comparison.
\param svName Profile identifier quick or full.
\returns Fixed resolution, warm-up, and sample counts.
\throw std::invalid_argument For an unknown benchmark profile.
*/
[[nodiscard]] inline PrismBenchmarkProfile PrismSelectProfile(
   std::string_view const svName) {
   if(svName=="quick") return {"quick",160,90,5,40};
   if(svName=="full") return {"full",640,360,30,200};
   throw std::invalid_argument {"Benchmark profile must be quick or full"};
}


/**
\brief Records a robust distribution of actual completed render operations.
\details No zero values are synthesized for missing measurements.
*/
struct PrismTimingDistribution final {
   std::size_t uCount {};
   double flMean {};
   double flMedian {};
   double flP95 {};
   double flMinimum {};
   double flMaximum {};

   /**
   \brief Calculates arithmetic and percentile statistics over finite samples.
   \details Uses the nearest-rank definition for P95, matching the suite.
   \param vecMeasurements Actual pass durations in milliseconds.
   \returns A distribution, with count zero for an empty input.
   \throw std::bad_alloc If sorting requires allocation.
   */
   [[nodiscard]] static PrismTimingDistribution Calculate(
      std::vector<double> vecMeasurements) {
      PrismTimingDistribution theResult;
      std::erase_if(vecMeasurements,[](double const flValue) {
         return !std::isfinite(flValue) || flValue<=0.0;
      });
      if(vecMeasurements.empty())
         return theResult;
      std::ranges::sort(vecMeasurements);
      theResult.uCount=vecMeasurements.size();
      theResult.flMinimum=vecMeasurements.front();
      theResult.flMaximum=vecMeasurements.back();
      theResult.flMean=std::accumulate(vecMeasurements.begin(),
         vecMeasurements.end(),0.0)/static_cast<double>(vecMeasurements.size());
      std::size_t const uMiddle=vecMeasurements.size()/2;
      theResult.flMedian=vecMeasurements.size()%2?vecMeasurements[uMiddle]:
         0.5*(vecMeasurements[uMiddle-1]+vecMeasurements[uMiddle]);
      std::size_t const uIndex=static_cast<std::size_t>(
         std::ceil(0.95*static_cast<double>(vecMeasurements.size())))-1;
      theResult.flP95=vecMeasurements[uIndex];
      return theResult;
   }
};

/**
\brief Holds a minimal SDL WGL context, with no ImGui window or swap chain.
\details Uses the same installed Mesa DLLs and backend selection as the visual
   showcase. The window is hidden and never presented. glFinish ensures the
   frame workload is completed before reporting synchronized wall time.
*/
class PrismHiddenGlContext final {
   SDL_Window* pWindow {};
   SDL_GLContext pContext {};
   bool bSDLReady {};
   bool bMesaLoaded {};
   std::optional<ManagedMesaWglProbe> optZinkModules;

public:
   /**
   \brief Creates one hidden OpenGL 3.3 context from managed local packages.
   \details Backend/ICD selection must occur before construction.
   \param theDriver Requested Gallium backend.
   \param strMesaDll Exact OpenGL package runtime path.
   \param pTrace Synchronous file/console diagnostic callback.
   \throw std::runtime_error On SDL, WGL or GLEW initialization failure.
   \pre Vulkan ICD selection has been verified when requesting Zink.
   */
   PrismHiddenGlContext(tensor_nebula::MesaDriver const theDriver,
      std::string const& strMesaDll,void (*pTrace)(std::string_view),
      int const iWidth,int const iHeight) {
      std::string strEffectiveMesaDll=strMesaDll;
      if(theDriver==tensor_nebula::MesaDriver::zink) {
         pTrace("SHOWCASE|GOOGLE_BENCHMARK|mesa-preflight|begin");
         optZinkModules.emplace(pTrace);
         strEffectiveMesaDll=optZinkModules->OpenGLPathUTF8();
         pTrace("SHOWCASE|GOOGLE_BENCHMARK|mesa-preflight|ok");
      }
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|sdl-init|begin");
      if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS|SDL_INIT_TIMER)!=0)
         throw std::runtime_error {SDL_GetError()};
      bSDLReady=true;
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
      SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
      SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
      SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|mesa-load|begin");
      if(SDL_GL_LoadLibrary(strEffectiveMesaDll.c_str())!=0)
         throw std::runtime_error {std::format(
            "Managed Mesa load: {}",SDL_GetError())};
      bMesaLoaded=true;
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|mesa-load|ok");

      pTrace("SHOWCASE|GOOGLE_BENCHMARK|hidden-window|begin");
      pWindow=SDL_CreateWindow("BuildEngine GPU Benchmark",
         SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,iWidth,iHeight,
         SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
      if(!pWindow)
         throw std::runtime_error {SDL_GetError()};
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|hidden-window|ok");
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|context|begin");
      pContext=SDL_GL_CreateContext(pWindow);
      if(!pContext || SDL_GL_MakeCurrent(pWindow,pContext)!=0)
         throw std::runtime_error {SDL_GetError()};
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|context|ok");
      glewExperimental=GL_TRUE;
      if(glewInit()!=GLEW_OK||!GLEW_VERSION_3_3)
         throw std::runtime_error {"OpenGL 3.3/GLEW unavailable"};
      while(glGetError()!=GL_NO_ERROR) {}
      // No frame presentation occurs. VSync cannot influence the measured
      // offscreen pass even if a particular driver rejects swap interval 0.
      pTrace("SHOWCASE|GOOGLE_BENCHMARK|glew|ok");
   }

   PrismHiddenGlContext(PrismHiddenGlContext const&)=delete;
   PrismHiddenGlContext& operator=(PrismHiddenGlContext const&)=delete;

   /**
   \brief Frees OpenGL and SDL objects before releasing the managed DLLs.
   \details The shader object must be destroyed before this GL context.
   \throw Nothing.
   */
   ~PrismHiddenGlContext() noexcept {
      if(pContext) SDL_GL_DeleteContext(pContext);
      if(pWindow) SDL_DestroyWindow(pWindow);
      if(bMesaLoaded) SDL_GL_UnloadLibrary();
      if(bSDLReady) SDL_Quit();
   }
};

/**
\brief Runs a fixed Google Benchmark real-time test of the GLSL shader pass.
\details 30 untimed warm-up draws are followed by exactly 200 completed
   synchronized offscreen draws in a hidden context. GL timer values are
   independently sampled if supported. Results are also written in the
   existing machine-readable SHOWCASE format for the comparison suite.
\param theDriver Selected Gallium backend.
\param theAdapter Requested D3D12 adapter.
\param svShader The exact original DirectX Prism GLSL scene.
\param strMesaDll Managed package OpenGL DLL path.
\param pTrace Flushed diagnostic callback.
\returns True only when all required render and hardware identity gates pass.
\throw std::runtime_error On native or Google Benchmark setup errors.
*/
[[nodiscard]] inline bool RunPrismGoogleBenchmark(
   tensor_nebula::MesaDriver const theDriver,
   tensor_nebula::PreferredAdapter const theAdapter,
   std::string_view const svShader,std::string const& strMesaDll,
   void (*pTrace)(std::string_view),
   std::string_view const svProfile) {
   PrismBenchmarkProfile const theProfile=PrismSelectProfile(svProfile);
   pTrace(std::format(
      "SHOWCASE|GOOGLE_BENCHMARK|PROFILE|name={} resolution={}x{} warmup={} samples={}",
      theProfile.svName,theProfile.iWidth,theProfile.iHeight,
      theProfile.iWarmupFrames,theProfile.iSamples));
   tensor_nebula::SelectMesaBackend(theDriver,theAdapter);
   PrismHiddenGlContext const theContext {theDriver,strMesaDll,pTrace,
      theProfile.iWidth,theProfile.iHeight};
   GLubyte const* const pRenderer=glGetString(GL_RENDERER);
   if(!pRenderer)
      throw std::runtime_error {"Google Benchmark GL_RENDERER unavailable"};
   std::string const strRenderer {
      reinterpret_cast<char const*>(pRenderer)};
   std::string strRendererLower=strRenderer;
   std::ranges::transform(strRendererLower,strRendererLower.begin(),
      [](unsigned char const uChar)->char {
         return static_cast<char>(std::tolower(uChar));
      });
   bool const bZink=theDriver==tensor_nebula::MesaDriver::zink;
   bool const bD3D12=theDriver==tensor_nebula::MesaDriver::d3d12;
   bool const bSoftpipe=theDriver==tensor_nebula::MesaDriver::softpipe;
   bool bCorrectRenderer=bSoftpipe?
      strRendererLower.find("softpipe")!=std::string::npos:
      bD3D12?strRendererLower.find("d3d12")!=std::string::npos:
      strRendererLower.find("zink")!=std::string::npos;
   if(bD3D12 && theAdapter!=tensor_nebula::PreferredAdapter::automatic)
      bCorrectRenderer=bCorrectRenderer && strRendererLower.find(
         theAdapter==tensor_nebula::PreferredAdapter::intel?
            "intel":"nvidia")!=std::string::npos;
   if(bZink) {
      std::vector<VulkanDeviceEvidence> const vecDevices=
         EnumerateManagedVulkanDevices();
      bCorrectRenderer=bCorrectRenderer &&
         VulkanRendererMatchesDevice(strRenderer,vecDevices);
   }
   pTrace(std::format("SHOWCASE|GOOGLE_BENCHMARK|renderer|{}|{}",
      bCorrectRenderer?"PASS":"FAIL",strRenderer));
   if(!bCorrectRenderer)
      throw std::runtime_error {
         "Requested GPU backend does not match actual renderer"};

   // Softpipe is compared using real synchronized wall time, not GPU timers.
   FullscreenEffect aScene {svShader,!bSoftpipe,false};
   pTrace("SHOWCASE|GOOGLE_BENCHMARK|shader-compiled|ok");
   pTrace("SHOWCASE|GOOGLE_BENCHMARK|warmup|begin");
   for(int iFrame=0;iFrame<theProfile.iWarmupFrames;++iFrame) {
      pTrace(std::format(
         "SHOWCASE|GOOGLE_BENCHMARK|warmup|frame={}/{}|begin",
         iFrame+1,theProfile.iWarmupFrames));
      (void)aScene.Render(theProfile.iWidth,theProfile.iHeight,
         0.0F,0.65F,0.55F);
      glFinish();
      pTrace(std::format(
         "SHOWCASE|GOOGLE_BENCHMARK|warmup|frame={}/{}|ok",
         iFrame+1,theProfile.iWarmupFrames));
      SDL_PumpEvents();
   }
   aScene.StartMeasurement();
   pTrace("SHOWCASE|GOOGLE_BENCHMARK|warmup|complete");
   std::vector<double> vecWallMs;
   std::vector<double> vecGpuMs;
   vecWallMs.reserve(theProfile.iSamples);
   vecGpuMs.reserve(theProfile.iSamples);

   char szProgram[]="directx-prism-cli.exe";
   char* pszArguments[] {szProgram,nullptr};
   int iArgumentCount=1;
   benchmark::Initialize(&iArgumentCount,pszArguments);
   benchmark::Benchmark* const pRegistered=benchmark::RegisterBenchmark(
      std::format("DirectXPrism/{}/{}x{}/SyncRenderPass",
         theProfile.svName,theProfile.iWidth,theProfile.iHeight),
      [&](benchmark::State& aState) {
         for(auto const _ : aState) {
            std::size_t const uFrame=vecWallMs.size()+1;
            if(uFrame==1 || uFrame%10==0)
               pTrace(std::format(
                  "SHOWCASE|GOOGLE_BENCHMARK|measure|frame={}/{}|begin",
                  uFrame,theProfile.iSamples));
            auto const theStarted=std::chrono::steady_clock::now();
            GLuint uTexture=aScene.Render(theProfile.iWidth,
               theProfile.iHeight,0.0F,0.65F,0.55F);
            benchmark::DoNotOptimize(uTexture);
            glFinish();
            auto const theFinished=std::chrono::steady_clock::now();
            double const flElapsed=std::chrono::duration<double,std::milli>(
               theFinished-theStarted).count();
            vecWallMs.push_back(flElapsed);
            if(aScene.PollCompletedSample())
               vecGpuMs.push_back(aScene.GpuMilliseconds());
            if(uFrame==1 || uFrame%10==0 ||
               uFrame==static_cast<std::size_t>(theProfile.iSamples))
               pTrace(std::format(
                  "SHOWCASE|GOOGLE_BENCHMARK|measure|frame={}/{}|ok|wall_ms={:.3f}",
                  uFrame,theProfile.iSamples,flElapsed));
         }
         aState.SetItemsProcessed(aState.iterations());
         aState.counters["pixels_per_pass"]=static_cast<double>(
            theProfile.iWidth*theProfile.iHeight);
         aState.counters["valid_gpu_queries"]=
            static_cast<double>(vecGpuMs.size());
      });
   pRegistered->Iterations(theProfile.iSamples)->UseRealTime()->Unit(benchmark::kMillisecond);
   std::ofstream aJson {"google-benchmark.json",std::ios::trunc};
   if(!aJson)
      throw std::runtime_error {"Cannot create google-benchmark.json"};
   std::ofstream aErrors {"google-benchmark-framework.log",std::ios::trunc};
   benchmark::JSONReporter aReporter;
   aReporter.SetOutputStream(&aJson);
   if(aErrors) aReporter.SetErrorStream(&aErrors);
   pTrace("SHOWCASE|GOOGLE_BENCHMARK|execution|begin");
   std::size_t const uBenchmarks=benchmark::RunSpecifiedBenchmarks(&aReporter);
   benchmark::Shutdown();
   aJson.flush();

   // Preserve the individual synchronized wall samples for independent
   // distribution, outlier and confidence-interval analysis. File output
   // occurs AFTER Google Benchmark has finished, never inside a timed pass.
   {
      std::ofstream aSamples {"wall-samples.csv",std::ios::trunc};
      if(!aSamples)
         throw std::runtime_error {"Cannot create wall-samples.csv"};
      aSamples<<"iteration,wall_ms\n";
      for(std::size_t uSample=0;uSample<vecWallMs.size();++uSample)
         aSamples<<std::format("{},{:.9f}\n",uSample+1,vecWallMs[uSample]);
      aSamples.flush();
      if(!aSamples)
         throw std::runtime_error {"Cannot finish wall-samples.csv"};
   }
   {
      // The GPU timer is asynchronous and is NOT necessarily paired with
      // the wall-time sample at the same ordinal. Keep independent indices.
      std::ofstream aSamples {"gpu-samples.csv",std::ios::trunc};
      if(!aSamples)
         throw std::runtime_error {"Cannot create gpu-samples.csv"};
      aSamples<<"completed_query,gpu_ms\n";
      for(std::size_t uSample=0;uSample<vecGpuMs.size();++uSample)
         aSamples<<std::format("{},{:.9f}\n",uSample+1,vecGpuMs[uSample]);
      aSamples.flush();
      if(!aSamples)
         throw std::runtime_error {"Cannot finish gpu-samples.csv"};
   }
   pTrace(std::format(
      "SHOWCASE|GOOGLE_BENCHMARK|SAMPLES|wall={} gpu={} files=wall-samples.csv,gpu-samples.csv",
      vecWallMs.size(),vecGpuMs.size()));
   pTrace(std::format(
      "SHOWCASE|GOOGLE_BENCHMARK|execution|complete|registered={} wall_samples={} gpu_samples={}",
      uBenchmarks,vecWallMs.size(),vecGpuMs.size()));
   PrismTimingDistribution const theWall=
      PrismTimingDistribution::Calculate(vecWallMs);
   PrismTimingDistribution const theGpu=
      PrismTimingDistribution::Calculate(vecGpuMs);
   bool const bPassed=uBenchmarks==1 &&
      theWall.uCount==static_cast<std::size_t>(theProfile.iSamples) &&
      glGetError()==GL_NO_ERROR;
   double const flWallSeconds=std::accumulate(vecWallMs.begin(),
      vecWallMs.end(),0.0)/1000.0;
   double const flFps=flWallSeconds>0.0?
      static_cast<double>(theWall.uCount)/flWallSeconds:0.0;
   std::string const strBackend=bSoftpipe?"softpipe":bD3D12?"d3d12":"zink";
   std::string const strResult=std::format(
      "SHOWCASE|BENCHMARK|{}|backend={}|profile={}|resolution={}x{}"
      "|warmup_frames={}|samples={}|mean_ms={:.6f}|median_ms={:.6f}"
      "|p95_ms={:.6f}|min_ms={:.6f}|max_ms={:.6f}"
      "|wall_seconds={:.6f}|frames={}|fps={:.3f}"
      "|gpu_samples={}|gpu_mean_ms={:.6f}|gpu_median_ms={:.6f}"
      "|gpu_p95_ms={:.6f}|metric=synchronized_wall"
      "|framework=google-benchmark-1.10.0|renderer={}",
      bPassed?"PASS":"FAIL",strBackend,theProfile.svName,
      theProfile.iWidth,theProfile.iHeight,theProfile.iWarmupFrames,
      theWall.uCount,
      theWall.flMean,theWall.flMedian,theWall.flP95,theWall.flMinimum,
      theWall.flMaximum,flWallSeconds,theWall.uCount,flFps,
      theGpu.uCount,theGpu.flMean,theGpu.flMedian,theGpu.flP95,
      strRenderer);
   pTrace(strResult);
   pTrace(std::format("SHOWCASE|RESULT|{}|Google Benchmark {}",
      bPassed?"PASS":"FAIL",theProfile.svName));
   return bPassed;
}

} // namespace adecc::graphics
