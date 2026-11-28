#pragma once

#include "NebulaGL.h"
#include "../common/GpuRollingAverage.h"

#include <SDL.h>
#include <oneapi/tbb/task_group.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace tensor_nebula {

/**
\brief Presents previously computed tensor frames without synchronous Softpipe draws in the UI loop.
\details A oneTBB task group operates a second, texture-sharing SDL/WGL context.
   Each of two worker-owned NebulaGL instances maintains an independent
   GL_R32F upload texture, shader programs, vertex arrays and framebuffer.
   Only a completed color texture crosses to the SDL/ImGui presentation context.
   The visible texture is never rewritten by an active worker.
\note This class is only for interactive Softpipe. Headless verification and
   D3D12/Zink rendering preserve their existing native GL path.
*/
class SoftpipeTensorRenderer final {
   SDL_Window* pWindow {};
   SDL_GLContext pWorkerContext {};
   std::array<std::unique_ptr<NebulaGL>,2> arrRenderers {};
   std::array<std::uint64_t,2> arrUploadedRevisions {};
   oneapi::tbb::task_group theTasks {};
   std::atomic<bool> bBusy {false};
   std::atomic<int> iReady {-1};
   std::atomic<GLuint> uReadyTexture {};
   std::atomic<double> flReadyGpuMilliseconds {};
   std::string strFailure;
   int iDisplayed {-1};
   GLuint uDisplayedTexture {};
   int iDisplayedWidth {};
   int iDisplayedHeight {};
   std::atomic<int> iReadyWidth {};
   std::atomic<int> iReadyHeight {};
   adecc::graphics::GpuRollingAverage theGpuAverage {};

public:
   /**
   \brief Creates an OpenGL context sharing texture resources with the current UI context.
   \details Worker GL resources are allocated lazily after the first ImGui frame is shown.
   \param pApplicationWindow Existing SDL window with its main GL context current.
   \throw std::runtime_error If SDL cannot establish the shared context.
   */
   explicit SoftpipeTensorRenderer(SDL_Window* const pApplicationWindow):
      pWindow(pApplicationWindow) {
      SDL_GLContext const pUiContext=SDL_GL_GetCurrentContext();
      if(!pWindow || !pUiContext)
         throw std::runtime_error {"Tensor Softpipe UI OpenGL context is missing"};
      if(SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,1)!=0)
         throw std::runtime_error {
            std::format("Tensor Softpipe GL context sharing: {}",SDL_GetError())};
      pWorkerContext=SDL_GL_CreateContext(pWindow);
      (void)SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,0);
      std::string const strCreationError=SDL_GetError();
      if(SDL_GL_MakeCurrent(pWindow,pUiContext)!=0)
         throw std::runtime_error {
            std::format("Tensor Softpipe restore UI context: {}",SDL_GetError())};
      if(!pWorkerContext)
         throw std::runtime_error {
            std::format("Tensor Softpipe create worker context: {}",strCreationError)};
   }

   SoftpipeTensorRenderer(SoftpipeTensorRenderer const&)=delete;
   SoftpipeTensorRenderer& operator=(SoftpipeTensorRenderer const&)=delete;

   /**
   \brief Joins oneTBB and destroys worker-owned GL resources before the window closes.
   \details The worker detaches its context after each completed or failed task.
   \throw Nothing.
   */
   ~SoftpipeTensorRenderer() noexcept {
      theTasks.wait();
      if(!pWorkerContext)
         return;
      SDL_GLContext const pPrevious=SDL_GL_GetCurrentContext();
      if(SDL_GL_MakeCurrent(pWindow,pWorkerContext)==0) {
         for(std::unique_ptr<NebulaGL>& pRenderer : arrRenderers)
            pRenderer.reset();
         (void)SDL_GL_MakeCurrent(pWindow,pPrevious);
      }
      SDL_GL_DeleteContext(pWorkerContext);
   }

   /**
   \brief Submits the latest immutable CPU tensor and visualization settings.
   \details At most one worker is active, and a completed frame is consumed
      before a new worker can overwrite either renderer slot.
      Interactive output is limited to 320 x 180 drawable pixels, preserving
      the requested aspect ratio. This does not alter the actual CPU field.
   \param pField Stable numerical field snapshot from the oneTBB calculator.
   \param theSettings Current palette, camera and scientific controls.
   \param iRequestedWidth Requested drawable width.
   \param iRequestedHeight Requested drawable height.
   \param uRevision Numerical field revision, for conditional texture upload.
   \returns True when the task was accepted.
   \throw std::exception If oneTBB cannot schedule the work.
   */
   [[nodiscard]] bool Queue(std::shared_ptr<TensorField<float> const> const& pField,
      NebulaGL::VisualSettings const& theSettings,
      int const iRequestedWidth,int const iRequestedHeight,
      std::uint64_t const uRevision) {
      if(!pField || bBusy.load(std::memory_order_acquire) ||
         iReady.load(std::memory_order_acquire)>=0)
         return false;
      double const flScale=std::min({
         1.0,
         320.0/static_cast<double>(std::max(1,iRequestedWidth)),
         180.0/static_cast<double>(std::max(1,iRequestedHeight))
      });
      int const iWidth=std::max(1,static_cast<int>(iRequestedWidth*flScale));
      int const iHeight=std::max(1,static_cast<int>(iRequestedHeight*flScale));
      int const iTarget=iDisplayed==0?1:0;
      bBusy.store(true,std::memory_order_release);
      try {
         theTasks.run([this,pField,theSettings,iWidth,iHeight,uRevision,iTarget] {
            GLuint uQuery {};
            bool bQueryActive=false;
            try {
               if(SDL_GL_MakeCurrent(pWindow,pWorkerContext)!=0)
                  throw std::runtime_error {
                     std::format("Tensor worker GL MakeCurrent: {}",SDL_GetError())};
               if(!arrRenderers[iTarget])
                  arrRenderers[iTarget]=std::make_unique<NebulaGL>();
               if(arrUploadedRevisions[iTarget]!=uRevision) {
                  arrRenderers[iTarget]->Upload(*pField);
                  arrUploadedRevisions[iTarget]=uRevision;
               }
               glGenQueries(1,&uQuery);
               if(!uQuery)
                  throw std::runtime_error {"Tensor worker GL timer unavailable"};
               glBeginQuery(GL_TIME_ELAPSED,uQuery);
               bQueryActive=true;
               GLuint const uTexture=arrRenderers[iTarget]->Render(
                  theSettings,iWidth,iHeight);
               glEndQuery(GL_TIME_ELAPSED);
               bQueryActive=false;
               glFinish();
               GLuint64 uNanoseconds {};
               glGetQueryObjectui64v(uQuery,GL_QUERY_RESULT,&uNanoseconds);
               glDeleteQueries(1,&uQuery);
               uQuery=0;
               GLenum const eGL=glGetError();
               if(eGL!=GL_NO_ERROR)
                  throw std::runtime_error {
                     std::format("Tensor worker OpenGL error 0x{:04X}",
                        static_cast<unsigned int>(eGL))};
               if(SDL_GL_MakeCurrent(pWindow,nullptr)!=0)
                  throw std::runtime_error {
                     std::format("Tensor worker detach context: {}",SDL_GetError())};
               uReadyTexture.store(uTexture,std::memory_order_relaxed);
               flReadyGpuMilliseconds.store(
                  static_cast<double>(uNanoseconds)/1000000.0,
                  std::memory_order_relaxed);
               iReadyWidth.store(iWidth,std::memory_order_relaxed);
               iReadyHeight.store(iHeight,std::memory_order_relaxed);
               iReady.store(iTarget,std::memory_order_release);
            }
            catch(std::exception const& theError) {
               strFailure=theError.what();
               if(bQueryActive)
                  glEndQuery(GL_TIME_ELAPSED);
               if(uQuery)
                  glDeleteQueries(1,&uQuery);
               (void)SDL_GL_MakeCurrent(pWindow,nullptr);
            }
            catch(...) {
               strFailure="Unknown Tensor Softpipe worker failure";
               if(bQueryActive)
                  glEndQuery(GL_TIME_ELAPSED);
               if(uQuery)
                  glDeleteQueries(1,&uQuery);
               (void)SDL_GL_MakeCurrent(pWindow,nullptr);
            }
            bBusy.store(false,std::memory_order_release);
         });
      }
      catch(...) {
         bBusy.store(false,std::memory_order_release);
         throw;
      }
      return true;
   }

   /**
   \brief Accepts a completed background texture without waiting for a running draw.
   \details The acquire barrier publishes shader results, dimensions and any
      error text before the main thread reads them.
   \returns True when a newly completed texture becomes visible.
   \throw std::runtime_error On an earlier OpenGL worker failure.
   */
   [[nodiscard]] bool Poll() {
      if(bBusy.load(std::memory_order_acquire))
         return false;
      theTasks.wait();
      if(!strFailure.empty())
         throw std::runtime_error {strFailure};
      int const iNext=iReady.exchange(-1,std::memory_order_acq_rel);
      if(iNext<0)
         return false;
      iDisplayed=iNext;
      uDisplayedTexture=uReadyTexture.load(std::memory_order_relaxed);
      iDisplayedWidth=iReadyWidth.load(std::memory_order_relaxed);
      iDisplayedHeight=iReadyHeight.load(std::memory_order_relaxed);
      double const flMs=flReadyGpuMilliseconds.load(std::memory_order_relaxed);
      if(std::isfinite(flMs) && flMs>0.0)
         theGpuAverage.Add(flMs);
      return true;
   }

   /** \brief Returns the last completed shared GL texture or zero. */
   [[nodiscard]] GLuint Texture() const noexcept { return uDisplayedTexture; }

   /** \brief Returns the mean of the last 64 completed GL timer samples. */
   [[nodiscard]] double AverageMilliseconds() const noexcept {
      return theGpuAverage.MeanMilliseconds();
   }

   /**
   \brief Saves an authentic completed shared OpenGL texture to an SDL BMP image.
   \details This explicitly requested readback can block the UI; ordinary
      presentation and drawing never perform a synchronous readback.
   \param thePath User-selected capture destination.
   \returns True if SDL saves the actual completed RGBA framebuffer.
   \throw std::bad_alloc On readback allocation failure.
   */
   [[nodiscard]] bool SaveScreenshot(std::filesystem::path const& thePath) const {
      if(!uDisplayedTexture || iDisplayedWidth<=0 || iDisplayedHeight<=0)
         return false;
      std::size_t const uStride=static_cast<std::size_t>(iDisplayedWidth)*4;
      std::vector<std::uint8_t> vecPixels(
         uStride*static_cast<std::size_t>(iDisplayedHeight));
      GLint iPreviouslyBound {};
      glGetIntegerv(GL_TEXTURE_BINDING_2D,&iPreviouslyBound);
      glBindTexture(GL_TEXTURE_2D,uDisplayedTexture);
      glPixelStorei(GL_PACK_ALIGNMENT,1);
      glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,vecPixels.data());
      glPixelStorei(GL_PACK_ALIGNMENT,4);
      glBindTexture(GL_TEXTURE_2D,static_cast<GLuint>(iPreviouslyBound));
      SDL_Surface* const pSurface=SDL_CreateRGBSurfaceWithFormat(
         0,iDisplayedWidth,iDisplayedHeight,32,SDL_PIXELFORMAT_RGBA32);
      if(!pSurface)
         return false;
      std::uint8_t* const pDestination=static_cast<std::uint8_t*>(pSurface->pixels);
      for(int iRow=0;iRow<iDisplayedHeight;++iRow) {
         std::copy_n(vecPixels.data()+static_cast<std::size_t>(iRow)*uStride,
            uStride,pDestination+
               static_cast<std::size_t>(iDisplayedHeight-iRow-1)*pSurface->pitch);
      }
      int const iResult=SDL_SaveBMP(pSurface,thePath.string().c_str());
      SDL_FreeSurface(pSurface);
      return iResult==0;
   }
};

} // namespace tensor_nebula
