// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#pragma once

#include "VTKScenes.h"
#include "VTKGraphicsSelection.h"

#include <vtkActor.h>
#include <vtkAxesActor.h>
#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkColorTransferFunction.h>
#include <vtkCommand.h>
#include <vtkCoordinate.h>
#include <vtkCubeAxesActor.h>
#include <vtkCutter.h>
#include <vtkGPUVolumeRayCastMapper.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkLookupTable.h>
#include <vtkNew.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOrientationMarkerWidget.h>
#include <vtkOutlineFilter.h>
#include <vtkPNGWriter.h>
#include <vtkPiecewiseFunction.h>
#include <vtkPlane.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkVolume.h>
#include <vtkVolumeProperty.h>
#include <vtkWindowToImageFilter.h>

#include <tbb/task_group.h>

#if defined(_WIN32)
#include <windows.h>
#include <vtkWin32OpenGLRenderWindow.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <exception>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace vtkstudio {

inline bool bInteractiveLogging=true;


/**
\brief Extracts a single verified OpenGL string from VTK's capability report.
\details Uses VTK's own live context query rather than guessing from
   linked library names or the adapter preference.
\param svCapabilities Native vtkOpenGLRenderWindow capability report.
\param svLabel Prefix used by VTK 9.7.2, including its trailing colon.
\returns The reported value, or unavailable when no context value exists.
\throw std::bad_alloc When memory allocation fails.
*/
[[nodiscard]] inline std::string CapabilityValue(
   std::string_view const svCapabilities,
   std::string_view const svLabel) {
   std::size_t const uStart=svCapabilities.find(svLabel);
   if(uStart==std::string_view::npos)
      return "unavailable";
   std::size_t uBegin=uStart+svLabel.size();
   while(uBegin<svCapabilities.size() &&
      (svCapabilities[uBegin]==' ' || svCapabilities[uBegin]=='\t'))
      ++uBegin;
   std::size_t const uEnd=svCapabilities.find_first_of("\r\n",uBegin);
   return std::string {svCapabilities.substr(uBegin,
      uEnd==std::string_view::npos?
         std::string_view::npos:uEnd-uBegin)};
}

/**
\brief Actual graphics-context report, independent of compiled packages.
\details Software detection is conservative: only known software renderer
   signatures are flagged; all other devices remain unclassified rather
   than being falsely certified as hardware.
*/
struct GraphicsReport final {
   std::string strVendor;
   std::string strRenderer;
   std::string strVersion;
   bool bSoftwareCandidate {};
};

/**
\brief Reports the real OpenGL ICD/renderer after context creation.
\details vtkOpenGLRenderWindow::ReportCapabilities executes live glGetString
   queries. No real GPU usage is inferred merely from the system opengl32.dll.
\param pWindow An initialized window that has already rendered a frame.
\returns Diagnostic strings and a known-software marker.
\throw std::runtime_error If no VTK OpenGL backend is active.
*/
[[nodiscard]] inline GraphicsReport InspectGraphics(
   vtkRenderWindow* const pWindow) {
   auto* const pGL=vtkOpenGLRenderWindow::SafeDownCast(pWindow);
   if(!pGL)
      throw std::runtime_error {
         "VTK did not create an OpenGL rendering context"};
   int iMajor {},iMinor {};
   pGL->GetOpenGLVersion(iMajor,iMinor);
   char const* const szCapabilities=pGL->ReportCapabilities();
   std::string_view const svCapabilities=szCapabilities?
      szCapabilities:"";
   GraphicsReport aResult {
      CapabilityValue(svCapabilities,"OpenGL vendor string:"),
      CapabilityValue(svCapabilities,"OpenGL renderer string:"),
      CapabilityValue(svCapabilities,"OpenGL version string:")
   };
   std::string strLower=aResult.strRenderer;
   std::transform(strLower.begin(),strLower.end(),strLower.begin(),
      [](unsigned char const uChar) {
         return static_cast<char>(std::tolower(uChar));
      });
   aResult.bSoftwareCandidate=
      strLower.find("llvmpipe")!=std::string::npos ||
      strLower.find("softpipe")!=std::string::npos ||
      strLower.find("gdi generic")!=std::string::npos ||
      strLower.find("software rasterizer")!=std::string::npos ||
      strLower.find("swrast")!=std::string::npos;
#if defined(VTK_MANAGED_MESA_RUNTIME)
   constexpr std::string_view svBackend="managed-mesa";
#else
   constexpr std::string_view svBackend="windows-system-opengl";
#endif
   if(bInteractiveLogging) std::println(
      "VTK|OPENGL|backend={}|api={}.{}|vendor={}|renderer={}|version={}|"
      "software_signature={}",
      svBackend,iMajor,iMinor,
      aResult.strVendor,aResult.strRenderer,aResult.strVersion,
      aResult.bSoftwareCandidate?1:0);
#if defined(_WIN32)
   HMODULE const hModule=GetModuleHandleW(L"opengl32.dll");
   if(hModule) {
      std::array<char,4096> arrPath {};
      DWORD const uLength=GetModuleFileNameA(hModule,arrPath.data(),
         static_cast<DWORD>(arrPath.size()));
      if(uLength>0 && uLength<arrPath.size()) {
         if(bInteractiveLogging) std::println("VTK|OPENGL|loaded_opengl32={}",arrPath.data());
#if defined(VTK_MANAGED_MESA_RUNTIME)
         // A selected Mesa backend is not sufficient evidence: reject the
         // Windows System32 dispatcher when a managed WGL DLL was required.
         std::array<char,4096> arrSystem {};
         UINT const uSystem=GetSystemDirectoryA(arrSystem.data(),
            static_cast<UINT>(arrSystem.size()));
         if(uSystem && uSystem<arrSystem.size()) {
            std::string strActual=arrPath.data();
            std::string strSystem=arrSystem.data();
            auto ToLower=[](std::string& strValue) {
               std::transform(strValue.begin(),strValue.end(),
                  strValue.begin(),[](unsigned char const uValue) {
                     return static_cast<char>(std::tolower(uValue));
                  });
            };
            ToLower(strActual);
            ToLower(strSystem);
            if(strActual==strSystem+"\\opengl32.dll")
               throw std::runtime_error(
                  "Managed Mesa requested, but Windows system opengl32.dll loaded. "
                  "Reconfigure and install the VTK managed-Mesa runtime before starting.");
         }
#endif
      }
   }
#endif
   return aResult;
}

