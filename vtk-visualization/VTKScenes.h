// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#pragma once

#include <vtkFlyingEdges3D.h>
#include <vtkImageData.h>
#include <vtkFloatArray.h>
#include <vtkPointData.h>
#include <vtkPointSource.h>
#include <vtkPolyData.h>
#include <tbb/parallel_invoke.h>
#include <tbb/parallel_for.h>
#include <vtkAppendPolyData.h>
#include <vtkCellArray.h>
#include <vtkPoints.h>
#include <vector>
#include <cstring>
#include <exception>
#include <string>
#include <vtkStreamTracer.h>
#include <vtkTubeFilter.h>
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
\brief CPU execution strategy for the scientific pipeline.
\details Sequential is the reference, procedures overlaps independent filters,
   optimized additionally partitions the native tube filter by complete lines.
*/
enum class PipelineMode { Sequential, Procedures, Optimized };
inline PipelineMode thePipelineMode=PipelineMode::Optimized;
inline std::string strParallelBackend="TBB";
[[nodiscard]] inline std::string_view PipelineName(PipelineMode theMode) noexcept {
   switch(theMode) {
      case PipelineMode::Sequential: return "sequential";
      case PipelineMode::Procedures: return "procedures";
      default: return "optimized";
      }
   }
inline void ConfigurePipeline(PipelineMode theMode) {
   char const* szBackend=theMode==PipelineMode::Optimized?strParallelBackend.c_str():"Sequential";
   if(!vtkSMPTools::SetBackend(szBackend))
      throw std::runtime_error {"Requested VTK SMP backend unavailable"};
   thePipelineMode=theMode;
   }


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
\brief An asynchronously computed immutable VTK visualization frame.
\details Geometry extraction, vector-field integration and scalar generation
   happen on the oneTBB worker without a graphics context.
*/
struct SceneFrame final {
   FieldSnapshot aField;
   vtkSmartPointer<vtkPolyData> pOuter;
   vtkSmartPointer<vtkPolyData> pInner;
   vtkSmartPointer<vtkPolyData> pStreamTubes;
   vtkIdType iTriangles {};
   vtkIdType iStreamCells {};
   double flPipelineMs {};
   double flOuterMs {};
   double flInnerMs {};
   double flVectorMs {};
   double flTraceMs {};
   double flTubeMs {};
   double flMergeMs {};
   int iTubePartitions {1};
   int iTracePartitions {1};
   double flIsoValue {};
};

