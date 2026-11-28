// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "AsyncGeoTerrain.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>

namespace {
/**
\brief Awaits an actual complete oneTBB geospatial result for a bounded period.
\param theWorker Native geospatial worker.
\returns Complete result or empty pointer when the deadline expires.
\throw Nothing.
*/
[[nodiscard]] std::shared_ptr<adecc::geo::TerrainSnapshot const>
Await(adecc::geo::AsyncGeoTerrain& theWorker) {
   auto const theDeadline=std::chrono::steady_clock::now()+
      std::chrono::seconds {90};
   while(std::chrono::steady_clock::now()<theDeadline) {
      if(auto pResult=theWorker.TakeCompleted())
         return pResult;
      std::this_thread::sleep_for(std::chrono::milliseconds {10});
   }
   return {};
}
}

/**
\brief Validates native oneTBB and OpenMP geospatial snapshots without SDL.
\details Compares the actual seeded synthetic density with two independent
   Gaussian implementations and validates finite smooth normals. Synthetic
   coordinates must never be treated as real geographical addresses.
\returns Zero on determinism, valid geometry, and computation success.
\throw Nothing to the operating system.
*/
int main() {
   using namespace adecc::geo;
   AsyncGeoTerrain theWorker;
   std::filesystem::path const theNoInput;
   std::uint64_t const uSerial=theWorker.RequestBuild(
      theNoInput,2.8,Method::Serial,1,true);
   auto const pSerial=Await(theWorker);
   bool const bSerial=pSerial && pSerial->strError.empty() &&
      pSerial->uRevision==uSerial && pSerial->bSynthetic &&
      pSerial->uAddresses==48000 && pSerial->iGridWidth==256 &&
      pSerial->iGridHeight==192 &&
      pSerial->vecVertices.size()==256U*192U &&
      pSerial->flPeak>0.0F;
   std::printf("SHOWCASE|CHECK|geo-synthetic-serial|%s|points=%zu\n",
      bSerial?"PASS":"FAIL",pSerial?pSerial->uAddresses:0);
   if(!bSerial)return 1;

   std::uint64_t const uParallel=theWorker.RequestBuild(
      theNoInput,2.8,Method::OpenMP,4,true);
   auto const pParallel=Await(theWorker);
   bool const bParallel=pParallel && pParallel->strError.empty() &&
      pParallel->uRevision==uParallel &&
      pParallel->vecVertices.size()==pSerial->vecVertices.size();
   float flMaxError {};
   if(bParallel) {
      for(std::size_t i=0;i<pSerial->vecVertices.size();++i) {
         auto const& a=pSerial->vecVertices[i];
         auto const& b=pParallel->vecVertices[i];
         flMaxError=std::max(flMaxError,std::abs(a.flZ-b.flZ));
         flMaxError=std::max(flMaxError,
            std::abs(a.flDensity-b.flDensity));
         float const flNorm=std::sqrt(
            b.flNx*b.flNx+b.flNy*b.flNy+b.flNz*b.flNz);
         if(!std::isfinite(flNorm) || std::abs(flNorm-1.0F)>0.001F) {
            flMaxError=1.0F;
            break;
         }
      }
   }
   bool const bSuccess=bParallel && flMaxError<1e-5F;
   std::printf("SHOWCASE|CHECK|geo-async-openmp|%s|max_error=%.8g\n",
      bSuccess?"PASS":"FAIL",static_cast<double>(flMaxError));
   std::printf("SHOWCASE|RESULT|%s|async geospatial Gaussian density\n",
      bSuccess?"PASS":"FAIL");
   return bSuccess?0:1;
}