/**
\brief Verifies the installed Windows OpenGL provider without VTK scene work.
\details Creates the smallest native VTK renderer and never generates
   volumetric data, surfaces, flow lines or a PNG.
\returns Zero when VTK reports an actual OpenGL version and renderer.
\throw std::exception On graphics-context initialization failures.
*/
[[nodiscard]] inline int DiagnoseOpenGL() {
   vtkNew<vtkRenderer> pRenderer;
   pRenderer->SetBackground(0.03,0.03,0.07);
   vtkNew<vtkRenderWindow> pWindow;
   pWindow->SetWindowName("BuildEngine | VTK OpenGL diagnosis");
   pWindow->SetSize(160,120);
   pWindow->AddRenderer(pRenderer);
   std::println("VTK|OPENGL|phase=create-context");
   pWindow->Render();
   GraphicsReport const aReport=InspectGraphics(pWindow);
   bool const bPassed=aReport.strRenderer!="unavailable" &&
      aReport.strVersion!="unavailable";
   std::println("SHOWCASE|CHECK|vtk-opengl-context|{}|renderer={}",
      bPassed?"PASS":"FAIL",aReport.strRenderer);
   std::println("SHOWCASE|RESULT|{}",bPassed?"PASS":"FAIL");
   pWindow->Finalize();
   return bPassed?0:1;
}

/**
\brief Current scientific theater and render statistics.
\details GPU processing is performed by native VTK OpenGL2, while the
   displayed frame measurement is end-to-end wall-clock Render() duration,
   not a fabricated GPU timestamp query.
*/
struct Theater final {
   using Clock=std::chrono::steady_clock;
   vtkSmartPointer<vtkRenderWindow> pWindow;
   vtkSmartPointer<vtkRenderWindowInteractor> pInteractor;
   vtkSmartPointer<vtkPolyDataMapper> pSurfaceMapper;
   vtkSmartPointer<vtkPolyDataMapper> pWireMapper;
   vtkSmartPointer<vtkPolyDataMapper> pFlowMapper;
   vtkSmartPointer<vtkGPUVolumeRayCastMapper> pVolumeMapper;
   vtkSmartPointer<vtkCutter> pCutter;
   vtkSmartPointer<vtkPlane> pSlicePlane;
   vtkSmartPointer<vtkTextActor> pHud;
   vtkSmartPointer<vtkTextActor> pSurfaceTitle;
   vtkSmartPointer<vtkTextActor> pVolumeTitle;
   vtkSmartPointer<vtkTextActor> pFlowTitle;
   tbb::task_group theTasks;
   std::mutex theMutex;
   std::optional<SceneFrame> optCompleted;
   std::string strWorkerFailure;
   std::atomic<bool> bWorkerBusy {false};
   Scene theScene {Scene::PlasmaReactor};
   int iResolution {129};
   std::atomic<int> iRevision {0};
   bool bDirty {true};
   bool bPlaying {true};
   bool bShowFlow {true};
   bool bShowVolume {true};
   GraphicsReport aGraphics;
   GraphicsSelection aRequestedGraphics;
   bool bGraphicsSelectionPending {};
   std::optional<GraphicsSelection> optGraphicsMenu;
   std::optional<PipelineMode> optPipelineMode;
   HMENU hPipelineMenu {};
#if defined(_WIN32)
   HWND hMenuWindow {};
   HMENU hGraphicsMenu {};
   WNDPROC pPreviousWindowProc {};
#endif
   bool bRedrawRequested {};
   bool bFullscreenPending {};
   bool bExitPending {};
   bool bTimerActive {};
   bool bFullscreen {};
#if defined(_WIN32)
   WINDOWPLACEMENT aNormalPlacement {sizeof(WINDOWPLACEMENT)};
   LONG_PTR iNormalStyle {};
   LONG_PTR iNormalExStyle {};
#endif
   double flPhase {};
   double flIsoValue {0.52};
   double flSlicePosition {};
   double flGenerationMs {};
   double flPipelineMs {};
   vtkIdType iTriangles {};
   vtkIdType iFlowCells {};
   std::array<double,64> arrRenderMs {};
   std::size_t uRenderCount {};
   double flRenderSum {};
   Clock::time_point tpLastRequest {Clock::now()};
   Clock::time_point tpLastTick {Clock::now()};

#if defined(_WIN32) && defined(VTK_MANAGED_MESA_RUNTIME)
   static LRESULT CALLBACK GraphicsMenuProc(HWND hWindow,UINT uMessage,
      WPARAM aWParam,LPARAM aLParam) {
      auto* pState=static_cast<Theater*>(GetPropW(hWindow,L"BuildEngineVTKTheater"));
      if(!pState)
         return DefWindowProcW(hWindow,uMessage,aWParam,aLParam);
      if(uMessage==WM_COMMAND && HIWORD(aWParam)==0 && aLParam==0) {
         unsigned const uId=LOWORD(aWParam);
         if(uId>=47101 && uId<=47103) {
            pState->optPipelineMode=static_cast<PipelineMode>(uId-47101);
            return 0;
            }
         if(uId>=47001 && uId<=47005) {
            // Defer process restart until the VTK event callback returns.
            pState->optGraphicsMenu.emplace(GraphicsSelection {
               uId==47004?"zink":uId==47005?"softpipe":"d3d12",
               uId==47002?"intel":uId==47003?"nvidia":"auto",true});
            pState->bGraphicsSelectionPending=true;
            return 0;
            }
         }
      auto const pPrevious=pState->pPreviousWindowProc;
      if(uMessage==WM_NCDESTROY) {
         RemovePropW(hWindow,L"BuildEngineVTKTheater");
         pState->hMenuWindow=nullptr;
         }
      return CallWindowProcW(pPrevious,hWindow,uMessage,aWParam,aLParam);
      }

