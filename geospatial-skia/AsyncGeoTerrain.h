// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

#include "GeoData.h"

#include <oneapi/tbb/task_group.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace adecc::geo {

/** \brief GPU vertex derived from a real Gaussian-smoothed address histogram. */
struct TerrainVertex {
   float flX {},flY {},flZ {};
   float flNx {},flNy {},flNz {};
   float flDensity {};
};

/**
\brief Complete immutable scientific result of the native geospatial pipeline.
\details The mesh heights encode normalized Gaussian-smoothed address density,
   never measured physical altitude.
*/
struct TerrainSnapshot {
   std::vector<TerrainVertex> vecVertices;
   std::vector<TerrainVertex> vecSourceSamples;
   float flDensityMean {};
   float flDensityMinimum {};
   std::size_t uAddresses {};
   std::size_t uRejected {};
   std::uint64_t uRevision {};
   int iGridWidth {};
   int iGridHeight {};
   double flReadMs {};
   double flBuildMs {};
   float flPeak {};
   std::string strSource;
   std::string strError;
   bool bSynthetic {};
};

/**
\brief Executes real fast_float/oneTBB/OpenMP geospatial work away from SDL.
\details A oneTBB task_group owns the computation. Requests coalesce while
   expensive input loading or Gaussian smoothing is active. Only complete
   immutable geometry crosses the worker/UI thread boundary.
*/
class AsyncGeoTerrain final {
   struct Request {
      std::filesystem::path thePath;
      double flSigma {};
      Method theMethod {};
      int iThreads {};
      std::uint64_t uRevision {};
      bool bSynthetic {};
   };

   std::mutex theMutex;
   std::optional<Request> optPending;
   std::shared_ptr<TerrainSnapshot const> pComplete;
   oneapi::tbb::task_group theTasks;
   std::uint64_t uNextRevision {};
   bool bRunning {};
   bool bStopping {};
   std::filesystem::path theLoadedPath;
   Dataset theLoadedData;
   Bounds theBounds {};
   bool bLoaded {};
   bool bLoadedSynthetic {};

   /**
   \brief Generates a labeled synthetic point-cloud demo, not real addresses.
   \details Fixed pseudo-random sequence and five density groups make the
      no-file startup visually testable without fabricating geographic facts.
   \returns Deterministic synthetic geographic-coordinate test dataset.
   \throw std::bad_alloc On allocation failure.
   */
   [[nodiscard]] static Dataset SyntheticPoints() {
      Dataset theData;
      constexpr std::size_t uCount=48000;
      theData.points.reserve(uCount);
      std::uint32_t uState=0x74f1ab35U;
      auto Next=[&]() -> double {
         uState^=uState<<13;
         uState^=uState>>17;
         uState^=uState<<5;
         return static_cast<double>(uState&0x00ffffffU)/16777216.0;
      };
      for(std::size_t i=0;i<uCount;++i) {
         double const flAngle=Next()*6.283185307179586;
         double const flRadius=0.030*std::sqrt(-2.0*
            std::log(std::max(0.000001,Next())));
         std::size_t const uCluster=i%5;
         double const flCenterX=0.13*
            std::cos(static_cast<double>(uCluster)*1.2566370614359172);
         double const flCenterY=0.13*
            std::sin(static_cast<double>(uCluster)*1.2566370614359172);
         theData.points.push_back({
            flCenterY+flRadius*std::sin(flAngle),
            flCenterX+flRadius*std::cos(flAngle)
         });
      }
      return theData;
   }

