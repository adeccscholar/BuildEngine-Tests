#pragma once
#include "../tensor-nebula/MesaBackend.h"
#include "GpuRollingAverage.h"
#include <GL/glew.h>
#include <SDL.h>
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
namespace adecc::graphics {

/**
\brief Restarts the current showcase with an explicitly selected Gallium backend.
\details Mesa and WGL choose their backend before context creation. Switching the
   active driver or DXGI adapter in-process is not supported. A failed child
   launch leaves the current process running and reports a Win32 error.
\param theDriver Requested Gallium backend.
\param theAdapter Requested D3D12 adapter.
\returns True after the new process has been successfully created.
\throw std::runtime_error If executable resolution or CreateProcessW fails.
*/
inline bool LaunchMesaSelection(tensor_nebula::MesaDriver const theDriver,
   tensor_nebula::PreferredAdapter const theAdapter) {
   static constexpr std::array<std::wstring_view,3> arrDrivers {
      L"softpipe", L"d3d12", L"zink"
   };
   static constexpr std::array<std::wstring_view,3> arrAdapters {
      L"auto", L"intel", L"nvidia"
   };
   std::wstring strExe(32768,L'\0');
   DWORD const uLength=GetModuleFileNameW(nullptr,strExe.data(),
      static_cast<DWORD>(strExe.size()));
   if(!uLength || uLength>=strExe.size())
      throw std::runtime_error {"Cannot resolve the current showcase executable"};
   strExe.resize(uLength);
   std::wstring strCommand=L"\""+strExe+L"\" --mesa-backend=";
   strCommand+=arrDrivers.at(static_cast<std::size_t>(theDriver));
   strCommand+=L" --mesa-adapter=";
   strCommand+=arrAdapters.at(static_cast<std::size_t>(theAdapter));
   STARTUPINFOW aStartup {};
   aStartup.cb=sizeof(aStartup);
   PROCESS_INFORMATION aProcess {};
   if(!CreateProcessW(strExe.c_str(),strCommand.data(),nullptr,nullptr,
      FALSE,0,nullptr,nullptr,&aStartup,&aProcess))
      throw std::runtime_error(std::format(
         "Cannot restart with selected Mesa backend (Windows error {})",
         GetLastError()));
   CloseHandle(aProcess.hThread);
   CloseHandle(aProcess.hProcess);
   return true;
}

/**
\brief Measures completed GPU work using a nonblocking OpenGL timer query.
\details A pending query is checked only for availability and a new query is
   started only when the previous sample is complete. Measurements refer to
   the bracketed draw pass, not the complete SDL frame or CPU processing.
*/
class GpuPassTimer final {
   GLuint uQuery {};
   bool bPending {};
   bool bRunning {};
   double flLastMs {};
   GpuRollingAverage aRollingAverage {};
   std::array<double,128> arrSamples {};
   std::size_t uSampleCount {};
   std::size_t uSampleNext {};
public:
   /**
   \brief Creates the OpenGL timer in the active GL context.
   \details This object must not outlive the current OpenGL context.
   \throw Nothing intentionally.
   */
   GpuPassTimer() { glGenQueries(1,&uQuery); }
   GpuPassTimer(GpuPassTimer const&)=delete;
   GpuPassTimer& operator=(GpuPassTimer const&)=delete;
   ~GpuPassTimer() { if(uQuery) glDeleteQueries(1,&uQuery); }

   /**
   \brief Polls the old sample and optionally begins a new measurement.
   \returns True if the following rendering calls are currently timed.
   \throw Nothing intentionally.
   */
   [[nodiscard]] bool Begin() {
      if(bPending) {
         GLuint uAvailable {};
         glGetQueryObjectuiv(uQuery,GL_QUERY_RESULT_AVAILABLE,&uAvailable);
         if(uAvailable) {
            GLuint64 uNanoseconds {};
            glGetQueryObjectui64v(uQuery,GL_QUERY_RESULT,&uNanoseconds);
            flLastMs=static_cast<double>(uNanoseconds)/1000000.0;
            aRollingAverage.Add(flLastMs);
            if(flLastMs>0.0) {
               arrSamples[uSampleNext]=flLastMs;
               uSampleNext=(uSampleNext+1)%arrSamples.size();
               uSampleCount=std::min(uSampleCount+1,arrSamples.size());
            }
            bPending=false;
         }
      }
      if(!bPending && uQuery) {
         glBeginQuery(GL_TIME_ELAPSED,uQuery);
         bRunning=true;
      }
      return bRunning;
   }

