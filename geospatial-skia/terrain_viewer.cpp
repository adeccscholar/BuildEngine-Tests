// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

#include "GeoData.h"
#include "AsyncGeoTerrain.h"
#include "GeoTerrainGL.h"
#include "../graphics/common/OpenGLShowcase.h"
#include "../graphics/common/ManagedMesaControls.h"
#include "../graphics/common/MesaSelection.h"
#include "../graphics/common/MesaRuntime.h"

#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace {
using adecc::geo::AsyncGeoTerrain;
using adecc::geo::GeoTerrainGL;
using adecc::geo::Method;
using adecc::geo::TerrainAppearance;
using adecc::geo::TerrainSnapshot;

/**
\brief Opens the original native Windows data-file chooser.
\returns User-approved file path, or an empty path when canceled.
\throw Nothing intentionally.
*/
[[nodiscard]] std::filesystem::path ChooseFile() {
   wchar_t wszFile[32768] {};
   OPENFILENAMEW theDialog {};
   theDialog.lStructSize=sizeof(theDialog);
   theDialog.lpstrFile=wszFile;
   theDialog.nMaxFile=32768;
   theDialog.lpstrFilter=L"Address data (*.dat;*.txt)\0*.dat;*.txt\0All files\0*.*\0";
   theDialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
   return GetOpenFileNameW(&theDialog)?
      std::filesystem::path(wszFile):std::filesystem::path{};
}

/**
\brief Opens a native folder chooser for CompareTest hierarchy roots.
\returns User-approved directory path, or empty on cancel.
\throw Nothing intentionally.
*/
[[nodiscard]] std::filesystem::path ChooseDirectory() {
   BROWSEINFOW theDialog {};
   theDialog.lpszTitle=
      L"Choose CompareTest hierarchy root containing city directories";
   theDialog.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
   PIDLIST_ABSOLUTE const pResult=SHBrowseForFolderW(&theDialog);
   if(!pResult)
      return {};
   wchar_t wszDirectory[MAX_PATH] {};
   bool const bOk=SHGetPathFromIDListW(pResult,wszDirectory)!=FALSE;
   CoTaskMemFree(pResult);
   return bOk?std::filesystem::path(wszDirectory):
      std::filesystem::path{};
}