   /**
   \\brief Install a native graphics menu on the existing VTK main window.
   \\details No additional graphics context or UI message loop is created.
   \\returns Nothing.
   \\throw std::runtime_error On native menu or subclass failure.
   */
   void InstallGraphicsMenu() {
      auto* pNative=vtkWin32OpenGLRenderWindow::SafeDownCast(pWindow.GetPointer());
      if(!pNative || !pNative->GetWindowId())
         throw std::runtime_error {"Missing VTK native window"};
      hMenuWindow=pNative->GetWindowId();
      hGraphicsMenu=CreateMenu();
      HMENU hPopup=CreatePopupMenu();
      if(!hGraphicsMenu || !hPopup) {
         if(hPopup) DestroyMenu(hPopup);
         throw std::runtime_error {"Cannot create VTK graphics menu"};
         }
      bool const bItems=
         AppendMenuW(hPopup,MF_STRING,47001,L"D3D12 / Automatic") &&
         AppendMenuW(hPopup,MF_STRING,47002,L"D3D12 / Intel") &&
         AppendMenuW(hPopup,MF_STRING,47003,L"D3D12 / NVIDIA") &&
         AppendMenuW(hPopup,MF_STRING,47004,L"Zink / Vulkan (automatic)") &&
         AppendMenuW(hPopup,MF_STRING,47005,L"Softpipe / CPU");
      if(!bItems || !AppendMenuW(hGraphicsMenu,MF_POPUP,
         reinterpret_cast<UINT_PTR>(hPopup),L"Graphics")) {
         DestroyMenu(hPopup);
         throw std::runtime_error {"Cannot populate VTK graphics menu"};
         }
      UINT const uActive=aRequestedGraphics.strDriver=="zink"?47004:
         aRequestedGraphics.strDriver=="softpipe"?47005:
         aRequestedGraphics.strAdapter=="intel"?47002:
         aRequestedGraphics.strAdapter=="nvidia"?47003:47001;
      CheckMenuRadioItem(hPopup,47001,47005,uActive,MF_BYCOMMAND);
      hPipelineMenu=CreatePopupMenu();
      if(!hPipelineMenu || !AppendMenuW(hPipelineMenu,MF_STRING,47101,L"Sequential") ||
         !AppendMenuW(hPipelineMenu,MF_STRING,47102,L"Procedure parallel") ||
         !AppendMenuW(hPipelineMenu,MF_STRING,47103,L"Optimized / multithreaded") ||
         !AppendMenuW(hGraphicsMenu,MF_POPUP,reinterpret_cast<UINT_PTR>(hPipelineMenu),L"Pipeline"))
         throw std::runtime_error {"Cannot create VTK pipeline menu"};
      CheckMenuRadioItem(hPipelineMenu,47101,47103,47101+static_cast<UINT>(thePipelineMode),MF_BYCOMMAND);
      if(!SetPropW(hMenuWindow,L"BuildEngineVTKTheater",this))
         throw std::runtime_error {"Cannot associate VTK graphics menu"};
      SetLastError(0);
      pPreviousWindowProc=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
         hMenuWindow,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(&GraphicsMenuProc)));
      if(!pPreviousWindowProc) {
         RemovePropW(hMenuWindow,L"BuildEngineVTKTheater");
         throw std::runtime_error {"Cannot install VTK graphics menu handler"};
         }
      if(!SetMenu(hMenuWindow,hGraphicsMenu))
         throw std::runtime_error {"Cannot attach VTK graphics menu"};
      DrawMenuBar(hMenuWindow);
      }
