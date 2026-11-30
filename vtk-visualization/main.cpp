// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#include <vtkActor.h>
#include <vtkCallbackCommand.h>
#include <vtkCommand.h>
#include <vtkCamera.h>
#include <vtkColorTransferFunction.h>
#include <vtkFeatureEdges.h>
#include <vtkFlyingEdges3D.h>
#include <vtkGPUVolumeRayCastMapper.h>
#include <vtkImageData.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkMassProperties.h>
#include <vtkNew.h>
#include <vtkPNGWriter.h>
#include <vtkPiecewiseFunction.h>
#include <vtkPolyData.h>
#include <vtkPolyDataConnectivityFilter.h>
#include <vtkPolyDataMapper.h>
#include <vtkPolyDataNormals.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkSMPTools.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkVersion.h>
#include <vtkVolume.h>
#include <vtkVolumeProperty.h>
#include <vtkWindowToImageFilter.h>
#include <vtkNew.h>
#include <vtkType.h>
#include "VTKScenes.h"
#include "VTKTheater.h"
#include "VTKGraphicsSelection.h"

#if defined(_WIN32)
#include <windows.h>
#endif
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <numbers>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
   struct Options {
      int iResolution { 129 };
      int iIterations { 4 };
      std::string strBackend { "TBB" };
      std::string strScreenshot;
      std::string strGraphicsDriver {"d3d12"};
      std::string strGraphicsAdapter {"auto"};
      bool bGraphicsDriverSelected {};
      bool bGraphicsAdapterSelected {};
      bool bVerify { false };
      bool bVerifyScenes { false };
      bool bDiagnoseGL { false };
      bool bStress { false };
      bool bQuiet {};
      vtkstudio::PipelineMode theMode {vtkstudio::PipelineMode::Optimized};
   };

   /**
    \brief Parse deterministic test and visualization switches.
    \details No implicit file access or GPU context is requested by numerical modes.
    \param argc Number of arguments.
    \param argv Argument values.
    \returns Parsed options.
    \throw std::invalid_argument On an invalid switch or range.
    */
   Options ParseOptions(int const argc, char const* const* const argv) {
      Options theOptions;
      for(int i = 1; i < argc; ++i) {
         std::string_view const svArg { argv[i] };
         if(svArg == "--pipeline") {
            if(++i>=argc) throw std::invalid_argument("Missing pipeline strategy");
            std::string_view const svMode {argv[i]};
            if(svMode=="sequential") theOptions.theMode=vtkstudio::PipelineMode::Sequential;
            else if(svMode=="procedures") theOptions.theMode=vtkstudio::PipelineMode::Procedures;
            else if(svMode=="optimized") theOptions.theMode=vtkstudio::PipelineMode::Optimized;
            else throw std::invalid_argument("Pipeline must be sequential, procedures or optimized");
            }
         else if(svArg == "--quiet") theOptions.bQuiet=true;
         else if(svArg == "--verify") theOptions.bVerify = true;
         else if(svArg=="--verify-scenes") theOptions.bVerifyScenes=true;
         else if(svArg=="--diagnose-gl") theOptions.bDiagnoseGL=true;
         else if(svArg == "--stress") theOptions.bStress = true;
         else if(svArg == "--resolution" || svArg == "--iterations" ||
                 svArg == "--backend" || svArg == "--screenshot" ||
                 svArg == "--gl-driver" || svArg == "--gl-adapter") {
            if(i + 1 >= argc) throw std::invalid_argument("Missing value for option");
            std::string const strValue { argv[++i] };
            if(svArg == "--resolution") theOptions.iResolution = std::stoi(strValue);
            else if(svArg == "--iterations") theOptions.iIterations = std::stoi(strValue);
            else if(svArg == "--backend") theOptions.strBackend = strValue;
            else if(svArg == "--gl-driver") {
               theOptions.strGraphicsDriver = strValue;
               theOptions.bGraphicsDriverSelected = true;
            }
            else if(svArg == "--gl-adapter") {
               theOptions.strGraphicsAdapter = strValue;
               theOptions.bGraphicsAdapterSelected = true;
            }
            else theOptions.strScreenshot = strValue;
         }
         else throw std::invalid_argument(std::format("Unknown option: {}", svArg));
      }
      if(theOptions.iResolution < 33 || theOptions.iResolution > 321 ||
         theOptions.iIterations < 1 || theOptions.iIterations > 100)
         throw std::invalid_argument("Resolution must be 33..321, iterations 1..100");
      if(theOptions.strBackend != "TBB" && theOptions.strBackend != "OpenMP" &&
         theOptions.strBackend != "Sequential")
         throw std::invalid_argument("Backend must be TBB, OpenMP or Sequential");
      if(theOptions.strGraphicsDriver!="softpipe" &&
         theOptions.strGraphicsDriver!="d3d12" &&
         theOptions.strGraphicsDriver!="zink")
         throw std::invalid_argument("GL driver must be softpipe, d3d12 or zink");
      if(theOptions.strGraphicsAdapter!="auto" &&
         theOptions.strGraphicsAdapter!="intel" &&
         theOptions.strGraphicsAdapter!="nvidia")
         throw std::invalid_argument("GL adapter must be auto, intel or nvidia");
      if(theOptions.strGraphicsDriver=="zink" &&
         theOptions.strGraphicsAdapter!="auto")
         throw std::invalid_argument(
            "Zink Vulkan device selection is not yet wired to a named GPU");
      return theOptions;
   }

   /**
    \brief Configures the managed Gallium driver before VTK creates a WGL context.
    \details CPU/SMP backend selection remains separate from this GL provider.
    \param theOptions User-selected GL backend and device preference.
    \returns Nothing.
    \throw std::runtime_error If the Windows environment is not writable.
    */
   void SelectGraphicsProvider(Options const& theOptions) {
#if defined(VTK_MANAGED_MESA_RUNTIME)
      wchar_t const* const wszDriver=theOptions.strGraphicsDriver=="softpipe"?
         L"softpipe":theOptions.strGraphicsDriver=="zink"?L"zink":L"d3d12";
      wchar_t const* const wszAdapter=theOptions.strGraphicsAdapter=="intel"?
         L"Intel":theOptions.strGraphicsAdapter=="nvidia"?L"NVIDIA":nullptr;
      if(!SetEnvironmentVariableW(L"GALLIUM_DRIVER",wszDriver))
         throw std::runtime_error("Cannot select managed Mesa Gallium driver");
      if(!SetEnvironmentVariableW(L"MESA_D3D12_DEFAULT_ADAPTER_NAME",
         theOptions.strGraphicsDriver=="d3d12"?wszAdapter:nullptr) &&
         GetLastError()!=ERROR_ENVVAR_NOT_FOUND)
         throw std::runtime_error("Cannot select managed Mesa DXGI adapter");
#else
      if(theOptions.bGraphicsDriverSelected || theOptions.bGraphicsAdapterSelected)
         throw std::invalid_argument(
            "--gl-driver and --gl-adapter require VTK_ENABLE_MANAGED_MESA=ON");
#endif
   }

   /**
    \brief Generate an analytic sphere field or a smoothly distorted volume.
    \details Scalar storage is written once per voxel by vtkSMPTools; the
             subsequent VTK pipeline owns its data through vtkImageData.
    \param iN Number of points on each axis.
    \param bArtistic Enable smooth deformation for interactive visualization.
    \returns Owned VTK image with floating point scalars.
    \throw std::runtime_error When voxel allocation fails.
    */
   vtkSmartPointer<vtkImageData> MakeField(int const iN, bool const bArtistic) {
      vtkNew<vtkImageData> theImage;
      theImage->SetDimensions(iN, iN, iN);
      double const flSpacing = 2.8 / (iN - 1);
      theImage->SetOrigin(-1.4, -1.4, -1.4);
      theImage->SetSpacing(flSpacing, flSpacing, flSpacing);
      theImage->AllocateScalars(VTK_DOUBLE, 1);
      auto* const pValues = static_cast<double*>(theImage->GetScalarPointer());
      if(!pValues) throw std::runtime_error("VTK scalar allocation failed");
      vtkIdType const iTotal = static_cast<vtkIdType>(iN) * iN * iN;
      vtkSMPTools::For(0, iTotal, [&](vtkIdType const iBegin, vtkIdType const iEnd) {
         for(vtkIdType i = iBegin; i < iEnd; ++i) {
            vtkIdType const iX = i % iN;
            vtkIdType const iY = (i / iN) % iN;
            vtkIdType const iZ = i / (static_cast<vtkIdType>(iN) * iN);
            double const flX = -1.4 + iX * flSpacing;
            double const flY = -1.4 + iY * flSpacing;
            double const flZ = -1.4 + iZ * flSpacing;
            double const flWave = bArtistic
               ? 0.11 * std::sin(6.0 * flX) * std::cos(5.0 * flY) * std::sin(4.0 * flZ)
                  + 0.06 * std::cos(8.0 * flX + 4.0 * flZ)
               : 0.0;
            pValues[i] = flX * flX + flY * flY + flZ * flZ + flWave;
         }
      });
      return theImage.GetPointer();
   }

   struct Statistics {
      vtkIdType iPoints {};
      vtkIdType iTriangles {};
      vtkIdType iBoundaryEdges {};
      int iRegions {};
      double flVolume {};
      double flArea {};
      double flElapsedMs {};
   };

   /**
    \brief Build an iso-surface and validate its topology and mass.
    \details All geometric checks run without opening a graphics context.
    \param theImage Immutable input scalar field.
    \returns Surface metrics for diagnostics and analytical comparison.
    \throw std::runtime_error On empty generated geometry.
    */
   Statistics Measure(vtkImageData* const pImage) {
      auto const tpStart = std::chrono::steady_clock::now();
      vtkNew<vtkFlyingEdges3D> theSurface;
      theSurface->SetInputData(pImage);
      theSurface->SetValue(0, 0.64);
      theSurface->Update();
      vtkPolyData* const pSurface = theSurface->GetOutput();
      if(!pSurface || pSurface->GetNumberOfPolys() == 0)
         throw std::runtime_error("FlyingEdges3D generated an empty surface");
      vtkNew<vtkMassProperties> theMass;
      theMass->SetInputConnection(theSurface->GetOutputPort());
      theMass->Update();
      vtkNew<vtkFeatureEdges> theEdges;
      theEdges->SetInputConnection(theSurface->GetOutputPort());
      theEdges->BoundaryEdgesOn();
      theEdges->NonManifoldEdgesOn();
      theEdges->FeatureEdgesOff();
      theEdges->ManifoldEdgesOff();
      theEdges->Update();
      vtkNew<vtkPolyDataConnectivityFilter> theRegions;
      theRegions->SetInputConnection(theSurface->GetOutputPort());
      theRegions->SetExtractionModeToAllRegions();
      theRegions->Update();
      return {
         .iPoints = pSurface->GetNumberOfPoints(),
         .iTriangles = pSurface->GetNumberOfPolys(),
         .iBoundaryEdges = theEdges->GetOutput()->GetNumberOfCells(),
         .iRegions = theRegions->GetNumberOfExtractedRegions(),
         .flVolume = theMass->GetVolume(),
         .flArea = theMass->GetSurfaceArea(),
         .flElapsedMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - tpStart).count()
      };
   }

   /**
    \brief Print one deterministic benchmark record.
    \details CSV-like records can be compared across Release and Debug runs.
    \param theStatistics Computed metrics.
    \param strBackend Selected VTK parallel backend.
    \param iN Cubic grid resolution.
    \param iIteration Measurement iteration number.
    \returns Nothing.
    \throw None.
    */
   void PrintMetrics(Statistics const& theStatistics, std::string const& strBackend,
                     int const iN, int const iIteration) {
      std::println("VTK|METRIC|backend={}|n={}|run={}|points={}|triangles={}|boundary={}|regions={}|volume={:.7f}|area={:.7f}|ms={:.3f}",
         strBackend, iN, iIteration,
         theStatistics.iPoints, theStatistics.iTriangles,
         theStatistics.iBoundaryEdges, theStatistics.iRegions,
         theStatistics.flVolume, theStatistics.flArea, theStatistics.flElapsedMs);
   }

   /**
    \brief Validate analytical sphere metrics within sampling tolerances.
    \details Uses the exact sphere radius 0.8 from the iso-value 0.64.
    \param theStatistics Generated mesh metrics.
    \returns True if geometry, topology and numerical accuracy pass.
    \throw None.
    */
   bool VerifySphere(Statistics const& theStatistics) {
      double constexpr flRadius = 0.8;
      double const flExpectedVolume = 4.0 / 3.0 * std::numbers::pi * std::pow(flRadius, 3);
      double const flExpectedArea = 4.0 * std::numbers::pi * flRadius * flRadius;
      double const flVolumeError = std::abs(theStatistics.flVolume - flExpectedVolume) / flExpectedVolume;
      double const flAreaError = std::abs(theStatistics.flArea - flExpectedArea) / flExpectedArea;
      bool const bTopology = theStatistics.iBoundaryEdges == 0 && theStatistics.iRegions == 1;
      bool const bNumerical = flVolumeError < 0.035 && flAreaError < 0.035;
      bool const bValid = bTopology && bNumerical && theStatistics.iTriangles > 500;
      std::println("VTK|CHECK|topology|{}|regions={} boundary_edges={}",
         bTopology ? "PASS" : "FAIL", theStatistics.iRegions, theStatistics.iBoundaryEdges);
      std::println("VTK|CHECK|geometry|{}|volume_error={:.5f} area_error={:.5f}",
         bNumerical ? "PASS" : "FAIL", flVolumeError, flAreaError);
      return bValid;
   }

   /**
   \brief Launch the native three-view scientific theater.
   \details Four synthetic VTK scenes, real volume, streamlines, slice,
      and oneTBB CPU precomputation.
   \param theOptions Parsed visualization settings.
   \returns Result of native VTK application.
   \throw std::exception On a VTK pipeline failure.
   */
   int Visualize(Options const& theOptions) {
#if defined(VTK_MANAGED_MESA_RUNTIME)
      return vtkstudio::VisualizeTheater(
         theOptions.iResolution,theOptions.strScreenshot,
         theOptions.strGraphicsDriver,theOptions.strGraphicsAdapter);
#else
      return vtkstudio::VisualizeTheater(
         theOptions.iResolution,theOptions.strScreenshot,
         "windows-system-opengl","os-default");
#endif
   }

}

