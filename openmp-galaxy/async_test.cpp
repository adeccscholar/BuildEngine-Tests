// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

#include "AsyncGalaxy.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>

namespace {
/**
\brief Waits for the actual native oneTBB/OpenMP result with a finite deadline.
\param theWorker The bounded simulation scheduler.
\returns The fully published result or an empty pointer after timeout.
\throw Nothing.
*/
[[nodiscard]] std::shared_ptr<adecc::galaxy::FrameSnapshot const>
Await(adecc::galaxy::AsyncGalaxy& theWorker) {
   auto const theLimit=std::chrono::steady_clock::now()+
      std::chrono::seconds {45};
   while(std::chrono::steady_clock::now()<theLimit) {
      if(auto pSnapshot=theWorker.TakeComplete())
         return pSnapshot;
      std::this_thread::sleep_for(std::chrono::milliseconds {5});
   }
   return {};
}
}

/**
\brief Verifies the immutable asynchronous producer against direct serial steps.
\details No graphics desktop or OpenGL runtime is required for this CTest.
   Two significantly different source-configurations are tested.
\returns Zero after both numerically reproducible asynchronous snapshots.
\throw Nothing to the caller.
*/
int main() {
   using namespace adecc::galaxy;
   AsyncGalaxy theWorker;
   Configuration theConfiguration;
   theConfiguration.count=2048;
   auto const aFirst=Initialize(theConfiguration);
   Galaxy aReference=aFirst;
   for(int i=0;i<6;++i)
      Step(aReference,Schedule::Serial,1);
   if(!theWorker.Queue(theConfiguration,Schedule::Static,4,6,true))
      return 2;
   auto const pFirst=Await(theWorker);
   bool const bFirst=pFirst && pFirst->strError.empty() &&
      pFirst->uSteps==6 && pFirst->vecStars.size()==aReference.stars.size();
   double flFirstError {};
   if(bFirst) {
      for(std::size_t i=0;i<aReference.stars.size();++i) {
         auto const& aNative=aReference.stars[i];
         auto const& aWorker=pFirst->vecStars[i];
         flFirstError=std::max(flFirstError,
            static_cast<double>(std::abs(aNative.x-aWorker.flX)));
         flFirstError=std::max(flFirstError,
            static_cast<double>(std::abs(aNative.y-aWorker.flY)));
         flFirstError=std::max(flFirstError,
            static_cast<double>(std::abs(aNative.z-aWorker.flZ)));
      }
   }
   std::printf("SHOWCASE|CHECK|async-openmp-first|%s|steps=%llu error=%.9g\n",
      bFirst && flFirstError<1e-6?"PASS":"FAIL",
      static_cast<unsigned long long>(pFirst?pFirst->uSteps:0),
      flFirstError);
   if(!bFirst || flFirstError>=1e-6)
      return 1;

   theConfiguration.count=1500;
   theConfiguration.arms=6;
   theConfiguration.armTwist=1.35F;
   theConfiguration.bulgeFraction=.34F;
   Galaxy aSecondReference=Initialize(theConfiguration);
   for(int i=0;i<4;++i)
      Step(aSecondReference,Schedule::Serial,1);
   if(!theWorker.Queue(theConfiguration,Schedule::Guided,4,4,false))
      return 2;
   auto const pSecond=Await(theWorker);
   bool const bSecond=pSecond && pSecond->strError.empty() &&
      pSecond->uSteps==4 &&
      pSecond->uRevision>pFirst->uRevision &&
      pSecond->vecStars.size()==aSecondReference.stars.size();
   double flSecondError {};
   if(bSecond) {
      for(std::size_t i=0;i<aSecondReference.stars.size();++i) {
         auto const& aNative=aSecondReference.stars[i];
         auto const& aWorker=pSecond->vecStars[i];
         flSecondError=std::max(flSecondError,
            static_cast<double>(std::abs(aNative.x-aWorker.flX)));
         flSecondError=std::max(flSecondError,
            static_cast<double>(std::abs(aNative.y-aWorker.flY)));
         flSecondError=std::max(flSecondError,
            static_cast<double>(std::abs(aNative.z-aWorker.flZ)));
      }
   }
   std::printf("SHOWCASE|CHECK|async-openmp-reconfigure|%s|steps=%llu error=%.9g\n",
      bSecond && flSecondError<1e-6?"PASS":"FAIL",
      static_cast<unsigned long long>(pSecond?pSecond->uSteps:0),
      flSecondError);
   bool const bPassed=bSecond && flSecondError<1e-6;
   std::printf("SHOWCASE|RESULT|%s|OpenMP galaxy immutable oneTBB snapshots\n",
      bPassed?"PASS":"FAIL");
   return bPassed?0:1;
}
