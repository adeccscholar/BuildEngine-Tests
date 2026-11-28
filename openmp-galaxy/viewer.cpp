// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

#include "Galaxy.h"
#include "AsyncGalaxy.h"
#include "GalaxyRenderer.h"
#include "../graphics/common/OpenGLShowcase.h"
#include "../graphics/common/ManagedMesaControls.h"
#include "../graphics/common/MesaRuntime.h"
#include "../graphics/common/MesaSelection.h"

#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <string>
#include <string_view>

namespace {
using adecc::galaxy::AsyncGalaxy;
using adecc::galaxy::Configuration;
using adecc::galaxy::FrameSnapshot;
using adecc::galaxy::GalaxyRenderer;
using adecc::galaxy::GalaxyVisual;
using adecc::galaxy::Schedule;

/** \brief One deterministic visual preset for the analytic stellar disk. */
struct GalaxyPreset {
   char const* szName;
   int iStars;
   int iArms;
   float flTwist;
   float flScatter;
   float flThickness;
   float flBulge;
   float flGlow;
   float flNebula;
   float flTemperature;
};

constexpr std::array<GalaxyPreset,4> arrPresets {{
   {"Grand design / four arms",35000,4,.82F,.65F,1.0F,.14F,1.2F,.45F,.4F},
   {"Andromeda / broad disk",65000,3,.57F,.90F,.75F,.27F,1.0F,.62F,.26F},
   {"Starburst / luminous core",90000,5,1.12F,.62F,1.4F,.36F,2.0F,1.0F,.58F},
   {"Delicate spiral / six arms",45000,6,1.35F,.32F,.45F,.09F,.85F,.28F,.78F}
}};

/**
\brief Changes only source-defined analytic initial conditions and optics.
\param iPreset Selected row of the compile-time preset table.
\param theConfiguration The CPU physical model to configure.
\param theVisual The independent GLSL appearance controls.
\returns Nothing.
\throw Nothing.
*/
void ApplyPreset(int const iPreset,Configuration& theConfiguration,
   GalaxyVisual& theVisual) noexcept {
   GalaxyPreset const& aPreset=
      arrPresets[static_cast<std::size_t>(std::clamp(iPreset,0,3))];
   theConfiguration.count=static_cast<std::size_t>(aPreset.iStars);
   theConfiguration.arms=aPreset.iArms;
   theConfiguration.armTwist=aPreset.flTwist;
   theConfiguration.armScatter=aPreset.flScatter;
   theConfiguration.diskThickness=aPreset.flThickness;
   theConfiguration.bulgeFraction=aPreset.flBulge;
   theVisual.flGlow=aPreset.flGlow;
   theVisual.flNebula=aPreset.flNebula;
   theVisual.flColorTemperature=aPreset.flTemperature;
}

/**
\brief Displays an interactive OpenMP/oneTBB/Mesa Galaxy laboratory.
\details CPU physics remains an independent analytic central-field model.
   The official managed Dear ImGui SDL2/OpenGL3 backends own the interface,
   while the GL 3.3 renderer draws real OpenMP-produced snapshots.
\param theSelection Gallium driver and GPU preference chosen before SDL.
\returns Nothing.
\throw std::exception If native packages or GL resources fail.
*/
void Interactive(adecc::graphics::MesaSelection const& theSelection) {
   SDL_SetMainReady();
   OpenGLShowcase aApp {
      "BuildEngine | OpenMP Galaxy / Living Cosmos",
      ADECC_MESA_OPENGL_DLL,1540,920
   };
   GalaxyRenderer theRenderer;
   adecc::graphics::GpuPassTimer theGpuTimer;
   adecc::graphics::MesaBackendControls theBackendControls(
      theSelection.theDriver,theSelection.theAdapter);
   AsyncGalaxy theWorker;

   GLubyte const* const pGLRenderer=glGetString(GL_RENDERER);
   std::string const strGLRenderer=pGLRenderer?
      reinterpret_cast<char const*>(pGLRenderer):"Unknown GL renderer";
   bool const bSoftpipe=theSelection.theDriver==
      tensor_nebula::MesaDriver::softpipe;

   Configuration theConfiguration;
   GalaxyVisual theVisual;
   int iPreset=0;
   ApplyPreset(iPreset,theConfiguration,theVisual);
   int iStars=static_cast<int>(theConfiguration.count);
   int iThreads=std::clamp(SDL_GetCPUCount()-2,1,16);
   int iSchedule=1;
   int iHardwareScale=0;
   constexpr std::array<float,3> arrScales {1.0F,1.5F,2.0F};
   constexpr std::array<char const*,3> arrQuality {
      "100% / native pixels","150% / 2.25x pixels","200% / 4x pixels"
   };
   constexpr std::array<char const*,4> arrSchedules {
      "Serial / reference","OpenMP static","OpenMP dynamic","OpenMP guided"
   };

   float flTilt=.55F;
   float flSpin=.08F;
   float flDistance=16.0F;
   float flPanX {};
   float flPanY {};
   float flSpeed=1.0F;
   double flSimulationAccumulator {};
   double flLastCpuMs {};
   double flEnergy {};
   std::uint64_t uTotalSteps {};
   bool bSettingsOpen=true;
   bool bPaused=false;
   bool bAnimation=true;
   bool bResetTrails=false;
   bool bRefresh=true;
   bool bForceReset=true;
   bool bRunning=true;
   std::string strFailure;
   std::shared_ptr<FrameSnapshot const> pDisplayed;

   auto const theStart=std::chrono::steady_clock::now();
   while(bRunning && aApp.Running()) {
      aApp.BeginFrame();
      ImGuiIO const& theIO=ImGui::GetIO();
      if(auto pNew=theWorker.TakeComplete()) {
         if(!pNew->strError.empty())
            strFailure=pNew->strError;
         else {
            theRenderer.Upload(*pNew);
            flLastCpuMs=pNew->flSimulationMs;
            flEnergy=pNew->flEnergy;
            uTotalSteps=pNew->uSteps;
            pDisplayed=std::move(pNew);
            strFailure.clear();
         }
      }
      theVisual.flTime=bAnimation?
         std::chrono::duration<float>(
            std::chrono::steady_clock::now()-theStart).count():0.0F;
      float const flWidth=std::max(1.0F,theIO.DisplaySize.x);
      float const flHeight=std::max(1.0F,theIO.DisplaySize.y);
      constexpr float flToolbar=54.0F;
      constexpr float flMargin=10.0F;
      constexpr float flGutter=8.0F;
      float const flPanelWidth=bSettingsOpen?
         std::min(405.0F,std::max(290.0F,flWidth*.32F)):0.0F;
      ImVec2 const aOrigin {flMargin,flToolbar+flMargin};
      ImVec2 const aExtent {
         std::max(1.0F,flWidth-2*flMargin-
            (bSettingsOpen?flPanelWidth+flGutter:0.0F)),
         std::max(1.0F,flHeight-flToolbar-2*flMargin)
      };
      ImVec2 const aEnd {aOrigin.x+aExtent.x,aOrigin.y+aExtent.y};

      ImGui::SetNextWindowPos({0.0F,0.0F});
      ImGui::SetNextWindowSize(theIO.DisplaySize);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0.0F,0.0F});
      ImGui::Begin("OpenMP Galaxy stage",nullptr,
         ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
         ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|
         ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
      ImGui::PopStyleVar();
      ImDrawList* const pDraw=ImGui::GetWindowDrawList();
      pDraw->AddRectFilled({0.0F,0.0F},{flWidth,flToolbar},
         IM_COL32(5,14,32,255));
      pDraw->AddText({19.0F,18.0F},
         IM_COL32(106,226,242,255),
         "OPENMP GALAXY  /  LIVING COSMOS");
      ImGui::SetCursorScreenPos({flWidth-58.0F,8.0F});
      if(ImGui::InvisibleButton("##galaxy-settings-toggle",{46.0F,36.0F}))
         bSettingsOpen=!bSettingsOpen;
      ImVec2 const aMenuMin=ImGui::GetItemRectMin();
      ImVec2 const aMenuMax=ImGui::GetItemRectMax();
      pDraw->AddRectFilled(aMenuMin,aMenuMax,
         ImGui::IsItemHovered()?IM_COL32(39,85,119,255):
            IM_COL32(17,45,77,255),6.0F);
      for(int i=0;i<3;++i) {
         float const y=aMenuMin.y+10.5F+i*7.5F;
         pDraw->AddLine({aMenuMin.x+12.0F,y},{aMenuMin.x+34.0F,y},
            IM_COL32(227,251,255,255),2.3F);
      }

      // One real interaction surface: the texture is drawn over this
      // ImGui item, and no overlapping image widget steals mouse input.
      ImGui::SetCursorScreenPos(aOrigin);
      ImGui::InvisibleButton("##galaxy-viewport",aExtent,
         ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
      bool const bHovered=ImGui::IsItemHovered();
      bool const bActive=ImGui::IsItemActive();
      if(bHovered && bActive &&
         ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
         flSpin+=theIO.MouseDelta.x*.005F;
         flTilt=std::clamp(flTilt+theIO.MouseDelta.y*.005F,
            -1.55F,1.55F);
      }
      if(bHovered && bActive &&
         ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
         flPanX+=theIO.MouseDelta.x*2.0F/std::max(aExtent.x,1.0F);
         flPanY-=theIO.MouseDelta.y*2.0F/std::max(aExtent.y,1.0F);
      }
      if(bHovered && theIO.MouseWheel!=0.0F)
         flDistance=std::clamp(
            flDistance*std::pow(.88F,theIO.MouseWheel),2.0F,120.0F);

      if(pDisplayed) {
         ImVec2 const aDpi=theIO.DisplayFramebufferScale;
         float const flScale=bSoftpipe?1.0F:
            arrScales[static_cast<std::size_t>(iHardwareScale)];
         int const iWidth=bSoftpipe?
            std::max(1,static_cast<int>(aExtent.x*
               std::min({1.0F,320.0F/aExtent.x,180.0F/aExtent.y}))):
            std::clamp(static_cast<int>(std::ceil(aExtent.x*
               std::max(1.0F,aDpi.x)*flScale)),1,4096);
         int const iHeight=bSoftpipe?
            std::max(1,static_cast<int>(aExtent.y*
               std::min({1.0F,320.0F/aExtent.x,180.0F/aExtent.y}))):
            std::clamp(static_cast<int>(std::ceil(aExtent.y*
               std::max(1.0F,aDpi.y)*flScale)),1,4096);
         GalaxyVisual theRenderVisual=theVisual;
         if(!bSoftpipe)
            theRenderVisual.flPointSize*=
               static_cast<float>(iWidth)/std::max(aExtent.x,1.0F);
         bool const bTimed=theGpuTimer.Begin();
         GLuint const uTexture=theRenderer.Render(
            iWidth,iHeight,theRenderVisual,flTilt,flSpin,flDistance,flPanX,flPanY);
         if(bTimed)theGpuTimer.End();
         pDraw->AddImage(static_cast<ImTextureID>(uTexture),
            aOrigin,aEnd,{0.0F,1.0F},{1.0F,0.0F});
      }
      else {
         pDraw->AddRectFilled(aOrigin,aEnd,IM_COL32(4,8,25,255));
         pDraw->AddText({aOrigin.x+30.0F,aOrigin.y+30.0F},
            IM_COL32(184,219,235,255),
            "Preparing the seeded OpenMP stellar disk...");
      }

      pDraw->AddRectFilled({aOrigin.x+10.0F,aEnd.y-34.0F},
         {std::min(aOrigin.x+570.0F,aEnd.x-3.0F),aEnd.y-8.0F},
         IM_COL32(6,17,39,198),5.0F);
      pDraw->AddText({aOrigin.x+19.0F,aEnd.y-28.0F},
         IM_COL32(209,233,246,255),
         "Left drag: orbit   Right drag: pan   Wheel: zoom   F11: fullscreen");
      ImGui::End();

      if(bSettingsOpen) {
         ImGui::SetNextWindowPos({aEnd.x+flGutter,aOrigin.y});
         ImGui::SetNextWindowSize({flPanelWidth,aExtent.y});
         ImGui::Begin("Galaxy parameters",nullptr,
            ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|
            ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoCollapse);
         ImGui::TextColored({.36F,.91F,.90F,1.0F},
            "GALAXY / SCIENTIFIC & VISUAL LAB");
         ImGui::TextDisabled("Hide settings with the three-line button.");
         if(theBackendControls.Draw(strGLRenderer))
            bRunning=false;
         ImGui::SeparatorText("GALACTIC STRUCTURE");
         constexpr std::array<char const*,4> arrPresetNames {
            "Grand design / four arms",
            "Andromeda / broad disk",
            "Starburst / luminous core",
            "Delicate spiral / six arms"
         };
         if(ImGui::Combo("Galaxy preset",&iPreset,arrPresetNames.data(),4)) {
            ApplyPreset(iPreset,theConfiguration,theVisual);
            iStars=static_cast<int>(theConfiguration.count);
            bRefresh=true;
            bForceReset=true;
            bResetTrails=true;
         }
         if(ImGui::SliderInt("Star population",&iStars,5000,150000)) {
            theConfiguration.count=static_cast<std::size_t>(iStars);
            bRefresh=true;
         }
         bRefresh=ImGui::SliderInt("Spiral arms",&theConfiguration.arms,
            2,8)||bRefresh;
         bRefresh=ImGui::SliderFloat("Arm twist",&theConfiguration.armTwist,
            .10F,2.5F,"%.2f")||bRefresh;
         bRefresh=ImGui::SliderFloat("Arm scattering",&theConfiguration.armScatter,
            .03F,1.8F,"%.2f")||bRefresh;
         bRefresh=ImGui::SliderFloat("Disk thickness",&theConfiguration.diskThickness,
            .10F,3.0F,"%.2f")||bRefresh;
         bRefresh=ImGui::SliderFloat("Central bulge fraction",
            &theConfiguration.bulgeFraction,.0F,.75F,"%.2f")||bRefresh;

         ImGui::SeparatorText("GRAVITY / OPENMP");
         bRefresh=ImGui::SliderFloat("Central gravity",&theConfiguration.gravity,
            .5F,12.0F,"%.2f")||bRefresh;
         bRefresh=ImGui::SliderFloat("Softening",&theConfiguration.softening,
            .1F,2.0F,"%.2f")||bRefresh;
         bRefresh=ImGui::SliderFloat("Fixed timestep",&theConfiguration.dt,
            .002F,.025F,"%.4f s")||bRefresh;
         ImGui::Combo("Scheduler",&iSchedule,arrSchedules.data(),4);
         ImGui::SliderInt("OpenMP threads",&iThreads,1,16);
         ImGui::SliderFloat("Simulation speed",&flSpeed,.125F,8.0F,"%.2fx");
         if(ImGui::Button(bPaused?"Resume simulation":"Pause simulation"))
            bPaused=!bPaused;
         ImGui::SameLine();
         if(ImGui::Button("Reset seeded stars")) {
            bRefresh=true;
            bForceReset=true;
            bResetTrails=true;
         }

         ImGui::SeparatorText("LIGHT AND CINEMATIC EFFECTS");
         ImGui::SliderFloat("Star size",&theVisual.flPointSize,.4F,4.0F);
         ImGui::SliderFloat("Stellar glow",&theVisual.flGlow,.0F,3.0F);
         ImGui::SliderFloat("Twinkling",&theVisual.flTwinkle,.0F,1.0F);
         ImGui::SliderFloat("Nebula intensity",&theVisual.flNebula,.0F,1.5F);
         ImGui::SliderFloat("Persistent star trails",&theVisual.flTrail,.0F,.98F);
         ImGui::SliderFloat("Exposure",&theVisual.flExposure,.2F,3.0F);
         ImGui::SliderFloat("Warm/cool color",&theVisual.flColorTemperature,
            .0F,1.0F);
         ImGui::Checkbox("Animated visual effects",&bAnimation);
         if(ImGui::Button("Clear trails"))
            bResetTrails=true;
         if(!bSoftpipe) {
            ImGui::Combo("GPU render scale",&iHardwareScale,
               arrQuality.data(),static_cast<int>(arrQuality.size()));
         }
         else {
            ImGui::TextDisabled(
               "Softpipe: CPU rendering capped at 320 x 180 pixels.");
         }
         ImGui::SeparatorText("LIVE EVIDENCE");
         ImGui::Text("Particles: %zu | OpenMP workers: %d",
            theConfiguration.count,iThreads);
         ImGui::Text("Completed physics steps: %llu",
            static_cast<unsigned long long>(uTotalSteps));
         ImGui::Text("Last physics batch: %.3f ms",flLastCpuMs);
         ImGui::Text("Total specific energy: %.3f",flEnergy);
         ImGui::Text("GL draw mean (last 64): %.3f ms",
            theGpuTimer.AverageMilliseconds());
         ImGui::TextWrapped("GL_RENDERER: %s",strGLRenderer.c_str());
         ImGui::TextDisabled("Integrator: symplectic Euler / analytic potential");
         if(!strFailure.empty())
            ImGui::TextWrapped("Worker error: %s",strFailure.c_str());
         ImGui::TextDisabled("F1 about | F11 fullscreen | mouse only on image");
         ImGui::End();
      }

      if(bRefresh)
         bResetTrails=true;
      if(bResetTrails) {
         theRenderer.ResetTrails();
         bResetTrails=false;
      }
      adecc::graphics::UpdateGpuCaption(aApp.Window(),
         std::format("OpenMP Galaxy | {} stars | {} | {} threads | {:.1f} FPS | CPU {:.2f} ms/batch",
            theConfiguration.count,
            bPaused?"paused":arrSchedules[static_cast<std::size_t>(iSchedule)],
            iThreads,theIO.Framerate,flLastCpuMs),
         theSelection.theDriver,theGpuTimer);
      aApp.EndFrame();

      if(bPaused)
         flSimulationAccumulator=0;
      flSimulationAccumulator+=std::clamp(theIO.DeltaTime,0.0F,.05F)*
         static_cast<double>(flSpeed);
      flSimulationAccumulator=std::min(flSimulationAccumulator,
         static_cast<double>(theConfiguration.dt)*6.0);
      int const iSteps=bPaused?0:std::clamp(
         static_cast<int>(flSimulationAccumulator/theConfiguration.dt),0,4);
      if(iSteps>0 || bRefresh || !pDisplayed) {
         if(theWorker.Queue(theConfiguration,
               static_cast<Schedule>(iSchedule),iThreads,iSteps,bForceReset)) {
            flSimulationAccumulator-=iSteps*theConfiguration.dt;
            if(bPaused)flSimulationAccumulator=0;
            bRefresh=false;
            bForceReset=false;
         }
      }
   }
}

/**
\brief Windows GUI entrypoint for the BuildEngine OpenMP Galaxy.
\details Resolves Mesa selection before constructing the WGL/ImGui window.
\param hInstance Native executable instance.
\param hPrevious Unused previous instance.
\param pszCommandLine Command-line backend selection.
\param iShow Window show hint.
\returns Zero on normal completion, a positive native diagnostic otherwise.
\throw Nothing to the operating system.
*/
int WINAPI RunWinMain([[maybe_unused]] HINSTANCE const hInstance,
   [[maybe_unused]] HINSTANCE const hPrevious,
   LPSTR const pszCommandLine,[[maybe_unused]] int const iShow) {
   try {
      auto const theSelection=adecc::graphics::ParseMesaSelection(
         pszCommandLine);
      tensor_nebula::SelectMesaBackend(
         theSelection.theDriver,theSelection.theAdapter);
      Interactive(theSelection);
      return 0;
   }
   catch(std::exception const& aError) {
      MessageBoxA(nullptr,aError.what(),"OpenMP Galaxy startup",
         MB_OK|MB_ICONERROR);
      return 1;
   }
}

} // namespace

extern "C" {
   __declspec(dllexport) unsigned long NvOptimusEnablement=1UL;
   __declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;
}

int WINAPI WinMain(HINSTANCE const hInstance,
   HINSTANCE const hPrevious,LPSTR const pszCommandLine,int const iShow) {
   return RunWinMain(hInstance,hPrevious,pszCommandLine,iShow);
}