   /**
   \brief Converts Gaussian height samples into a smooth 3D mesh with normals.
   \details Vertex normals use clamped central differences in world space,
      not derivatives of artificial terrain colors.
   \param theTerrain Real geospatial terrain density output.
   \returns GPU-ready vertices with normalized scalar density.
   \throw std::bad_alloc On allocation failure.
   */
   [[nodiscard]] static std::vector<TerrainVertex> Vertices(
      Terrain const& theTerrain) {
      int const iW=theTerrain.width,iH=theTerrain.height;
      std::vector<TerrainVertex> vecResult;
      vecResult.reserve(static_cast<std::size_t>(iW)*iH);
      auto Height=[&](int x,int y) -> float {
         x=std::clamp(x,0,iW-1);
         y=std::clamp(y,0,iH-1);
         float const flNormalized=theTerrain.peak>0.0F?
            theTerrain.heightField[static_cast<std::size_t>(y)*iW+x]/
               theTerrain.peak:0.0F;
         return 5.0F*std::sqrt(std::max(0.0F,flNormalized));
      };
      float const flDx=16.0F/static_cast<float>(iW-1);
      float const flDy=12.0F/static_cast<float>(iH-1);
      for(int y=0;y<iH;++y) {
         for(int x=0;x<iW;++x) {
            float const flHeight=Height(x,y);
            float const flZx=(Height(x+1,y)-Height(x-1,y))/(2.0F*flDx);
            float const flZy=(Height(x,y-1)-Height(x,y+1))/(2.0F*flDy);
            float const flLength=std::sqrt(
               flZx*flZx+flZy*flZy+1.0F);
            vecResult.push_back({
               (static_cast<float>(x)/(iW-1)-.5F)*16.0F,
               (.5F-static_cast<float>(y)/(iH-1))*12.0F,
               flHeight,
               -flZx/flLength,-flZy/flLength,1.0F/flLength,
               theTerrain.peak>0.0F?
                  theTerrain.heightField[static_cast<std::size_t>(y)*iW+x]/
                     theTerrain.peak:0.0F
            });
         }
      }
      return vecResult;
   }

   void Run() {
      for(;;) {
         Request theRequest;
         {
            std::scoped_lock theLock {theMutex};
            if(bStopping || !optPending) {
               bRunning=false;
               return;
            }
            theRequest=*optPending;
            optPending.reset();
         }
         std::shared_ptr<TerrainSnapshot> pResult;
         try {
            pResult=std::make_shared<TerrainSnapshot>();
            pResult->uRevision=theRequest.uRevision;
            if(!bLoaded || theLoadedPath!=theRequest.thePath ||
               bLoadedSynthetic!=theRequest.bSynthetic) {
               theLoadedData=theRequest.bSynthetic?SyntheticPoints():
                  std::filesystem::is_directory(theRequest.thePath)?
                     LoadDirectory(theRequest.thePath.string(),true):
                     Load(theRequest.thePath.string(),true);
               theLoadedPath=theRequest.thePath;
               bLoadedSynthetic=theRequest.bSynthetic;
               theBounds=ProjectBounds(theLoadedData.points,true);
               bLoaded=true;
            }
            constexpr int iW=256,iH=192;
            Terrain const theTerrain=BuildTerrain(
               theLoadedData.points,theBounds,iW,iH,
               theRequest.flSigma,theRequest.theMethod,theRequest.iThreads);
            pResult->vecVertices=Vertices(theTerrain);
            // Deterministic, bounded display sample of genuine source points.
            // Use the same planar projection and 94% fitted bounds as
            // GeoData::BuildTerrain. No invented geographic coordinates.
            double const flCenterLat=(theBounds.minY+theBounds.maxY)*0.5;
            double const flRadians=0.01745329251994329577;
            double const flCos=std::cos(flCenterLat*flRadians);
            double const flSpanX=std::max(1e-12,theBounds.maxX-theBounds.minX);
            double const flSpanY=std::max(1e-12,theBounds.maxY-theBounds.minY);
            double const flScale=std::min(iW*0.94/flSpanX,iH*0.94/flSpanY);
            double const flCenterX=(theBounds.minX+theBounds.maxX)*0.5;
            double const flCenterY=(theBounds.minY+theBounds.maxY)*0.5;
            std::size_t const uStep=std::max<std::size_t>(
               1,(theLoadedData.points.size()+11999)/12000);
            pResult->vecSourceSamples.reserve(
               (theLoadedData.points.size()+uStep-1)/uStep);
            for(std::size_t i=0;i<theLoadedData.points.size();i+=uStep) {
               Point const& thePoint=theLoadedData.points[i];
               double const flX=iW*0.5+
                  (thePoint.longitude*flCos-flCenterX)*flScale;
               double const flY=iH*0.5-
                  (thePoint.latitude-flCenterY)*flScale;
               int const iX=std::clamp(static_cast<int>(flX),0,iW-1);
               int const iY=std::clamp(static_cast<int>(flY),0,iH-1);
               std::size_t const uIndex=static_cast<std::size_t>(iY)*iW+iX;
               TerrainVertex const& theVertex=pResult->vecVertices[uIndex];
               pResult->vecSourceSamples.push_back({
                  (static_cast<float>(flX)/(iW-1)-.5F)*16.0F,
                  (.5F-static_cast<float>(flY)/(iH-1))*12.0F,
                  theVertex.flZ+0.08F,
                  0.0F,0.0F,1.0F,
                  theVertex.flDensity
               });
            }
            double flSum=0.0;
            float flMinimum=1.0F;
            for(TerrainVertex const& theVertex:pResult->vecVertices) {
               flSum+=theVertex.flDensity;
               flMinimum=std::min(flMinimum,theVertex.flDensity);
            }
            pResult->flDensityMinimum=flMinimum;
            pResult->flDensityMean=static_cast<float>(
               flSum/std::max<std::size_t>(1,pResult->vecVertices.size()));
            pResult->uAddresses=theLoadedData.points.size();
            pResult->uRejected=theLoadedData.rejected;
            pResult->iGridWidth=iW;
            pResult->iGridHeight=iH;
            pResult->flReadMs=theLoadedData.readMs;
            pResult->flBuildMs=theTerrain.buildMs;
            pResult->flPeak=theTerrain.peak;
            pResult->bSynthetic=theRequest.bSynthetic;
            pResult->strSource=theRequest.bSynthetic?
               "Synthetic example (not actual addresses)":
               theRequest.thePath.string();
         }
         catch(std::exception const& theError) {
            if(!pResult)
               pResult=std::make_shared<TerrainSnapshot>();
            pResult->uRevision=theRequest.uRevision;
            pResult->strError=theError.what();
         }
         catch(...) {
            if(!pResult)
               pResult=std::make_shared<TerrainSnapshot>();
            pResult->uRevision=theRequest.uRevision;
            pResult->strError="Unknown geospatial calculation error";
         }
         {
            std::scoped_lock theLock {theMutex};
            if(!bStopping)
               pComplete=std::move(pResult);
         }
      }
   }

public:
   /** \brief Creates an idle asynchronous native geospatial worker. */
   AsyncGeoTerrain()=default;
   AsyncGeoTerrain(AsyncGeoTerrain const&)=delete;
   AsyncGeoTerrain& operator=(AsyncGeoTerrain const&)=delete;