   /**
   \brief Ends a running GPU measurement without waiting for the GPU.
   \returns Nothing.
   \throw Nothing intentionally.
   */
   void End() {
      if(bRunning) {
         glEndQuery(GL_TIME_ELAPSED);
         bRunning=false;
         bPending=true;
      }
   }

   /**
   \brief Retrieves the most recently completed GPU pass duration.
   \returns GPU milliseconds, or zero before a sample is available.
   \throw Nothing.
   */
   [[nodiscard]] double LastMilliseconds() const noexcept { return flLastMs; }

   /**
   \brief Returns the arithmetic mean of the last 64 completed operations.
   \returns Average GPU pass duration or zero without samples.
   \throw Nothing.
   */
   [[nodiscard]] double AverageMilliseconds() const noexcept {
      return aRollingAverage.MeanMilliseconds();
   }

   /**
   \brief Clears all GPU statistics, for example after a backend switch.
   \returns Nothing.
   \throw Nothing.
   */
   void ResetStatistics() noexcept {
      aRollingAverage.Reset();
      arrSamples.fill(0.0);
      uSampleCount=0;
      uSampleNext=0;
      flLastMs=0.0;
   }

   /**
   \brief Calculates the rolling median over completed GPU samples.
   \returns Median GPU pass in milliseconds or zero while empty.
   \throw Nothing intentionally.
   */
   [[nodiscard]] double MedianMilliseconds() const {
      if(!uSampleCount) return 0.0;
      std::array<double,128> arrSorted=arrSamples;
      std::sort(arrSorted.begin(),arrSorted.begin()+uSampleCount);
      std::size_t const uMiddle=uSampleCount/2;
      return uSampleCount%2?arrSorted[uMiddle]:
         0.5*(arrSorted[uMiddle-1]+arrSorted[uMiddle]);
   }

   /**
   \brief Calculates the rolling 95th-percentile GPU duration.
   \returns P95 GPU pass in milliseconds or zero while empty.
   \throw Nothing intentionally.
   */
   [[nodiscard]] double P95Milliseconds() const {
      if(!uSampleCount) return 0.0;
      std::array<double,128> arrSorted=arrSamples;
      std::sort(arrSorted.begin(),arrSorted.begin()+uSampleCount);
      std::size_t const uIndex=static_cast<std::size_t>(
         std::ceil(0.95*static_cast<double>(uSampleCount)))-1;
      return arrSorted[uIndex];
   }
};

/**
\brief Updates the native window caption with backend and measured GPU time.
\details GPU timing is reported only if a completed query exists. This function
   never fabricates a benchmark result for a backend that has not run.
\param pWindow Live SDL window.
\param svName Showcase title.
\param theDriver Selected Mesa driver.
\param flGpuMs Last completed GPU pass, in milliseconds.
\returns Nothing.
\throw std::format_error If caption formatting fails.
*/
inline void UpdateGpuCaption(SDL_Window* const pWindow,
   std::string_view const svName,
   tensor_nebula::MesaDriver const theDriver,double const flGpuMs) {
   char const* const szDriver=theDriver==tensor_nebula::MesaDriver::d3d12?
      "D3D12" : theDriver==tensor_nebula::MesaDriver::softpipe?
      "Softpipe" : "Zink";
   std::string const strTitle=flGpuMs>0.0?
      std::format("{} | {} | GPU pass {:.3f} ms",svName,szDriver,flGpuMs):
      std::format("{} | {} | GPU pass pending",svName,szDriver);
   SDL_SetWindowTitle(pWindow,strTitle.c_str());
}

/**
\brief Updates a native caption with a rolling GPU-pass benchmark.
\details The median and P95 use at most the 128 latest completed timer
   samples, and are not complete frame timings. Only measured values appear.
\param pWindow SDL2 window.
\param svName Application name.
\param theDriver Active Gallium backend.
\param theTimer Completed GPU query statistics.
\returns Nothing.
\throw std::format_error If native caption formatting fails.
*/
inline void UpdateGpuCaption(SDL_Window* const pWindow,
   std::string_view const svName,
   tensor_nebula::MesaDriver const theDriver,GpuPassTimer const& theTimer) {
   if(theTimer.AverageMilliseconds()<=0.0) {
      UpdateGpuCaption(pWindow,svName,theDriver,0.0);
      return;
   }
   char const* const szDriver=theDriver==tensor_nebula::MesaDriver::d3d12?
      "D3D12" : theDriver==tensor_nebula::MesaDriver::softpipe?
      "Softpipe" : "Zink";
   std::string const strTitle=std::format(
      "{} | {} | GPU avg(64) {:.3f} ms",
      svName,szDriver,theTimer.AverageMilliseconds());
   SDL_SetWindowTitle(pWindow,strTitle.c_str());
}

} // namespace adecc::graphics