#endif

   Theater()=default;
   Theater(Theater const&)=delete;
   Theater& operator=(Theater const&)=delete;

   ~Theater() {
      // Task workers never touch a GL context, but their results and
      // this state must remain alive until the final task has exited.
      theTasks.wait();
#if defined(_WIN32) && defined(VTK_MANAGED_MESA_RUNTIME)
      if(hMenuWindow && IsWindow(hMenuWindow)) {
         if(pPreviousWindowProc) SetWindowLongPtrW(hMenuWindow,GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(pPreviousWindowProc));
         RemovePropW(hMenuWindow,L"BuildEngineVTKTheater");
         if(GetMenu(hMenuWindow)==hGraphicsMenu) SetMenu(hMenuWindow,nullptr);
         }
      if(hGraphicsMenu) DestroyMenu(hGraphicsMenu);
#endif
   }

   /**
   \brief Schedule a complete new VTK frame using managed oneTBB.
   \details At most one worker computes fields, FlyingEdges, normals and
      StreamTracer geometry. Pending changes supersede obsolete results.
   \returns Nothing.
   \throw Does not throw.
   */
   void Request() {
      if(bWorkerBusy.exchange(true))
         return;
      bDirty=false;
      Scene const theRequested=theScene;
      int const iGrid=iResolution;
      int const iGeneration=iRevision;
      double const flRequestedPhase=flPhase;
      double const flRequestedIso=flIsoValue;
      tpLastRequest=Clock::now();
      theTasks.run([this,theRequested,iGrid,iGeneration,
         flRequestedPhase,flRequestedIso] {
         try {
            SceneFrame aNext=MakeSceneFrame(iGrid,
               theRequested,flRequestedPhase,flRequestedIso);
            std::lock_guard<std::mutex> aGuard {theMutex};
            if(iRevision==iGeneration)
               optCompleted.emplace(std::move(aNext));
         }
         catch(std::exception const& theError) {
            std::lock_guard<std::mutex> aGuard {theMutex};
            strWorkerFailure=theError.what();
         }
         bWorkerBusy.store(false,std::memory_order_release);
      });
   }

   /**
   \brief Publish one finished snapshot to all three render pipelines.
   \details Called only by VTK's render/event thread; VTK OpenGL mappers
      never run on the oneTBB worker.
   \returns True when a scene frame was published.
   \throw std::runtime_error If the CPU visualization task failed.
   */
   [[nodiscard]] bool Consume() {
      std::optional<SceneFrame> optFrame;
      {
         std::lock_guard<std::mutex> aGuard {theMutex};
         if(!strWorkerFailure.empty())
            throw std::runtime_error {strWorkerFailure};
         optFrame.swap(optCompleted);
      }
      if(!optFrame)
         return false;
      pSurfaceMapper->SetInputData(optFrame->pOuter);
      pWireMapper->SetInputData(optFrame->pInner);
      pFlowMapper->SetInputData(optFrame->pStreamTubes);
      pVolumeMapper->SetInputData(optFrame->aField.pImage);
      pCutter->SetInputData(optFrame->aField.pImage);
      flGenerationMs=optFrame->aField.flGenerationMs;
      flPipelineMs=optFrame->flPipelineMs;
      iTriangles=optFrame->iTriangles;
      iFlowCells=optFrame->iStreamCells;
      if(bInteractiveLogging) std::println(
         "VTK|FRAME|mode={}|scene={}|phase={:.3f}|voxels={}|triangles={}|"
         "stream_cells={}|field_ms={:.3f}|pipeline_ms={:.3f}|outer_ms={:.3f}|inner_ms={:.3f}|vector_ms={:.3f}|trace_ms={:.3f}|tube_ms={:.3f}|merge_ms={:.3f}|tube_partitions={}|trace_partitions={}",
         PipelineName(thePipelineMode),arrSceneSlugs[static_cast<std::size_t>(optFrame->aField.theScene)],optFrame->aField.flPhase,
         static_cast<long long>(iResolution)*iResolution*iResolution,
         iTriangles,iFlowCells,flGenerationMs,flPipelineMs,
         optFrame->flOuterMs,optFrame->flInnerMs,optFrame->flVectorMs,
         optFrame->flTraceMs,optFrame->flTubeMs,optFrame->flMergeMs,optFrame->iTubePartitions,optFrame->iTracePartitions);
      return true;
   }

   /**
   \brief Performs one actual VTK OpenGL2 draw and records host duration.
   \details A rolling 64-completed-render arithmetic mean is displayed.
   \returns Nothing.
   \throw std::exception On a native VTK renderer failure.
   */
   void Render() {
      auto const tpStart=Clock::now();
      pWindow->Render();
      double const flMs=std::chrono::duration<double,std::milli>(
         Clock::now()-tpStart).count();
      std::size_t const uIndex=uRenderCount%arrRenderMs.size();
      if(uRenderCount>=arrRenderMs.size())
         flRenderSum-=arrRenderMs[uIndex];
      arrRenderMs[uIndex]=flMs;
      flRenderSum+=flMs;
      ++uRenderCount;
#if defined(_WIN32)
      if(auto* const pNative=vtkWin32OpenGLRenderWindow::SafeDownCast(
         pWindow.GetPointer())) {
         HWND const hWindow=pNative->GetWindowId();
         if(hWindow && IsWindow(hWindow)) {
            std::string const strTitle=std::format(
               "BuildEngine | VTK 9.7.2 | requested {}:{} | actual {} | Render avg({}) {:.2f} ms",
               aRequestedGraphics.strDriver,aRequestedGraphics.strAdapter,
               aGraphics.strRenderer.empty()?"initializing":aGraphics.strRenderer,
               std::min(uRenderCount,arrRenderMs.size()),
               flRenderSum/static_cast<double>(
                  std::min(uRenderCount,arrRenderMs.size())));
            SetWindowTextA(hWindow,strTitle.c_str());
         }
      }
#endif
   }

   /**
   \brief Toggles native borderless fullscreen without destroying the VTK context.
   \details VTK 9.7.2's vtkWin32OpenGLRenderWindow::SetFullScreen()
      calls WindowRemap(), which finalizes the OpenGL context and HWND.
      Triggering this from a KeyPressEvent can invalidate the active
      interactor mid-callback. Instead we keep the existing HWND and
      OpenGL context, resize it to the nearest monitor's exact pixel
      rectangle, and preserve its normal WINDOWPLACEMENT and styles.
      This method runs on a timer tick, never inside a KeyPressEvent.
   \returns Nothing.
   \throw std::runtime_error When the native window is invalid or a
      Windows style, monitor or placement operation fails.
   */
   void ToggleFullScreen() {
#if defined(_WIN32)
      auto* const pNative=vtkWin32OpenGLRenderWindow::SafeDownCast(
         pWindow.GetPointer());
      HWND const hWindow=pNative?pNative->GetWindowId():nullptr;
      if(!hWindow || !IsWindow(hWindow))
         throw std::runtime_error {
            "VTK native Win32 render window is unavailable"};

      if(!bFullscreen) {
         MONITORINFO aMonitor {sizeof(MONITORINFO)};
         HMONITOR const hMonitor=MonitorFromWindow(
            hWindow,MONITOR_DEFAULTTONEAREST);
         if(!GetMonitorInfoW(hMonitor,&aMonitor))
            throw std::runtime_error {
               std::format("GetMonitorInfoW failed: {}",
                  static_cast<unsigned>(GetLastError()))};
         WINDOWPLACEMENT aPlacement {sizeof(WINDOWPLACEMENT)};
         if(!GetWindowPlacement(hWindow,&aPlacement))
            throw std::runtime_error {
               "Cannot preserve normal VTK window placement"};

         LONG_PTR const iStyle=GetWindowLongPtrW(hWindow,GWL_STYLE);
         LONG_PTR const iExStyle=GetWindowLongPtrW(hWindow,GWL_EXSTYLE);
         LONG_PTR const iPopupStyle=
            (iStyle & ~static_cast<LONG_PTR>(
               WS_OVERLAPPEDWINDOW|WS_MAXIMIZE|WS_MINIMIZE))|
            WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN;
         LONG_PTR const iPopupExStyle=
            iExStyle & ~static_cast<LONG_PTR>(
               WS_EX_WINDOWEDGE|WS_EX_CLIENTEDGE|
               WS_EX_DLGMODALFRAME|WS_EX_STATICEDGE);

         // Do not touch vtkRenderWindow::SetFullScreen: it remaps the
         // HWND and the GL context. Resize the existing HWND instead.
         (void)SetWindowLongPtrW(hWindow,GWL_STYLE,iPopupStyle);
         (void)SetWindowLongPtrW(hWindow,GWL_EXSTYLE,iPopupExStyle);
         RECT const& aRect=aMonitor.rcMonitor;
         bool const bSuccess=SetWindowPos(hWindow,HWND_TOP,
            aRect.left,aRect.top,
            aRect.right-aRect.left,aRect.bottom-aRect.top,
            SWP_FRAMECHANGED|SWP_SHOWWINDOW|SWP_NOOWNERZORDER)!=0;
         if(!bSuccess) {
            (void)SetWindowLongPtrW(hWindow,GWL_STYLE,iStyle);
            (void)SetWindowLongPtrW(hWindow,GWL_EXSTYLE,iExStyle);
            (void)SetWindowPlacement(hWindow,&aPlacement);
            (void)SetWindowPos(hWindow,nullptr,0,0,0,0,
               SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|
               SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
            throw std::runtime_error {
               "Could not resize VTK window to monitor rectangle"};
         }
         iNormalStyle=iStyle;
         iNormalExStyle=iExStyle;
         aNormalPlacement=aPlacement;
         bFullscreen=true;
      }
      else {
         (void)SetWindowLongPtrW(hWindow,GWL_STYLE,iNormalStyle);
         (void)SetWindowLongPtrW(hWindow,GWL_EXSTYLE,iNormalExStyle);
         if(!SetWindowPlacement(hWindow,&aNormalPlacement))
            throw std::runtime_error {
               "Could not restore prior VTK window placement"};
         if(!SetWindowPos(hWindow,nullptr,0,0,0,0,
            SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|
            SWP_NOOWNERZORDER|SWP_FRAMECHANGED))
            throw std::runtime_error {
               "Could not restore prior VTK window frame"};
         bFullscreen=false;
      }

      RECT aClient {};
      (void)GetClientRect(hWindow,&aClient);
      std::println("VTK|WINDOW|mode={}|client={}x{}|render_hwnd=preserved",
         bFullscreen?"fullscreen":"windowed",
         aClient.right-aClient.left,aClient.bottom-aClient.top);
#else
      throw std::runtime_error {
         "Native fullscreen is supported only by the Win32 renderer"};
#endif
      bRedrawRequested=true;
   }

   /**
   \brief Updates status text without reporting synthetic GPU timings.
   \returns Nothing.
   \throw Nothing intentionally.
   */
   void UpdateHud() {
      std::size_t const uSamples=std::min(uRenderCount,
         arrRenderMs.size());
      double const flMean=uSamples?
         flRenderSum/static_cast<double>(uSamples):0.0;
      std::string const strText=std::format(
         "VTK 9.7.2 | {}\n"
         "Requested GL: {} / {}\n"
         "Active OpenGL: {}{}\n"
         "Pipeline {} | SMP {} | {}^3 | triangles {}\n"
         "flow cells {} | CPU {:.1f}+{:.1f} ms\n"
         "Render avg({}) {:.1f} ms\n"
         "1-4 SPACE [ ] {:.2f} slice {:.2f}\n"
         "F flow | V volume | G graphics | F1 | F11 / Esc",
         arrSceneNames[static_cast<std::size_t>(theScene)],
         aRequestedGraphics.strDriver,aRequestedGraphics.strAdapter,
         aGraphics.strRenderer.empty()?"initializing":aGraphics.strRenderer,
         aGraphics.bSoftwareCandidate?" [SOFTWARE]":"",
         PipelineName(thePipelineMode),vtkSMPTools::GetBackend(),iResolution,
         iTriangles,iFlowCells,flGenerationMs,flPipelineMs,
         uSamples,flMean,flIsoValue,flSlicePosition);
      pHud->SetInput(strText.c_str());
   }

   /**
   \brief Process keyboard control changes against native VTK pipelines.
   \param svKey VTK interactor key symbol.
   \returns True if a render update should be made.
   \throw Does not throw.
   */
   [[nodiscard]] bool Key(std::string_view const svKey) {
      if(svKey=="space") {
         bPlaying=!bPlaying;
         return true;
      }
      if(svKey=="1"||svKey=="2"||svKey=="3"||svKey=="4") {
         theScene=static_cast<Scene>(svKey[0]-'1');
         bDirty=true;
         ++iRevision;
         return true;
      }
      if(svKey=="bracketleft"||svKey=="bracketright") {
         flIsoValue=std::clamp(flIsoValue+
            (svKey=="bracketright"?0.025:-0.025),0.36,0.68);
         bDirty=true;
         ++iRevision;
         return true;
      }
      if(svKey=="Up"||svKey=="Down") {
         flSlicePosition=std::clamp(flSlicePosition+
            (svKey=="Up"?0.10:-0.10),-1.3,1.3);
         pSlicePlane->SetOrigin(0.0,0.0,flSlicePosition);
         pCutter->Modified();
         return true;
      }
      if(svKey=="f"||svKey=="F") {
         bShowFlow=!bShowFlow;
         return true;
      }
      if(svKey=="v"||svKey=="V") {
         // Isolate actual GPU volume raycast cost without removing
         // scientific CPU pipelines from the demo.
         bShowVolume=!bShowVolume;
         arrRenderMs.fill(0.0);
         uRenderCount=0;
         flRenderSum=0.0;
         return true;
      }
      if(svKey=="g"||svKey=="G") {
#if defined(VTK_MANAGED_MESA_RUNTIME)
         bGraphicsSelectionPending=true;
#endif
         return true;
      }
      if(svKey=="F11"||svKey=="Escape"||svKey=="Esc") {
         // Escape restores windowed mode first, then exits the showcase.
         if(svKey=="F11" || bFullscreen)
            bFullscreenPending=true;
         else
            bExitPending=true;
         return true;
      }
      if(svKey=="F1") {
#if defined(_WIN32)
         MessageBoxW(nullptr,
            L"VTK SCIENTIFIC THEATER\n\n"
            L"1-4: plasma / magnetic / gyroid / seismic datasets\n"
            L"SPACE: pause or resume animation\n"
            L"Left/right brackets: adjust extracted contour\n"
            L"Up/down: move analytical slice through the volume\n"
            L"F: show or hide streamline tubes\n"
            L"V: show or hide GPU volume raycaster (timing resets)\n"
            L"G: select Mesa backend and graphics adapter (restart)\n"
            L"Mouse: VTK trackball rotation and zoom\n"
            L"F11: fullscreen; Escape: leave fullscreen or exit\n\n"
            L"CPU field generation / VTK filters / full Render() "
            L"are separately measured. Render duration is not "
            L"a GPU timestamp.\n",
            L"BuildEngine VTK 9.7.2",MB_OK|MB_ICONINFORMATION);
#endif
         return true;
      }
      return false;
   }
};

