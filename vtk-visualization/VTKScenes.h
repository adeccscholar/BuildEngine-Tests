// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#pragma once

#include <vtkFlyingEdges3D.h>
#include <vtkImageData.h>
#include <vtkNew.h>
#include <vtkSMPTools.h>
#include <vtkSmartPointer.h>
#include <vtkType.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <numbers>
#include <print>
#include <stdexcept>
#include <string_view>

namespace vtkstudio {

/**
\brief Distinct analytical scalar fields for the interactive theater.
\details These are project-authored mathematical synthetic datasets,
   not measured medical images, geophysics or simulated experimental data.
*/
enum class Scene:int {
   PlasmaReactor,
   MagneticStorm,
   QuantumGyroid,
   SeismicRift
};

inline constexpr std::array<std::string_view,4> arrSceneNames {
   "PLASMA REACTOR",
   "MAGNETIC STORM",
   "QUANTUM GYROID",
   "SEISMIC RIFT"
};

inline constexpr std::array<std::string_view,4> arrSceneSlugs {
   "reactor","storm","gyroid","rift"
};

/**
\brief Carries a newly computed, detached VTK volume plus genuine CPU timing.
\details Render-side VTK/OpenGL objects must never be created on the worker.
*/
struct FieldSnapshot final {
   vtkSmartPointer<vtkImageData> pImage;
   Scene theScene {Scene::PlasmaReactor};
   double flPhase {};
   double flGenerationMs {};
};

/**
\brief Evaluates one explicitly synthetic 3D scalar function.
\details Each mode combines independently meaningful analytic functions;
   the values are clamped to the common 0..1 transfer-function domain.
\param theScene Selected mathematical visualization.
\param flX First Cartesian coordinate.
\param flY Second Cartesian coordinate.
\param flZ Third Cartesian coordinate.
\param flPhase Animated phase parameter, in radians.
\returns Bounded scalar intensity for surface and volume consumers.
\throw Does not throw.
*/
[[nodiscard]] inline float Evaluate(Scene const theScene,
   double const flX,double const flY,double const flZ,
   double const flPhase) noexcept {
   double const flR=std::hypot(flX,flY);
   double const flR3=std::hypot(flR,flZ);
   double const flAngle=std::atan2(flY,flX);
   double flField {};
   switch(theScene) {
      case Scene::PlasmaReactor: {
         double const flRingRadius=0.78+
            0.095*std::sin(7.0*flAngle+flPhase);
         double const flHeight=flZ-
            0.19*std::sin(3.0*flAngle-0.7*flPhase);
         double const flRing=std::hypot(flR-flRingRadius,flHeight);
         double const flCore=std::exp(-8.0*flR3*flR3);
         double const flPulses=0.07*std::sin(
            11.0*flAngle+5.0*flZ+flPhase);
         flField=0.83*std::exp(-19.0*flRing*flRing)+
            0.46*flCore+flPulses*std::exp(-1.8*flR3*flR3);
         break;
      }
      case Scene::MagneticStorm: {
         double const flTwist=5.0*flZ+flPhase;
         double const flRadius=0.53+
            0.13*std::cos(2.5*flZ-0.5*flPhase);
         double const flA=std::hypot(
            flX-flRadius*std::cos(flTwist),
            flY-flRadius*std::sin(flTwist));
         double const flB=std::hypot(
            flX+flRadius*std::cos(flTwist),
            flY+flRadius*std::sin(flTwist));
         flField=0.94*std::exp(-26.0*flA*flA)+
            0.92*std::exp(-26.0*flB*flB)+
            0.22*std::exp(-8.0*flR*flR)+
            0.08*std::sin(8.0*flZ+2.0*flAngle);
         break;
      }
      case Scene::QuantumGyroid: {
         double const flK=5.6;
         double const flG=
            std::sin(flK*flX+flPhase)*std::cos(flK*flY)+
            std::sin(flK*flY)*std::cos(flK*flZ+flPhase)+
            std::sin(flK*flZ)*std::cos(flK*flX);
         double const flEnvelope=0.5+
            0.5*std::exp(-0.38*flR3*flR3);
         flField=0.5+0.29*flG*flEnvelope;
         break;
      }
      case Scene::SeismicRift: {
         double const flFault=0.26*std::tanh(
            15.0*(flX+0.08*std::sin(flPhase)));
         double const flFold=0.18*std::sin(
            3.4*flX+flPhase)*std::cos(3.8*flY);
         double const flLayer=flZ-flFault-flFold;
         double const flStrata=std::sin(8.5*flLayer);
         double const flRidge=std::exp(
            -22.0*std::pow(flX+0.08*std::sin(flPhase),2.0))*
            std::exp(-0.33*flY*flY);
         flField=0.49+0.35*flStrata+
            0.15*flRidge*std::cos(6.0*flY+flPhase);
         break;
      }
   }
   return static_cast<float>(std::clamp(flField,0.0,1.0));
}

/**
\brief Builds a complete volume off the rendering thread.
\details vtkSMPTools maps independent voxel ranges to the configured
   Sequential, oneTBB or OpenMP backend. No OpenGL object is touched.
\param iResolution Points per spatial axis, at least 33.
\param theScene Synthetic dataset equation.
\param flPhase Time-dependent field phase.
\returns Detached image with measured CPU generation duration.
\throw std::invalid_argument On invalid resolution.
\throw std::runtime_error If VTK cannot allocate voxels.
*/
[[nodiscard]] inline FieldSnapshot MakeField(int const iResolution,
   Scene const theScene,double const flPhase) {
   if(iResolution<33||iResolution>321)
      throw std::invalid_argument {"VTK studio grid must be 33..321"};
   auto const tpStart=std::chrono::steady_clock::now();
   vtkNew<vtkImageData> pImage;
   pImage->SetDimensions(iResolution,iResolution,iResolution);
   double const flStep=3.0/static_cast<double>(iResolution-1);
   pImage->SetSpacing(flStep,flStep,flStep);
   pImage->SetOrigin(-1.5,-1.5,-1.5);
   pImage->AllocateScalars(VTK_FLOAT,1);
   float* const pCells=static_cast<float*>(pImage->GetScalarPointer());
   if(!pCells)
      throw std::runtime_error {"VTK volume allocation failed"};
   vtkIdType const iLength=static_cast<vtkIdType>(iResolution)*
      iResolution*iResolution;
   vtkSMPTools::For(0,iLength,
      [=](vtkIdType const iBegin,vtkIdType const iEnd) {
         for(vtkIdType i=iBegin;i<iEnd;++i) {
            vtkIdType const iX=i%iResolution;
            vtkIdType const iY=(i/iResolution)%iResolution;
            vtkIdType const iZ=i/
               (static_cast<vtkIdType>(iResolution)*iResolution);
            pCells[i]=Evaluate(theScene,
               -1.5+static_cast<double>(iX)*flStep,
               -1.5+static_cast<double>(iY)*flStep,
               -1.5+static_cast<double>(iZ)*flStep,flPhase);
         }
      });
   return {
      pImage.GetPointer(),theScene,flPhase,
      std::chrono::duration<double,std::milli>(
         std::chrono::steady_clock::now()-tpStart).count()
   };
}

/**
\brief Headless regression of all four representative VTK scalar fields.
\details Confirms their dynamic range and that FlyingEdges3D extracts
   real triangles from each dataset; no desktop context or GPU is needed.
\param iResolution Test grid resolution.
\returns True only if every analytical scene produces valid geometry.
\throw Does not throw: failures are logged as explicit VTK records.
*/
[[nodiscard]] inline bool VerifyScenes(int const iResolution) {
   bool bValid=true;
   for(Scene const theScene:{
      Scene::PlasmaReactor,Scene::MagneticStorm,
      Scene::QuantumGyroid,Scene::SeismicRift
   }) {
      try {
         FieldSnapshot const aSnapshot=MakeField(iResolution,theScene,0.5);
         double arrRange[2] {};
         aSnapshot.pImage->GetScalarRange(arrRange);
         vtkNew<vtkFlyingEdges3D> pSurface;
         pSurface->SetInputData(aSnapshot.pImage);
         pSurface->SetValue(0,0.52);
         pSurface->Update();
         vtkIdType const iTriangles=
            pSurface->GetOutput()->GetNumberOfPolys();
         bool const bPassed=std::isfinite(arrRange[0])&&
            std::isfinite(arrRange[1])&&
            arrRange[0]>=0.0&&arrRange[1]<=1.0&&
            arrRange[0]<0.42&&arrRange[1]>0.62&&iTriangles>100;
         std::println(
            "VTK|SCENE|{}|{}|range={:.4f}..{:.4f}|triangles={}|"
            "field_ms={:.3f}",
            arrSceneSlugs[static_cast<std::size_t>(theScene)],
            bPassed?"PASS":"FAIL",arrRange[0],arrRange[1],
            iTriangles,aSnapshot.flGenerationMs);
         bValid=bValid&&bPassed;
      }
      catch(std::exception const& theError) {
         std::println(stderr,"VTK|SCENE|{}|FAIL|{}",
            arrSceneSlugs[static_cast<std::size_t>(theScene)],
            theError.what());
         bValid=false;
      }
   }
   std::println("VTK|RESULT|{}|four mathematical VTK fields",
      bValid?"PASS":"FAIL");
   return bValid;
}

} // namespace vtkstudio