/**
\brief Computes vortex vector data and VTK Runge-Kutta streamlines.
\details Uses vtkStreamTracer from VTK FiltersFlowPaths with a true vector
   dataset and vtkTubeFilter, not synthetic decorative trajectory lines.
\param pImage Image to receive per-voxel vector attributes.
\param iN Grid resolution.
\param flPhase Analytical field phase.
\returns Detached streamline tube geometry.
\throw std::exception On upstream VTK filter failure.
*/
[[nodiscard]] inline vtkSmartPointer<vtkPolyData> MakeStreamTubes(
   vtkImageData* const pImage,int const iN,double const flPhase,
   SceneFrame& aFrame) {
   auto tpStart=std::chrono::steady_clock::now();
   vtkSmartPointer<vtkFloatArray> pVectors=
      vtkSmartPointer<vtkFloatArray>::New();
   pVectors->SetName("VortexVelocity");
   pVectors->SetNumberOfComponents(3);
   vtkIdType const iLength=static_cast<vtkIdType>(iN)*iN*iN;
   pVectors->SetNumberOfTuples(iLength);
   float* const pValues=pVectors->GetPointer(0);
   double const flStep=3.0/static_cast<double>(iN-1);
   vtkSMPTools::For(0,iLength,
      [=](vtkIdType const iBegin,vtkIdType const iEnd) {
         for(vtkIdType i=iBegin;i<iEnd;++i) {
            vtkIdType const iX=i%iN;
            vtkIdType const iY=(i/iN)%iN;
            vtkIdType const iZ=i/(static_cast<vtkIdType>(iN)*iN);
            double const flX=-1.5+iX*flStep;
            double const flY=-1.5+iY*flStep;
            double const flZ=-1.5+iZ*flStep;
            double const flTwist=0.32*std::sin(
               2.8*flZ+flPhase);
            pValues[3*i]=static_cast<float>(-flY+flTwist);
            pValues[3*i+1]=static_cast<float>(flX+
               0.25*std::cos(3.0*flZ-flPhase));
            pValues[3*i+2]=static_cast<float>(
               0.35+0.19*std::sin(2.7*flX+2.1*flY+flPhase));
         }
      });
   pImage->GetPointData()->SetVectors(pVectors);
   aFrame.flVectorMs=std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-tpStart).count();
   tpStart=std::chrono::steady_clock::now();
   vtkNew<vtkPointSource> pSeeds;
   pSeeds->SetCenter(0.0,0.0,-0.85);
   pSeeds->SetRadius(0.65);
   pSeeds->SetNumberOfPoints(220);
   pSeeds->Update();
   auto Trace=[&](vtkImageData* pInput,vtkPolyData* pSeedData,bool bSerial)
      -> vtkSmartPointer<vtkPolyData> {
      vtkNew<vtkStreamTracer> pTracer;
      pTracer->SetInputData(pInput);
      pTracer->SetSourceData(pSeedData);
      pTracer->SetMaximumPropagation(8.0);
      pTracer->SetInitialIntegrationStep(0.035);
      pTracer->SetIntegrationDirectionToBoth();
      pTracer->SetIntegratorTypeToRungeKutta4();
      // The display consumes only streamline coordinates. Vorticity,
      // angular velocity and transported normals are not used by the mapper.
      pTracer->SetComputeVorticity(false);
      pTracer->SetForceSerialExecution(bSerial);
      pTracer->Update();
      auto pResult=vtkSmartPointer<vtkPolyData>::New();
      pResult->SetPoints(pTracer->GetOutput()->GetPoints());
      pResult->SetLines(pTracer->GetOutput()->GetLines());
      return pResult;
      };
   auto MakeTubes=[](vtkPolyData* pInput) -> vtkSmartPointer<vtkPolyData> {
      vtkNew<vtkTubeFilter> pTubes;
      pTubes->SetInputData(pInput);
      pTubes->SetRadius(0.009);
      pTubes->SetNumberOfSides(6);
      pTubes->CappingOff();
      pTubes->Update();
      auto pResult=vtkSmartPointer<vtkPolyData>::New();
      pResult->ShallowCopy(pTubes->GetOutput());
      return pResult;
      };
   if(thePipelineMode!=PipelineMode::Optimized) {
      auto pLines=Trace(pImage,pSeeds->GetOutput(),true);
      aFrame.flTraceMs=std::chrono::duration<double,std::milli>(
         std::chrono::steady_clock::now()-tpStart).count();
      tpStart=std::chrono::steady_clock::now();
      auto pResult=MakeTubes(pLines);
      aFrame.flTubeMs=std::chrono::duration<double,std::milli>(
         std::chrono::steady_clock::now()-tpStart).count();
      return pResult;
      }

   // Partition the original seed set once, not the completed polylines.
   // Each tracer owns its image metadata and interpolation state; the
   // velocity array is shared read-only. Disable internal tracer SMP
   // to avoid nesting it inside the explicitly scheduled seed jobs.
   auto* pAllSeeds=pSeeds->GetOutput();
   int const iPartitions=static_cast<int>(std::min<vtkIdType>(
      pAllSeeds->GetNumberOfPoints(),
      std::clamp(vtkSMPTools::GetEstimatedNumberOfThreads(),1,32)));
   if(iPartitions<1)
      throw std::runtime_error {"No streamline seeds"};
   aFrame.iTubePartitions=iPartitions;
   aFrame.iTracePartitions=iPartitions;
   std::vector<vtkSmartPointer<vtkImageData>> vecImages(iPartitions);
   std::vector<vtkSmartPointer<vtkPolyData>> vecSeeds(iPartitions),
      vecLines(iPartitions),vecTubes(iPartitions);
   for(int i=0;i<iPartitions;++i) {
      vecImages[i]=vtkSmartPointer<vtkImageData>::New();
      vecImages[i]->ShallowCopy(pImage);
      vecSeeds[i]=vtkSmartPointer<vtkPolyData>::New();
      vtkNew<vtkPoints> pPoints;
      pPoints->SetDataType(pAllSeeds->GetPoints()->GetDataType());
      for(vtkIdType j=i;j<pAllSeeds->GetNumberOfPoints();j+=iPartitions) {
         double arrPoint[3];
         pAllSeeds->GetPoint(j,arrPoint);
         pPoints->InsertNextPoint(arrPoint);
         }
      vecSeeds[i]->SetPoints(pPoints);
      }
   // Exceptions cannot escape an OpenMP structured block.
   auto ForPartitions=[&](auto const& aOperation) {
      std::vector<std::exception_ptr> vecErrors(iPartitions);
      auto Execute=[&](int i) {
         try { aOperation(i); }
         catch(...) { vecErrors[i]=std::current_exception(); }
         };
      if(strParallelBackend=="OpenMP") {
#pragma omp parallel for schedule(dynamic)
         for(int i=0;i<iPartitions;++i) Execute(i);
         }
      else {
         tbb::parallel_for(0,iPartitions,Execute);
         }
      for(auto const& pError:vecErrors)
         if(pError) std::rethrow_exception(pError);
      };
   ForPartitions([&](int i) {
      vecLines[i]=Trace(vecImages[i],vecSeeds[i],true);
      });
   aFrame.flTraceMs=std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-tpStart).count();
   tpStart=std::chrono::steady_clock::now();
   ForPartitions([&](int i) {
      vecTubes[i]=MakeTubes(vecLines[i]);
      });
   aFrame.flTubeMs=std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-tpStart).count();
   tpStart=std::chrono::steady_clock::now();
   vtkNew<vtkAppendPolyData> pAppend;
   for(auto const& pOutput:vecTubes) pAppend->AddInputData(pOutput);
   pAppend->Update();
   auto pResult=vtkSmartPointer<vtkPolyData>::New();
   pResult->ShallowCopy(pAppend->GetOutput());
   aFrame.flMergeMs=std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-tpStart).count();
   return pResult;
}