/**
\brief Make a native VTK caption on the same real rendering context.
\param pRenderer Owning VTK renderer.
\param szLabel Scientific panel title.
\param flR Red channel.
\param flG Green channel.
\param flB Blue channel.
\returns VTK actor available for updates.
\throw std::exception On VTK allocation failure.
*/
[[nodiscard]] inline vtkSmartPointer<vtkTextActor> Label(
   vtkRenderer* const pRenderer,char const* const szLabel,
   double const flR,double const flG,double const flB) {
   vtkSmartPointer<vtkTextActor> pLabel=
      vtkSmartPointer<vtkTextActor>::New();
   pLabel->SetInput(szLabel);
   pLabel->SetPosition(18,24);
   pLabel->GetTextProperty()->SetFontSize(20);
   pLabel->GetTextProperty()->SetBold(1);
   pLabel->GetTextProperty()->SetColor(flR,flG,flB);
   pRenderer->AddViewProp(pLabel);
   return pLabel;
}

/**
\brief Prevents VTK default character bindings from competing with theater controls.
\details The key-press observer retains ownership of scene and display shortcuts.
*/
class TheaterInteractorStyle final : public vtkInteractorStyleTrackballCamera {
public:
   static TheaterInteractorStyle* New() { return new TheaterInteractorStyle; }
   vtkTypeMacro(TheaterInteractorStyle,vtkInteractorStyleTrackballCamera);
   void OnChar() override {
      char const cKey=this->Interactor->GetKeyCode();
      if(cKey=='1'||cKey=='2'||cKey=='3'||cKey=='4'||cKey==' '||
         cKey=='['||cKey==']'||cKey=='f'||cKey=='F'||cKey=='v'||cKey=='V'||
         cKey=='g'||cKey=='G'||cKey==27)
         return;
      this->Superclass::OnChar();
      }
   };

