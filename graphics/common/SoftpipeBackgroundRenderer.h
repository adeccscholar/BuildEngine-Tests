#pragma once

#include "FullscreenEffect.h"

#include <SDL.h>
#include <oneapi/tbb/task_group.h>

#include <array>
#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <format>

namespace adecc::graphics {

/**
\brief Computes a small software-rendered GL scene without blocking SDL events.
\details OneTBB dispatches one bounded frame at a time into a second SDL/WGL
   context sharing textures with the UI context. The worker owns its VAO,
   framebuffer objects and timer queries. It publishes only fully completed
   textures. The UI never enters a blocking graphics call to wait for a frame.
   Both contexts belong to the same managed Mesa implementation.
\note This is for interactive Softpipe only; verification and the fixed-workload
   benchmark retain their original, independent render paths.
*/
class SoftpipeBackgroundRenderer final {
   SDL_Window* pWindow {};
   SDL_GLContext pWorkerContext {};
   std::string strFragment;
   std::array<std::unique_ptr<FullscreenEffect>,2> arrFrames {};
   oneapi::tbb::task_group aTasks {};
   std::atomic<bool> bBusy {false};
   std::atomic<int> iReady {-1};
   std::atomic<GLuint> uReadyTexture {};
   std::atomic<double> flReadyMilliseconds {};
   int iDisplayed {-1};
   GLuint uDisplayedTexture {};
   GpuRollingAverage aAverage {};
   std::string strFailure;

public:
   /**
   \brief Creates a shared background context while the UI context is current.
   \details The current SDL context is restored before returning, and no
      software ray-marching runs during construction.
   \param pApplicationWindow The living, OpenGL-capable SDL window.
   \param svFragment The same installed GLSL fragment program used by Prism.
   \throw std::runtime_error When WGL sharing or context creation fails.
   */
   SoftpipeBackgroundRenderer(SDL_Window* const pApplicationWindow,
      std::string_view const svFragment):
      pWindow(pApplicationWindow),strFragment(svFragment) {
      SDL_GLContext const pUiContext=SDL_GL_GetCurrentContext();
      if(!pWindow || !pUiContext)
         throw std::runtime_error {"Softpipe UI context is not current"};
      if(SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,1)!=0)
         throw std::runtime_error {
            std::format("Cannot enable shared GL context: {}",SDL_GetError())};
      pWorkerContext=SDL_GL_CreateContext(pWindow);
      (void)SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,0);
      std::string const strCreateError=SDL_GetError();
      if(SDL_GL_MakeCurrent(pWindow,pUiContext)!=0)
         throw std::runtime_error {
            std::format("Cannot restore Softpipe UI context: {}",SDL_GetError())};
      if(!pWorkerContext)
         throw std::runtime_error {
            std::format("Cannot create shared Softpipe GL context: {}",strCreateError)};
   }

   SoftpipeBackgroundRenderer(SoftpipeBackgroundRenderer const&)=delete;
   SoftpipeBackgroundRenderer& operator=(SoftpipeBackgroundRenderer const&)=delete;

   /**
   \brief Releases pending work and GL objects before the SDL window is closed.
   \details GL resources are deleted with their owning worker context current.
   \returns Nothing.
   \throw Nothing.
   */
   ~SoftpipeBackgroundRenderer() noexcept {
      aTasks.wait();
      if(!pWorkerContext)
         return;
      SDL_GLContext const pPrevious=SDL_GL_GetCurrentContext();
      if(SDL_GL_MakeCurrent(pWindow,pWorkerContext)==0) {
         arrFrames[0].reset();
         arrFrames[1].reset();
         (void)SDL_GL_MakeCurrent(pWindow,pPrevious);
      }
      SDL_GL_DeleteContext(pWorkerContext);
   }

   /**
   \brief Submits at most one software frame to the managed oneTBB scheduler.
   \details A second texture is selected whenever the previous completed
      texture is visible in ImGui. The preview is intentionally 160 x 90 to
      avoid evaluating millions of expensive GLSL ray-march steps per frame.
      The normal DirectX Prism D3D12/Zink paths and benchmarks are unchanged.
   \param flTime Animation phase in seconds.
   \param flComplexity User-selected scene complexity.
   \param flOrbit DirectXMath-derived camera orbit.
   \returns Nothing.
   \throw std::exception If the TBB scheduler cannot accept work.
   */
   void Queue(float const flTime,float const flComplexity,
      float const flOrbit) {
      if(bBusy.load(std::memory_order_acquire) ||
         iReady.load(std::memory_order_acquire)>=0)
         return;
      int const iTarget=iDisplayed==0?1:0;
      bBusy.store(true,std::memory_order_release);
      try {
         aTasks.run([this,iTarget,flTime,flComplexity,flOrbit] {
            try {
               if(SDL_GL_MakeCurrent(pWindow,pWorkerContext)!=0)
                  throw std::runtime_error {
                     std::format("Softpipe worker WGL MakeCurrent: {}",
                        SDL_GetError())};
               if(!arrFrames[iTarget])
                  arrFrames[iTarget]=std::make_unique<FullscreenEffect>(
                     strFragment,true,true);
               GLuint const uTexture=arrFrames[iTarget]->Render(
                  160,90,flTime,flComplexity,flOrbit);
               glFinish();
               GLenum const eError=glGetError();
               if(eError!=GL_NO_ERROR)
                  throw std::runtime_error {
                     std::format("Softpipe worker GL error 0x{:04X}",
                        static_cast<unsigned int>(eError))};
               (void)arrFrames[iTarget]->PollCompletedSample();
               double const flMilliseconds=
                  arrFrames[iTarget]->GpuMilliseconds();
               if(SDL_GL_MakeCurrent(pWindow,nullptr)!=0)
                  throw std::runtime_error {
                     std::format("Softpipe worker context release: {}",
                        SDL_GetError())};
               uReadyTexture.store(uTexture,std::memory_order_relaxed);
               flReadyMilliseconds.store(flMilliseconds,
                  std::memory_order_relaxed);
               iReady.store(iTarget,std::memory_order_release);
            }
            catch(std::exception const& aError) {
               strFailure=aError.what();
               (void)SDL_GL_MakeCurrent(pWindow,nullptr);
            }
            catch(...) {
               strFailure="Unknown native Softpipe worker exception";
               (void)SDL_GL_MakeCurrent(pWindow,nullptr);
            }
            bBusy.store(false,std::memory_order_release);
         });
      }
      catch(...) {
         bBusy.store(false,std::memory_order_release);
         throw;
      }
   }

   /**
   \brief Accepts a completed texture without blocking on an active GL pass.
   \details Wait is only called after the worker has reported completion.
      Both shader work and context detachment have already returned.
   \returns True when the visible texture was updated.
   \throw std::runtime_error If the worker failed.
   */
   [[nodiscard]] bool Poll() {
      if(bBusy.load(std::memory_order_acquire))
         return false;
      aTasks.wait();
      if(!strFailure.empty())
         throw std::runtime_error {strFailure};
      int const iNext=iReady.exchange(-1,std::memory_order_acq_rel);
      if(iNext<0)
         return false;
      iDisplayed=iNext;
      uDisplayedTexture=uReadyTexture.load(std::memory_order_acquire);
      aAverage.Add(flReadyMilliseconds.load(std::memory_order_acquire));
      return true;
   }

   /** \brief Returns the last fully completed shared OpenGL texture. */
   [[nodiscard]] GLuint Texture() const noexcept { return uDisplayedTexture; }

   /** \brief Reports the latest 64 completed Softpipe draw durations. */
   [[nodiscard]] double AverageMilliseconds() const noexcept {
      return aAverage.MeanMilliseconds();
   }
};

} // namespace adecc::graphics