/**
\brief Computes a complete VTK 3D frame independently of OpenGL.
\details The generated field, two FlyingEdges meshes and streamlines
   are published as one immutable scene snapshot.
\param iN Grid resolution.
\param theScene Mathematical source field.
\param flPhase Animation phase in radians.
\param flIsoValue Iso threshold.
\returns A fully processed VTK frame with separate real CPU timings.
\throw std::exception On failed processing.
*/
[[nodiscard]] inline SceneFrame MakeSceneFrame(int const iN,
   Scene const theScene,double const flPhase,double const flIsoValue) {
   SceneFrame aFrame;
   aFrame.aField=MakeField(iN,theScene,flPhase);
   aFrame.flIsoValue=flIsoValue;
   auto const tpStart=std::chrono::steady_clock::now();
   // Each filter owns its data object and pipeline metadata. Scalar storage
   // is shared read-only; the flow image owns a separate point-data container.
   vtkNew<vtkImageData> pOuterImage;
   vtkNew<vtkImageData> pInnerImage;
   vtkNew<vtkImageData> pFlowImage;
   pOuterImage->ShallowCopy(aFrame.aField.pImage);
   pInnerImage->ShallowCopy(aFrame.aField.pImage);
   pFlowImage->SetDimensions(iN,iN,iN);
   pFlowImage->SetOrigin(aFrame.aField.pImage->GetOrigin());
   pFlowImage->SetSpacing(aFrame.aField.pImage->GetSpacing());
   auto Extract=[&](vtkImageData* pImage,double flValue,
      vtkSmartPointer<vtkPolyData>& pOutput,double& flMs) {
      auto const tpBegin=std::chrono::steady_clock::now();
      vtkNew<vtkFlyingEdges3D> pFilter;
      pFilter->SetInputData(pImage);
      pFilter->SetValue(0,flValue);
      pFilter->ComputeNormalsOn();
      pFilter->Update();
      pOutput=vtkSmartPointer<vtkPolyData>::New();
      pOutput->ShallowCopy(pFilter->GetOutput());
      flMs=std::chrono::duration<double,std::milli>(
         std::chrono::steady_clock::now()-tpBegin).count();
      };
   auto Outer=[&] {
      Extract(pOuterImage,flIsoValue,aFrame.pOuter,aFrame.flOuterMs);
      };
   auto Inner=[&] {
      Extract(pInnerImage,std::min(0.94,flIsoValue+0.16),
         aFrame.pInner,aFrame.flInnerMs);
      };
   auto Flow=[&] {
      aFrame.pStreamTubes=MakeStreamTubes(pFlowImage,iN,flPhase,aFrame);
      };
   // Keep the sequential/OpenMP reference modes free of outer TBB nesting.
   if(thePipelineMode==PipelineMode::Procedures ||
      (thePipelineMode==PipelineMode::Optimized && strParallelBackend=="TBB"))
      tbb::parallel_invoke(Outer,Inner,Flow);
   else {
      Outer();
      Inner();
      Flow();
      }
   aFrame.iTriangles=aFrame.pOuter->GetNumberOfPolys()+
      aFrame.pInner->GetNumberOfPolys();
   aFrame.iStreamCells=aFrame.pStreamTubes->GetNumberOfCells();
   aFrame.flPipelineMs=std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-tpStart).count();
   return aFrame;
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
         SceneFrame const aFrame=
            MakeSceneFrame(iResolution,theScene,0.5,0.52);
         double arrRange[2] {};
         aFrame.aField.pImage->GetScalarRange(arrRange);
         vtkIdType const iTriangles=aFrame.iTriangles;
         vtkIdType const iFlowCells=aFrame.iStreamCells;
         bool const bPassed=std::isfinite(arrRange[0])&&
            std::isfinite(arrRange[1])&&
            arrRange[0]>=0.0&&arrRange[1]<=1.0&&
            arrRange[0]<0.42&&arrRange[1]>0.62&&
            iTriangles>100&&iFlowCells>20;
         std::println(
            "VTK|SCENE|{}|{}|range={:.4f}..{:.4f}|triangles={}|"
            "stream_cells={}|field_ms={:.3f}|filters_ms={:.3f}|mode={}|outer_ms={:.3f}|inner_ms={:.3f}|vector_ms={:.3f}|trace_ms={:.3f}|tube_ms={:.3f}|merge_ms={:.3f}|tube_partitions={}|trace_partitions={}",
            arrSceneSlugs[static_cast<std::size_t>(theScene)],
            bPassed?"PASS":"FAIL",arrRange[0],arrRange[1],
            iTriangles,iFlowCells,aFrame.aField.flGenerationMs,
            aFrame.flPipelineMs,PipelineName(thePipelineMode),aFrame.flOuterMs,
            aFrame.flInnerMs,aFrame.flVectorMs,aFrame.flTraceMs,aFrame.flTubeMs,
            aFrame.flMergeMs,aFrame.iTubePartitions,aFrame.iTracePartitions);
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