int main(int const argc, char const* const* const argv) {
   try {
      Options theOptions = ParseOptions(argc, argv);
      vtkstudio::bInteractiveLogging=!theOptions.bQuiet || theOptions.bVerify ||
         theOptions.bVerifyScenes || theOptions.bStress || theOptions.bDiagnoseGL ||
         !theOptions.strScreenshot.empty();
      if(!vtkstudio::bInteractiveLogging) {
#if defined(_WIN32)
         FreeConsole();
#endif
         vtkObject::GlobalWarningDisplayOff();
         }
#if defined(VTK_MANAGED_MESA_RUNTIME)
      // The first interactive launch exposes native backend and adapter
      // selectors before Mesa/WGL loads an OpenGL implementation.
      if(!theOptions.bGraphicsDriverSelected &&
         !theOptions.bGraphicsAdapterSelected &&
         vtkstudio::bInteractiveLogging &&
         !theOptions.bDiagnoseGL && !theOptions.bVerifyScenes &&
         !theOptions.bVerify && !theOptions.bStress &&
         theOptions.strScreenshot.empty()) {
         vtkstudio::GraphicsSelection const aRequested {
            theOptions.strGraphicsDriver,theOptions.strGraphicsAdapter};
         vtkstudio::GraphicsSelection const aSelected=
            vtkstudio::GraphicsSelectionDialog::Show(aRequested);
         if(!aSelected.bAccepted) {
            if(vtkstudio::bInteractiveLogging) std::println("VTK|RESULT|CANCELLED|graphics selection");
            return 0;
         }
         theOptions.strGraphicsDriver=aSelected.strDriver;
         theOptions.strGraphicsAdapter=aSelected.strAdapter;
         theOptions.bGraphicsDriverSelected=true;
         theOptions.bGraphicsAdapterSelected=true;
      }
#endif
      SelectGraphicsProvider(theOptions);
#if defined(VTK_MANAGED_MESA_RUNTIME)
      if(vtkstudio::bInteractiveLogging) std::println("VTK|GRAPHICS|requested_backend={}|requested_adapter={}",
         theOptions.strGraphicsDriver,theOptions.strGraphicsAdapter);
#else
      std::println("VTK|GRAPHICS|requested_backend=windows-system-opengl|requested_adapter=os-default");
#endif
      vtkstudio::strParallelBackend=theOptions.strBackend=="Sequential"?"TBB":theOptions.strBackend;
      if(theOptions.strBackend=="Sequential") theOptions.theMode=vtkstudio::PipelineMode::Sequential;
      if(!vtkSMPTools::SetBackend(theOptions.strBackend.c_str())) {
         std::println(stderr, "VTK|RESULT|FAIL|SMP backend {} unavailable", theOptions.strBackend);
         return 2;
      }
      vtkstudio::ConfigurePipeline(theOptions.theMode);
      if(vtkstudio::bInteractiveLogging) std::println("VTK|INFO|version={}|backend={}|resolution={}", vtkVersion::GetVTKVersion(),
         vtkSMPTools::GetBackend(), theOptions.iResolution);
      if(theOptions.bDiagnoseGL)
         return vtkstudio::DiagnoseOpenGL();
      if(theOptions.bVerifyScenes)
         return vtkstudio::VerifyScenes(theOptions.iResolution)?0:1;
      if(theOptions.bVerify || theOptions.bStress) {
         bool bValid = true;
         for(int i = 0; i < (theOptions.bStress ? theOptions.iIterations : 1); ++i) {
            auto const theImage = MakeField(theOptions.iResolution, false);
            Statistics const theStatistics = Measure(theImage);
            PrintMetrics(theStatistics, theOptions.strBackend, theOptions.iResolution, i + 1);
            bValid = VerifySphere(theStatistics) && bValid;
         }
         std::println("VTK|RESULT|{}|analytic sphere / SMP geometry", bValid ? "PASS" : "FAIL");
         return bValid ? 0 : 1;
      }
      return Visualize(theOptions);
   }
   catch(std::exception const& theError) {
      if(vtkstudio::bInteractiveLogging)
         std::println(stderr, "VTK|RESULT|FAIL|{}", theError.what());
#if defined(_WIN32)
      else MessageBoxA(nullptr,theError.what(),"VTK Scientific Theater",MB_OK|MB_ICONERROR);
#endif
      return 2;
   }
}