/**
\brief Starts the 3D density laboratory using the existing managed Mesa DLL.
\details Only mathematical data processing occurs on oneTBB/OpenMP workers.
   SDL/ImGui and GL remain on the UI thread. Without input the startup scene
   is a clearly labeled deterministic synthetic demonstration.
\param theSelection Mesa driver and adapter parsed before creating WGL.
\param theInitial Optional genuine user input file or hierarchy root.
\returns Nothing.
\throw std::exception On GL or numerical setup failures.
*/
void Interactive(adecc::graphics::MesaSelection const& theSelection,
   std::filesystem::path const& theInitial) {
   OpenGLShowcase aApp {"BuildEngine | GeoSpatial / Density Observatory",
      ADECC_MESA_OPENGL_DLL,1540,930};
   GeoTerrainGL theRenderer;
   adecc::graphics::GpuPassTimer theGpuTimer;
   adecc::graphics::MesaBackendControls theBackendControls(
      theSelection.theDriver,theSelection.theAdapter);
   AsyncGeoTerrain theWorker;

   GLubyte const* const pRenderer=glGetString(GL_RENDERER);
   std::string const strRenderer=pRenderer?
      reinterpret_cast<char const*>(pRenderer):"Unknown OpenGL renderer";
   bool const bSoftpipe=
      theSelection.theDriver==tensor_nebula::MesaDriver::softpipe;

   std::filesystem::path theDataPath=theInitial;
   bool bSynthetic=theInitial.empty();
   double flSigma=2.8;
   int iMethod=2;
   int iThreads=std::clamp(SDL_GetCPUCount()-2,1,16);
   TerrainAppearance theAppearance;
   if(bSoftpipe)
      theAppearance.bBloom=false;
   bool bSettingsOpen=true;
   bool bRunning=true;
   bool bPendingChange=false;
   float flYaw=-.31F;
   float flPitch=.78F;
   float flDistance=21.0F;
   float flPanX {},flPanY {};
   int iHardwareScale=0;
   constexpr std::array<float,3> arrScale {1.0F,1.5F,2.0F};
   constexpr std::array<char const*,3> arrQuality {
      "100% / native pixels","150% / supersampled","200% / supersampled"
   };
   constexpr std::array<char const*,3> arrMethods {
      "Serial reference","oneTBB","LLVM OpenMP"
   };
   constexpr std::array<char const*,3> arrPalettes {
      "Ocean / jade / amber","Ocean / aurora","Plasma / topaz"
   };
   std::shared_ptr<TerrainSnapshot const> pDisplayed;
   std::string strError;
   std::uint64_t uLatestRequest=theWorker.RequestBuild(
      theDataPath,flSigma,static_cast<Method>(iMethod),iThreads,bSynthetic);
   std::uint64_t uAccepted {};
   auto theLastEdit=std::chrono::steady_clock::now();

   while(bRunning && aApp.Running()) {
      aApp.BeginFrame();
      if(auto pNew=theWorker.TakeCompleted()) {
         if(pNew->uRevision==uLatestRequest) {
            if(!pNew->strError.empty())
               strError=pNew->strError;
            else {
               theRenderer.Upload(*pNew);
               pDisplayed=std::move(pNew);
               uAccepted=pDisplayed->uRevision;
               strError.clear();
            }
         }
      }

      ImGuiIO const& theIO=ImGui::GetIO();
      float const flW=std::max(1.0F,theIO.DisplaySize.x);
      float const flH=std::max(1.0F,theIO.DisplaySize.y);
      constexpr float flToolbar=66.0F;
      constexpr float flMargin=10.0F;
      constexpr float flGutter=8.0F;
      float const flSidebar=bSettingsOpen?
         std::min(405.0F,std::max(290.0F,flW*.32F)):0.0F;
      ImVec2 const aOrigin {flMargin,flToolbar+flMargin};
      ImVec2 const aSize {
         std::max(1.0F,flW-2.0F*flMargin-
            (bSettingsOpen?flSidebar+flGutter:0.0F)),
         std::max(1.0F,flH-flToolbar-2.0F*flMargin)
      };
      ImVec2 const aEnd {aOrigin.x+aSize.x,aOrigin.y+aSize.y};

      ImGui::SetNextWindowPos({0.0F,0.0F});
      ImGui::SetNextWindowSize(theIO.DisplaySize);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0.0F,0.0F});
      ImGui::Begin("GeoSpatial Observatory stage",nullptr,
         ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
         ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|
         ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
      ImGui::PopStyleVar();
      ImDrawList* const pDraw=ImGui::GetWindowDrawList();
      pDraw->AddRectFilled({0.0F,0.0F},{flW,flToolbar},
         IM_COL32(4,20,37,255));
      pDraw->AddLine({0.0F,flToolbar-2.0F},
         {flW,flToolbar-2.0F},IM_COL32(0,204,231,164),1.5F);
      pDraw->AddText({20.0F,14.0F},IM_COL32(116,239,250,255),
         "BuildEngine   /   GEOSPATIAL DENSITY OBSERVATORY");
      pDraw->AddText({20.0F,39.0F},IM_COL32(124,159,184,255),
         "SCIENTIFIC DENSITY FIELD  |  GPU HEIGHT SURFACE");
      ImGui::SetCursorScreenPos({flW-58.0F,8.0F});
      if(ImGui::InvisibleButton("##geospatial-settings-toggle",{46.0F,36.0F}))
         bSettingsOpen=!bSettingsOpen;
      ImVec2 const aMenuMin=ImGui::GetItemRectMin();
      ImVec2 const aMenuMax=ImGui::GetItemRectMax();
      pDraw->AddRectFilled(aMenuMin,aMenuMax,
         ImGui::IsItemHovered()?IM_COL32(45,105,123,255):
            IM_COL32(23,62,85,255),6.0F);
      for(int i=0;i<3;++i) {
         float const y=aMenuMin.y+10.5F+i*7.5F;
         pDraw->AddLine({aMenuMin.x+12.0F,y},{aMenuMin.x+34.0F,y},
            IM_COL32(235,253,253,255),2.5F);
      }

      ImGui::SetCursorScreenPos(aOrigin);
      ImGui::InvisibleButton("##geospatial-viewport",aSize,
         ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
      bool const bHovered=ImGui::IsItemHovered();
      bool const bActive=ImGui::IsItemActive();
      if(bActive && bHovered &&
         ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
         flYaw+=theIO.MouseDelta.x*.007F;
         flPitch=std::clamp(flPitch+theIO.MouseDelta.y*.005F,
            .05F,1.48F);
      }
      if(bActive && bHovered &&
         ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
         flPanX+=theIO.MouseDelta.x*.02F;
         flPanY-=theIO.MouseDelta.y*.02F;
      }
      if(bHovered && theIO.MouseWheel!=0.0F)
         flDistance=std::clamp(
            flDistance*std::pow(.88F,theIO.MouseWheel),9.0F,95.0F);

      if(pDisplayed) {
         float const flDpiX=std::max(1.0F,theIO.DisplayFramebufferScale.x);
         float const flDpiY=std::max(1.0F,theIO.DisplayFramebufferScale.y);
         float const flScale=bSoftpipe?1.0F:
            arrScale[static_cast<std::size_t>(iHardwareScale)];
         float const flSoftware=std::min({
            1.0F,320.0F/std::max(1.0F,aSize.x),
            180.0F/std::max(1.0F,aSize.y)
         });
         int const iRW=bSoftpipe?
            std::max(1,static_cast<int>(aSize.x*flSoftware)):
            std::clamp(static_cast<int>(std::ceil(aSize.x*flDpiX*flScale)),
               1,4096);
         int const iRH=bSoftpipe?
            std::max(1,static_cast<int>(aSize.y*flSoftware)):
            std::clamp(static_cast<int>(std::ceil(aSize.y*flDpiY*flScale)),
               1,4096);
         bool const bTimed=theGpuTimer.Begin();
         GLuint const uTexture=theRenderer.Render(iRW,iRH,
            theAppearance,flYaw,flPitch,flDistance,flPanX,flPanY);
         if(bTimed)
            theGpuTimer.End();
         pDraw->AddImage(static_cast<ImTextureID>(uTexture),aOrigin,aEnd,
            {0.0F,1.0F},{1.0F,0.0F});
      }
      else {
         pDraw->AddRectFilled(aOrigin,aEnd,IM_COL32(5,13,29,255));
         pDraw->AddText({aOrigin.x+26.0F,aOrigin.y+28.0F},
            IM_COL32(196,228,238,255),
            "Preparing Gaussian-smoothed density with oneTBB / OpenMP...");
      }
      // The legend reports unitless normalized density, never elevation.
      if(pDisplayed) {
         ImVec2 const legendMin {aOrigin.x+22.0F,aOrigin.y+74.0F};
         ImVec2 const legendMax {legendMin.x+13.0F,legendMin.y+136.0F};
         for(int i=0;i<68;++i) {
            float const t=static_cast<float>(i)/67.0F;
            ImU32 color=IM_COL32(4,114,149,245);
            if(t>0.75F)
               color=IM_COL32(252,193,98,245);
            else if(t>0.35F)
               color=IM_COL32(16,210,209,245);
            float const y0=legendMin.y+(1.0F-t)*136.0F;
            pDraw->AddRectFilled({legendMin.x,y0},
               {legendMax.x,y0+2.4F},color);
         }
         pDraw->AddText({legendMin.x,legendMin.y-22.0F},
            IM_COL32(225,242,250,255),"NORMALIZED DENSITY");
         pDraw->AddText({legendMax.x+8.0F,legendMin.y-4.0F},
            IM_COL32(214,227,237,255),"1.00");
         pDraw->AddText({legendMax.x+8.0F,legendMin.y+62.0F},
            IM_COL32(214,227,237,255),"0.50");
         pDraw->AddText({legendMax.x+8.0F,legendMax.y-12.0F},
            IM_COL32(214,227,237,255),"0.00");
      }
      pDraw->AddRectFilled({aOrigin.x+10.0F,aEnd.y-35.0F},
         {std::min(aOrigin.x+610.0F,aEnd.x-3.0F),aEnd.y-7.0F},
         IM_COL32(6,17,35,206),5.0F);
      pDraw->AddText({aOrigin.x+20.0F,aEnd.y-29.0F},
         IM_COL32(217,236,247,255),
         "Left drag: orbit | Right drag: pan | Wheel: zoom | F11: fullscreen");
      if(pDisplayed && pDisplayed->bSynthetic)
         pDraw->AddText({aOrigin.x+24.0F,aOrigin.y+22.0F},
            IM_COL32(255,187,106,255),
            "SYNTHETIC EXAMPLE / NOT REAL GEOGRAPHIC ADDRESSES");
      ImGui::End();

      if(bSettingsOpen) {
         ImGui::SetNextWindowPos({aEnd.x+flGutter,aOrigin.y});
         ImGui::SetNextWindowSize({flSidebar,aSize.y});
         ImGui::Begin("Geospatial settings",nullptr,
            ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|
            ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoCollapse);
         ImGui::TextColored({.33F,.91F,.93F,1.0F},
            "GEO / NUMERICAL DENSITY ANALYSIS");
         ImGui::TextDisabled("Hide controls with the top-right three-line icon.");
         if(theBackendControls.Draw(strRenderer))
            bRunning=false;
         ImGui::SeparatorText("INPUT AND SCIENTIFIC DATA");
         ImGui::TextWrapped("Requested source: %s",bSynthetic?
            "Synthetic demonstration, no measured addresses":
            theDataPath.string().c_str());
         if(pDisplayed)
            ImGui::Text("Currently displayed: %s",
               pDisplayed->bSynthetic?"SYNTHETIC":"REAL INPUT");
         if(ImGui::Button("Open address file")) {
            auto const theSelected=ChooseFile();
            if(!theSelected.empty()) {
               theDataPath=theSelected;
               bSynthetic=false;
               bPendingChange=true;
            }
         }
         ImGui::SameLine();
         if(ImGui::Button("Open hierarchy")) {
            auto const theSelected=ChooseDirectory();
            if(!theSelected.empty()) {
               theDataPath=theSelected;
               bSynthetic=false;
               bPendingChange=true;
            }
         }
         if(ImGui::Button("Synthetic test data")) {
            bSynthetic=true;
            bPendingChange=true;
         }
         ImGui::SameLine();
         if(ImGui::Button("Reload/recalculate"))
            bPendingChange=true;
         ImGui::TextDisabled("Elevation encodes address density, not altitude.");
         ImGui::SeparatorText("GAUSSIAN DENSITY");
         float flSigmaEdit=static_cast<float>(flSigma);
         if(ImGui::SliderFloat("Gaussian sigma (cells)",&flSigmaEdit,
            .7F,9.0F,"%.2f")) {
            flSigma=flSigmaEdit;
            bPendingChange=true;
         }
         if(ImGui::Combo("Compute implementation",&iMethod,
            arrMethods.data(),static_cast<int>(arrMethods.size())))
            bPendingChange=true;
         if(ImGui::SliderInt("OpenMP workers",&iThreads,1,16))
            bPendingChange=true;
         if(pDisplayed) {
            ImGui::Text("Addresses: %zu | Rejected: %zu",
               pDisplayed->uAddresses,pDisplayed->uRejected);
            ImGui::Text("Grid: %d x %d | Peak %.5f",
               pDisplayed->iGridWidth,pDisplayed->iGridHeight,
               pDisplayed->flPeak);
            ImGui::Text("Source load: %.2f ms | Smoothing: %.2f ms",
               pDisplayed->flReadMs,pDisplayed->flBuildMs);
         }
         ImGui::Text("Revision: requested %llu / accepted %llu",
            static_cast<unsigned long long>(uLatestRequest),
            static_cast<unsigned long long>(uAccepted));
         if(!strError.empty())
            ImGui::TextWrapped("Input processing error: %s",strError.c_str());

         ImGui::SeparatorText("DENSITY OBSERVATORY");
         if(pDisplayed) {
            ImGui::TextColored({0.28F,0.89F,0.92F,1.0F},
               "NORMALIZED GAUSSIAN DENSITY");
            ImGui::Text("Min %.4f     Mean %.4f     Max 1.0000",
               pDisplayed->flDensityMinimum,pDisplayed->flDensityMean);
            ImGui::Text("Source point overlay: %zu / %zu",
               pDisplayed->vecSourceSamples.size(),pDisplayed->uAddresses);
            ImGui::Text("Grid vertices: %zu | Triangles: %zu",
               pDisplayed->vecVertices.size(),
               static_cast<std::size_t>(
                  (pDisplayed->iGridWidth-1)*(pDisplayed->iGridHeight-1)*2));
            ImGui::Text("GPU (rolling 64): %.3f ms",
               theGpuTimer.AverageMilliseconds());
         }
         ImGui::SeparatorText("3D GRAPHICS EFFECTS");
         ImGui::Checkbox("Local density grid",&theAppearance.bGrid);
         ImGui::Checkbox("Density sample glow",&theAppearance.bSamples);
         ImGui::Checkbox("Luminous highlights",&theAppearance.bGlow);
         ImGui::Checkbox("GPU bloom and vignette",&theAppearance.bBloom);
         ImGui::TextDisabled("Point glow samples actual input coordinates.");
         ImGui::Combo("Height palette",&theAppearance.iPalette,
            arrPalettes.data(),static_cast<int>(arrPalettes.size()));
         ImGui::SliderFloat("Visual height",&theAppearance.flElevation,
            .15F,3.0F,"%.2fx");
         ImGui::Checkbox("Iso-density contours",&theAppearance.bContours);
         if(theAppearance.bContours) {
            ImGui::SliderFloat("Contour interval",&theAppearance.flContourSpacing,
               .035F,.35F,"%.3f");
            ImGui::SliderFloat("Contour intensity",
               &theAppearance.flContourStrength,0.0F,1.0F,"%.2f");
         }
         ImGui::Checkbox("Wireframe view",&theAppearance.bWireframe);
         ImGui::SliderFloat("Light azimuth",&theAppearance.flLightAzimuth,
            -3.14F,3.14F);
         ImGui::SliderFloat("Light elevation",&theAppearance.flLightElevation,
            .0F,1.57F);
         ImGui::SliderFloat("Ambient light",&theAppearance.flAmbient,
            .05F,.90F);
         ImGui::SliderFloat("Atmospheric haze",&theAppearance.flFog,
            0.0F,1.0F);
         ImGui::SliderFloat("Exposure",&theAppearance.flExposure,
            .4F,2.4F);

         ImGui::SeparatorText("CAMERA AND BACKEND");
         ImGui::SliderFloat("Yaw",&flYaw,-3.14F,3.14F);
         ImGui::SliderFloat("Pitch",&flPitch,.05F,1.48F);
         ImGui::SliderFloat("Distance",&flDistance,9.0F,95.0F);
         if(ImGui::Button("Reset camera")) {
            flYaw=-.31F;flPitch=.78F;flDistance=21.0F;
            flPanX=flPanY=0;
         }
         if(bSoftpipe)
            ImGui::TextDisabled("Softpipe: 320 x 180 CPU pixel preview.");
         else
            ImGui::Combo("Hardware render resolution",&iHardwareScale,
               arrQuality.data(),static_cast<int>(arrQuality.size()));
         ImGui::Text("GL pass (last 64): %.3f ms",
            theGpuTimer.AverageMilliseconds());
         ImGui::TextWrapped("Actual GL_RENDERER: %s",strRenderer.c_str());
         ImGui::End();
      }
      if(bPendingChange &&
         std::chrono::steady_clock::now()-theLastEdit>=
            std::chrono::milliseconds {120}) {
         uLatestRequest=theWorker.RequestBuild(theDataPath,flSigma,
            static_cast<Method>(iMethod),iThreads,bSynthetic);
         bPendingChange=false;
         theLastEdit=std::chrono::steady_clock::now();
      }
      adecc::graphics::UpdateGpuCaption(aApp.Window(),
         std::format("GeoSpatial Density | {} | {} points | {}",
            bSynthetic?"synthetic preview":"input data",
            pDisplayed?pDisplayed->uAddresses:0,
            iMethod==0?"Serial":iMethod==1?"oneTBB":"OpenMP"),
         theSelection.theDriver,theGpuTimer);
      aApp.EndFrame();
   }
}

