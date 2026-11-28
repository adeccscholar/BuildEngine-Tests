#pragma once

#include "../tensor-nebula/MesaBackend.h"

#include <GL/glew.h>
#include <SDL.h>
#include <imgui.h>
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
\brief Stateful, shared Dear ImGui backend controls.
\details Selection is applied by a new process, never by replacing the active
   OpenGL function table or modifying an existing SDL/WGL context. The current
   managed Mesa package enables softpipe and d3d12 only. Zink remains visible
   as an unavailable future option and cannot be launched.
*/
class MesaBackendControls final {
   tensor_nebula::MesaDriver const theActiveDriver;
   tensor_nebula::PreferredAdapter const theActiveAdapter;
   int iRequestedDriver;
   int iRequestedAdapter;
public:
   /**
   \brief Initializes UI choices from the active backend request.
   \details Preserves selections until the user explicitly applies them.
   \param theDriver Current Gallium driver.
   \param theAdapter Current D3D12 adapter preference.
   \throw Nothing intentionally.
   */
   MesaBackendControls(tensor_nebula::MesaDriver const theDriver,
      tensor_nebula::PreferredAdapter const theAdapter) noexcept :
      theActiveDriver(theDriver),theActiveAdapter(theAdapter),
      iRequestedDriver(static_cast<int>(theDriver)),
      iRequestedAdapter(static_cast<int>(theAdapter)) {}

   /**
   \brief Displays the common driver and adapter selectors.
   \details The Apply button only starts a new process when the selection
      differs from the active request. A successful launch is reported to the
      caller so it can exit its current frame loop after EndFrame.
   \param svRenderer Actual GL_RENDERER evidence.
   \returns True when a replacement process has started.
   \throw std::runtime_error If CreateProcessW fails.
   */
   [[nodiscard]] bool Draw(std::string_view const svRenderer) {
      ImGui::SeparatorText("GRAPHICS BACKEND");
      static constexpr std::array<char const*,3> arrChoices {
         "Softpipe / CPU reference",
         "D3D12 / GPU (Mesa)",
         "Zink / Vulkan (not built)"
      };
      ImGui::Combo("OpenGL backend",&iRequestedDriver,
         arrChoices.data(),static_cast<int>(arrChoices.size()));
      if(iRequestedDriver==static_cast<int>(tensor_nebula::MesaDriver::zink)) {
         ImGui::TextDisabled(
            "Zink unavailable: managed Mesa 26.2.1 was built without Zink.");
      }
      static constexpr std::array<char const*,3> arrAdapters {
         "Automatic", "Intel", "NVIDIA"
      };
      if(iRequestedDriver==static_cast<int>(tensor_nebula::MesaDriver::d3d12)) {
         ImGui::Combo("D3D12 adapter",&iRequestedAdapter,
            arrAdapters.data(),static_cast<int>(arrAdapters.size()));
      }
      ImGui::TextWrapped("Actual renderer: %.*s",
         static_cast<int>(svRenderer.size()),svRenderer.data());
      bool const bChanged=iRequestedDriver!=static_cast<int>(theActiveDriver) ||
         iRequestedAdapter!=static_cast<int>(theActiveAdapter);
      if(bChanged) {
         ImGui::TextDisabled("Switching backend requires a new process.");
         if(iRequestedDriver==static_cast<int>(tensor_nebula::MesaDriver::zink)) {
            ImGui::BeginDisabled();
            ImGui::Button("Apply backend and restart");
            ImGui::EndDisabled();
         }
         else if(ImGui::Button("Apply backend and restart"))
            return LaunchMesaSelection(
               static_cast<tensor_nebula::MesaDriver>(iRequestedDriver),
               static_cast<tensor_nebula::PreferredAdapter>(iRequestedAdapter));
      }
      return false;
   }
};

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

} // namespace adecc::graphics