   /** \brief Joins the last native numerical operation before destruction. */
   ~AsyncGeoTerrain() noexcept {
      {
         std::scoped_lock theLock {theMutex};
         bStopping=true;
         optPending.reset();
      }
      try { theTasks.wait(); }
      catch(...) {}
   }

   /**
   \brief Submits the latest geospatial input and Gaussian-smoothing settings.
   \param thePath Selected file or hierarchy root.
   \param flSigma Gaussian kernel standard deviation in raster cells.
   \param theMethod Serial, oneTBB or OpenMP computation.
   \param iThreads Requested OpenMP workers.
   \param bSynthetic Use clearly labeled deterministic example points.
   \returns Increasing revision for result matching.
   \throw std::exception If oneTBB cannot accept the task.
   */
   [[nodiscard]] std::uint64_t RequestBuild(std::filesystem::path const& thePath,
      double const flSigma,Method const theMethod,int const iThreads,
      bool const bSynthetic) {
      bool bStart=false;
      std::uint64_t uRevision {};
      {
         std::scoped_lock theLock {theMutex};
         uRevision=++uNextRevision;
         optPending=Request {thePath,flSigma,theMethod,iThreads,
            uRevision,bSynthetic};
         if(!bRunning) {
            bRunning=true;
            bStart=true;
         }
      }
      if(bStart) {
         try {
            theTasks.run([this] { Run(); });
         }
         catch(...) {
            std::scoped_lock theLock {theMutex};
            bRunning=false;
            throw;
         }
      }
      return uRevision;
   }

   /** \brief Retrieves a complete immutable numerical result without waiting. */
   [[nodiscard]] std::shared_ptr<TerrainSnapshot const> TakeCompleted() {
      std::scoped_lock theLock {theMutex};
      return std::exchange(pComplete,
         std::shared_ptr<TerrainSnapshot const>{});
   }
};

} // namespace adecc::geo