/**
\brief Windows entrypoint for the BuildEngine managed Mesa GeoSpatial terrain.
\details Parses backend selection before opening WGL; optional source path
   is accepted only after consuming explicit Mesa arguments.
\param hInstance Executable module.
\param hPrevious Previous instance (unused).
\param pszArguments WinMain arguments without executable path.
\param iShow Window show hint.
\returns Zero after normal termination; nonzero on startup failure.
\throw Nothing to Windows.
*/
int WINAPI RunWinMain([[maybe_unused]] HINSTANCE const hInstance,
   [[maybe_unused]] HINSTANCE const hPrevious,
   char const* const pszArguments,[[maybe_unused]] int const iShow) {
   try {
      auto const theSelection=adecc::graphics::ParseMesaSelection(pszArguments);
      tensor_nebula::SelectMesaBackend(
         theSelection.theDriver,theSelection.theAdapter);
      std::filesystem::path theInitial;
      int iCount {};
      LPWSTR* const pArgs=CommandLineToArgvW(GetCommandLineW(),&iCount);
      if(pArgs) {
         for(int i=1;i<iCount;++i) {
            std::wstring_view const svArgument=pArgs[i];
            if(svArgument.starts_with(L"--mesa-backend=") ||
               svArgument.starts_with(L"--mesa-adapter="))
               continue;
            theInitial=pArgs[i];
            break;
         }
         LocalFree(pArgs);
      }
      SDL_SetMainReady();
      Interactive(theSelection,theInitial);
      return 0;
   }
   catch(std::exception const& theError) {
      MessageBoxA(nullptr,theError.what(),"GeoSpatial Density Observatory",
         MB_OK|MB_ICONERROR);
      return 1;
   }
}
} // namespace

extern "C" {
   __declspec(dllexport) unsigned long NvOptimusEnablement=1UL;
   __declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;
}

int WINAPI WinMain(HINSTANCE const hInstance,HINSTANCE const hPrevious,
   LPSTR const pszArguments,int const iShow) {
   return RunWinMain(hInstance,hPrevious,pszArguments,iShow);
}