/**
\brief Build the native three-view scientific visualization.
\details Surface, GPU volume and a real vtkCutter/vtkStreamTracer
   reconstruction share the same scalar field and camera. Scene
   generation and filter extraction are completed by oneTBB workers.
\param iResolution Voxel grid resolution.
\param strScreenshot Optional PNG destination, otherwise interactive.
 \param strDriver Requested graphics backend.
 \param strAdapter Requested graphics adapter.
\returns Zero when completed or closed normally.
\throw std::exception On VTK or filesystem failure.
*/
[[nodiscard]] inline int VisualizeTheater(int const iResolution,
   std::string const& strScreenshot,std::string const& strDriver,
   std::string const& strAdapter) {
   auto pTheater=std::make_unique<Theater>();
   Theater& aState=*pTheater;
   aState.iResolution=iResolution;
   aState.aRequestedGraphics.strDriver=strDriver;
   aState.aRequestedGraphics.strAdapter=strAdapter;

   // First render has a complete real VTK scene; interactive launch does
   // not open an empty window while the worker is still building a frame.
   SceneFrame aFirst=MakeSceneFrame(iResolution,
      Scene::PlasmaReactor,0.0,0.52);

   vtkNew<vtkRenderer> pSurfaceView;
   vtkNew<vtkRenderer> pVolumeView;
   vtkNew<vtkRenderer> pFlowView;
   pSurfaceView->SetViewport(0.0,0.0,0.333,1.0);
   pVolumeView->SetViewport(0.333,0.0,0.667,1.0);
   pFlowView->SetViewport(0.667,0.0,1.0,1.0);
   for(vtkRenderer* pRenderer:{
      pSurfaceView.GetPointer(),pVolumeView.GetPointer(),
      pFlowView.GetPointer()
   }) {
      pRenderer->SetBackground(0.014,0.025,0.068);
      pRenderer->SetBackground2(0.055,0.010,0.10);
      pRenderer->GradientBackgroundOn();
   }

   vtkNew<vtkPolyDataMapper> pSurfaceMapper;
   pSurfaceMapper->SetInputData(aFirst.pOuter);
   pSurfaceMapper->ScalarVisibilityOff();
   vtkNew<vtkActor> pSurfaceActor;
   pSurfaceActor->SetMapper(pSurfaceMapper);
   pSurfaceActor->GetProperty()->SetColor(0.12,0.80,1.0);
   pSurfaceActor->GetProperty()->SetSpecular(0.85);
   pSurfaceActor->GetProperty()->SetSpecularPower(90);
   pSurfaceActor->GetProperty()->SetAmbient(0.22);
   pSurfaceView->AddActor(pSurfaceActor);

   vtkNew<vtkPolyDataMapper> pWireMapper;
   pWireMapper->SetInputData(aFirst.pInner);
   pWireMapper->ScalarVisibilityOff();
   vtkNew<vtkActor> pWireActor;
   pWireActor->SetMapper(pWireMapper);
   pWireActor->GetProperty()->SetRepresentationToWireframe();
   pWireActor->GetProperty()->SetColor(1.0,0.30,0.80);
   pWireActor->GetProperty()->SetOpacity(0.35);
   pWireActor->GetProperty()->SetLineWidth(1.25);
   pSurfaceView->AddActor(pWireActor);

   vtkNew<vtkColorTransferFunction> pColors;
   pColors->AddRGBPoint(0.0,0.014,0.014,0.06);
   pColors->AddRGBPoint(0.20,0.06,0.08,0.36);
   pColors->AddRGBPoint(0.40,0.19,0.87,0.97);
   pColors->AddRGBPoint(0.60,0.82,0.10,0.80);
   pColors->AddRGBPoint(0.82,1.0,0.65,0.17);
   pColors->AddRGBPoint(1.0,1.0,0.98,0.81);
   vtkNew<vtkPiecewiseFunction> pOpacity;
   pOpacity->AddPoint(0.0,0.0);
   pOpacity->AddPoint(0.18,0.0);
   pOpacity->AddPoint(0.38,0.045);
   pOpacity->AddPoint(0.60,0.18);
   pOpacity->AddPoint(0.85,0.42);
   pOpacity->AddPoint(1.0,0.75);
   vtkNew<vtkVolumeProperty> pVolumeProperty;
   pVolumeProperty->SetColor(pColors);
   pVolumeProperty->SetScalarOpacity(pOpacity);
   pVolumeProperty->SetInterpolationTypeToLinear();
   pVolumeProperty->ShadeOn();
   pVolumeProperty->SetAmbient(0.28);
   pVolumeProperty->SetDiffuse(0.65);
   pVolumeProperty->SetSpecular(0.38);
   vtkNew<vtkGPUVolumeRayCastMapper> pVolumeMapper;
   pVolumeMapper->SetInputData(aFirst.aField.pImage);
   pVolumeMapper->SetAutoAdjustSampleDistances(1);
   vtkNew<vtkVolume> pVolume;
   pVolume->SetMapper(pVolumeMapper);
   pVolume->SetProperty(pVolumeProperty);
   pVolumeView->AddVolume(pVolume);

   vtkNew<vtkPolyDataMapper> pFlowMapper;
   pFlowMapper->SetInputData(aFirst.pStreamTubes);
   pFlowMapper->ScalarVisibilityOff();
   vtkNew<vtkActor> pFlowActor;
   pFlowActor->SetMapper(pFlowMapper);
   pFlowActor->GetProperty()->SetColor(1.0,0.69,0.20);
   pFlowActor->GetProperty()->SetOpacity(0.88);
   pFlowActor->GetProperty()->SetSpecular(0.9);
   pFlowActor->GetProperty()->SetSpecularPower(70);
   pFlowView->AddActor(pFlowActor);

   vtkNew<vtkPlane> pSlice;
   pSlice->SetNormal(0.0,0.0,1.0);
   pSlice->SetOrigin(0.0,0.0,0.0);
   vtkNew<vtkCutter> pCutter;
   pCutter->SetInputData(aFirst.aField.pImage);
   pCutter->SetCutFunction(pSlice);
   vtkNew<vtkPolyDataMapper> pSliceMapper;
   pSliceMapper->SetInputConnection(pCutter->GetOutputPort());
   pSliceMapper->SetLookupTable(pColors);
   pSliceMapper->SetScalarRange(0.0,1.0);
   vtkNew<vtkActor> pSliceActor;
   pSliceActor->SetMapper(pSliceMapper);
   pSliceActor->GetProperty()->SetOpacity(0.72);
   pFlowView->AddActor(pSliceActor);

   vtkNew<vtkOutlineFilter> pBounds;
   pBounds->SetInputData(aFirst.aField.pImage);
   vtkNew<vtkPolyDataMapper> pBoundsMapper;
   pBoundsMapper->SetInputConnection(pBounds->GetOutputPort());
   vtkNew<vtkActor> pBoundsActor;
   pBoundsActor->SetMapper(pBoundsMapper);
   pBoundsActor->GetProperty()->SetColor(0.18,0.38,0.55);
   pBoundsActor->GetProperty()->SetOpacity(0.5);
   pFlowView->AddActor(pBoundsActor);

   vtkNew<vtkCubeAxesActor> pAxes;
   pAxes->SetBounds(-1.5,1.5,-1.5,1.5,-1.5,1.5);
   pAxes->SetFlyModeToOuterEdges();
   pAxes->SetXAxisLabelVisibility(0);
   pAxes->SetYAxisLabelVisibility(0);
   pAxes->SetZAxisLabelVisibility(0);
   pAxes->SetXTitle("X");
   pAxes->SetYTitle("Y");
   pAxes->SetZTitle("Z");
   pSurfaceView->AddActor(pAxes);

   vtkNew<vtkCamera> pCamera;
   pCamera->SetPosition(4.4,3.5,4.2);
   pCamera->SetFocalPoint(0.0,0.0,0.0);
   pCamera->SetViewUp(0.0,0.0,1.0);
   pCamera->SetClippingRange(0.1,20.0);
   pCamera->Zoom(1.17);
   for(vtkRenderer* pRenderer:{
      pSurfaceView.GetPointer(),pVolumeView.GetPointer(),
      pFlowView.GetPointer()
   })
      pRenderer->SetActiveCamera(pCamera);
   pAxes->SetCamera(pCamera);

   aState.pSurfaceTitle=Label(pSurfaceView,
      "01 / FLYING EDGES + TOPOLOGY",0.51,0.94,1.0);
   aState.pVolumeTitle=Label(pVolumeView,
      "02 / GPU VOLUME RAYCAST",0.99,0.56,0.93);
   aState.pFlowTitle=Label(pFlowView,
      "03 / STREAMLINES + DATA SLICE",1.0,0.76,0.39);

   vtkNew<vtkRenderWindow> pWindow;
   pWindow->SetWindowName("BuildEngine | VTK SCIENTIFIC THEATER | 9.7.2");
   pWindow->StereoRenderOff();
   // Initial 1800x980 exceeded some laptop displays. Fit 88% of the
   // primary monitor WORK AREA so the caption and taskbar remain visible.
   int iWindowWidth=1440;
   int iWindowHeight=800;
#if defined(_WIN32)
   MONITORINFO aDesktop {sizeof(MONITORINFO)};
   HMONITOR const hDesktop=MonitorFromPoint(
      POINT {0,0},MONITOR_DEFAULTTOPRIMARY);
   if(GetMonitorInfoW(hDesktop,&aDesktop)) {
      int const iWorkWidth=std::max(320L,
         aDesktop.rcWork.right-aDesktop.rcWork.left);
      int const iWorkHeight=std::max(240L,
         aDesktop.rcWork.bottom-aDesktop.rcWork.top);
      iWindowWidth=std::min(1800,
         static_cast<int>(iWorkWidth*0.88));
      iWindowHeight=std::min(980,
         static_cast<int>(iWorkHeight*0.88));
   }
#endif
   pWindow->SetSize(iWindowWidth,iWindowHeight);
   pWindow->AddRenderer(pSurfaceView);
   pWindow->AddRenderer(pVolumeView);
   pWindow->AddRenderer(pFlowView);

   vtkNew<vtkRenderWindowInteractor> pInteractor;
   vtkNew<TheaterInteractorStyle> pStyle;
   pInteractor->SetRenderWindow(pWindow);
   pInteractor->SetInteractorStyle(pStyle);

   vtkNew<vtkAxesActor> pMarkerAxes;
   vtkNew<vtkOrientationMarkerWidget> pMarker;
   pMarker->SetOrientationMarker(pMarkerAxes);
   pMarker->SetInteractor(pInteractor);
   pMarker->SetViewport(0.01,0.01,0.13,0.18);

   aState.pWindow=pWindow.GetPointer();
   aState.pInteractor=pInteractor.GetPointer();
   aState.pSurfaceMapper=pSurfaceMapper.GetPointer();
   aState.pWireMapper=pWireMapper.GetPointer();
   aState.pFlowMapper=pFlowMapper.GetPointer();
   aState.pVolumeMapper=pVolumeMapper.GetPointer();
   aState.pCutter=pCutter.GetPointer();
   aState.pSlicePlane=pSlice.GetPointer();
   aState.flGenerationMs=aFirst.aField.flGenerationMs;
   aState.flPipelineMs=aFirst.flPipelineMs;
   aState.iTriangles=aFirst.iTriangles;
   aState.iFlowCells=aFirst.iStreamCells;

   vtkNew<vtkTextActor> pHud;
   pHud->GetPositionCoordinate()->
      SetCoordinateSystemToNormalizedViewport();
   pHud->SetPosition(0.03,0.81);
   pHud->GetTextProperty()->SetFontSize(15);
   pHud->GetTextProperty()->SetColor(0.79,0.94,1.0);
   pHud->GetTextProperty()->SetBold(1);
   // Renderer text is a real VTK overlay; no external fake screenshot.
   pSurfaceView->AddViewProp(pHud);
   aState.pHud=pHud.GetPointer();
   aState.bDirty=false;
   aState.UpdateHud();

   pInteractor->Initialize();
   pMarker->SetEnabled(1);
   pMarker->InteractiveOff();
   aState.Render();
   // Report the *actual* renderer once. This is not the OpenGL import
   // library name, and it distinguishes a software implementation.
   aState.aGraphics=InspectGraphics(pWindow);
   aState.UpdateHud();
   aState.Render();

   if(!strScreenshot.empty()) {
      std::filesystem::path const aFile {strScreenshot};
      if(aFile.has_parent_path())
         std::filesystem::create_directories(aFile.parent_path());
      vtkNew<vtkWindowToImageFilter> pCapture;
      pCapture->SetInput(pWindow);
      pCapture->SetInputBufferTypeToRGB();
      pCapture->ReadFrontBufferOff();
      pCapture->Update();
      vtkNew<vtkPNGWriter> pWriter;
      pWriter->SetInputConnection(pCapture->GetOutputPort());
      pWriter->SetFileName(aFile.string().c_str());
      pWriter->Write();
      if(!std::filesystem::is_regular_file(aFile) ||
         std::filesystem::file_size(aFile)<4096)
         throw std::runtime_error {"VTK theater screenshot missing"};
      std::println("VTK|CHECK|screenshot|PASS|{}",
         aFile.string());
      return 0;
   }

#if defined(_WIN32) && defined(VTK_MANAGED_MESA_RUNTIME)
   aState.InstallGraphicsMenu();
#endif
   struct CallbackData final {
      Theater* pTheater {};
      vtkActor* pFlow {};
      vtkVolume* pVolume {};
   };
   CallbackData aCallback {
      &aState,pFlowActor.GetPointer(),pVolume.GetPointer()
   };
   vtkNew<vtkCallbackCommand> pCallback;
   pCallback->SetClientData(&aCallback);
   pCallback->SetCallback([](vtkObject* const pCaller,
      unsigned long const uEvent,void* const pUser,void*) {
      auto& aCallback=*static_cast<CallbackData*>(pUser);
      Theater& aState=*aCallback.pTheater;
      if(uEvent==vtkCommand::KeyPressEvent) {
         auto* const pInteractor=
            vtkRenderWindowInteractor::SafeDownCast(pCaller);
         if(!pInteractor || !pInteractor->GetKeySym())
            return;
         std::string_view const svKey {pInteractor->GetKeySym()};
         if(aState.Key(svKey)) {
            if(bInteractiveLogging) std::println("VTK|INPUT|key={}",svKey);
            aCallback.pFlow->SetVisibility(aState.bShowFlow);
            aCallback.pVolume->SetVisibility(aState.bShowVolume);
            // Never invoke native rendering inside KeyPressEvent. The
            // VTK UI thread may be delivering Windows resize messages
            // and F11 must remain recoverable even during slow draws.
            aState.bRedrawRequested=true;
         }
         return;
      }
      if(uEvent!=vtkCommand::TimerEvent || aState.bTimerActive)
         return;
      struct TimerGuard final {
         bool& bActive;
         explicit TimerGuard(bool& bValue):bActive(bValue) { bActive=true; }
         ~TimerGuard() { bActive=false; }
         } aTimerGuard {aState.bTimerActive};
      try {
         if(aState.bExitPending) {
            aState.pInteractor->TerminateApp();
            return;
            }
         // Apply window style changes outside the key callback and
         // before a new VTK render or a new heavy CPU frame is posted.
         if(aState.bGraphicsSelectionPending) {
            aState.bGraphicsSelectionPending=false;
#if defined(VTK_MANAGED_MESA_RUNTIME)
            GraphicsSelection const aSelected=aState.optGraphicsMenu?
               *aState.optGraphicsMenu:GraphicsSelectionDialog::Show(aState.aRequestedGraphics);
            aState.optGraphicsMenu.reset();
            if(aSelected.bAccepted &&
               (aSelected.strDriver!=aState.aRequestedGraphics.strDriver ||
                aSelected.strAdapter!=aState.aRequestedGraphics.strAdapter)) {
               RestartWithGraphics(aSelected,
                  strParallelBackend,aState.iResolution,bInteractiveLogging,PipelineName(thePipelineMode));
               aState.pInteractor->TerminateApp();
               return;
            }
#endif
         }
         if(aState.bFullscreenPending) {
            aState.bFullscreenPending=false;
            aState.ToggleFullScreen();
         }
         if(aState.optPipelineMode && !aState.bWorkerBusy.load(std::memory_order_acquire)) {
            aState.theTasks.wait();
            { std::lock_guard<std::mutex> aGuard {aState.theMutex}; aState.optCompleted.reset(); }
            ConfigurePipeline(*aState.optPipelineMode);
#if defined(_WIN32)
            if(aState.hPipelineMenu) CheckMenuRadioItem(aState.hPipelineMenu,47101,47103,
               47101+static_cast<UINT>(thePipelineMode),MF_BYCOMMAND);
#endif
            aState.optPipelineMode.reset();
            ++aState.iRevision;
            aState.bDirty=true;
            aState.bRedrawRequested=true;
            }
         bool const bUpdated=aState.Consume();
         auto const tpNow=Theater::Clock::now();
         bool const bDue=std::chrono::duration<double>(
            tpNow-aState.tpLastRequest).count()>0.033;
         if(aState.bPlaying&&bDue&&
            !aState.bWorkerBusy.load(std::memory_order_acquire)) {
            aState.flPhase+=0.24;
            aState.bDirty=true;
            ++aState.iRevision;
         }
         if(aState.bDirty&&
            !aState.bWorkerBusy.load(std::memory_order_acquire))
            aState.Request();
         if(bUpdated || aState.bRedrawRequested) {
            aState.bRedrawRequested=false;
            aState.UpdateHud();
            aState.Render();
         }
      }
      catch(std::exception const& theError) {
         if(bInteractiveLogging) std::println(stderr,
            "VTK|RESULT|FAIL|asynchronous scene: {}",theError.what());
#if defined(_WIN32)
         else MessageBoxA(nullptr,theError.what(),"VTK Scientific Theater",MB_OK|MB_ICONERROR);
#endif
         aState.pInteractor->TerminateApp();
      }
   });
   pInteractor->AddObserver(vtkCommand::KeyPressEvent,pCallback,1.0f);
   pInteractor->AddObserver(vtkCommand::TimerEvent,pCallback);
   int const iTimer=pInteractor->CreateRepeatingTimer(16);
   if(iTimer<=0)
      throw std::runtime_error {"Cannot create VTK interaction timer"};
   if(bInteractiveLogging) std::println("VTK|READY|theater|scenes=4|panels=3|"
      "backend={}|threads_estimated={}|grid={}^3|streamlines=native",
      vtkSMPTools::GetBackend(),vtkSMPTools::GetEstimatedNumberOfThreads(),iResolution);
   pInteractor->Start();
   return 0;
}

} // namespace vtkstudio
