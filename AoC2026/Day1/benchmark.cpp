// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// 
// BuildEngine Algorithm Laboratory / adecc Scholar / Day 1
// Independent educational and technical showcase of BuildEngine and adecc-core-lib.
// External Advent of Code puzzle references demonstrate the managed native C++ stack,
// mathematical algorithms, performance, reusable architecture and visualization.
// Routines from previous years are reused and generalized where appropriate.
// Advent of Code is a registered trademark in the United States. Its original content,
// design elements, language, styles and concept are protected. This independent project
// only references individual puzzles; no original descriptions, supplied examples,
// personal inputs or protected design elements are reproduced or redistributed.
// Not affiliated with, sponsored by or endorsed by Advent of Code.
// Source: https://adventofcode.com/2026/day/1
// Legal: https://adventofcode.com/2026/about
// 
// Direct showcase component credits (not a complete binary dependency closure):
// adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
// Boost.Unordered 1.92.0 | Boost community | BSL-1.0
// oneTBB 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0
// Google Benchmark 1.10.0 | Google and contributors | Apache-2.0
// Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

#include "ParallelSolver.h"
#include "Synthetic.h"
#include <benchmark/benchmark.h>
#include <oneapi/tbb/task_arena.h>
#include <iostream>
#include <string>
#include <cstdint>

namespace {
   using namespace aoc::day1;
   bool bFailed=false;

   /** \brief Check every strategy against the full standard reference. */
   void CheckAll(std::string_view svText,std::size_t uBlockBytes=1024u*1024u) {
      auto const aReference=Solve(Strategy::StandardIndexed,svText);
      auto const aTop=FinishTop(aReference.vecRanked);
      for(auto const& [aStrategy,svName]:arrStrategies) {
         if(Solve<true>(aStrategy,svText,uBlockBytes)!=aReference ||
            Solve<false>(aStrategy,svText,uBlockBytes)!=aTop)
            throw std::logic_error("Strategy mismatch: "+std::string(svName));
         }
      }

   bool Verify() {
      CheckAll("101\r\n203\r\n307\r\n101\r\n203\r\n101\r\n307\r\n101\r\n203\r\n101\r\n307\r\n203\r\n101\r\n409",5);
      for(auto aDistribution:{Distribution::NearUniform,Distribution::Concentrated,Distribution::Sparse}) {
         auto const strText=GenerateSynthetic(10000,256,aDistribution);
         auto const aReference=Solve(Strategy::StandardIndexed,strText);
         if(aReference.vecRanked.size()!=256 || aReference.uProduct!=6294421)
            return false;
         CheckAll(strText,256);
         }
      for(auto const& [aStrategy,svName]:arrStrategies) {
         (void)svName;
         for(auto svBad:{"","1\n2\n","1\n2\n3\n4\n","1\n2\n3\nx\n",
            "1\n2\n3\n\n","18446744073709551616\n1\n2\n"}) {
            bool bFull=false,bTop=false;
            try {(void)Solve<true>(aStrategy,svBad,1);}
            catch(std::invalid_argument const&) {bFull=true;}
            try {(void)Solve<false>(aStrategy,svBad,1);}
            catch(std::invalid_argument const&) {bTop=true;}
            if(!bFull || !bTop) return false;
            }
         auto const aZero=Solve<false>(aStrategy,"0\n1\n2\n0\n1\n0\n",1);
         if(aZero.uProduct!=0) return false;
         bool bOverflow=false;
         try {(void)Solve<false>(aStrategy,"18446744073709551615\n2\n3\n",1);}
         catch(std::overflow_error const&) {bOverflow=true;}
         if(!bOverflow) return false;
         }
      return true;
      }

   template<bool Full>
   void RunBenchmark(benchmark::State& aState,Strategy aStrategy) {
      try {
         auto const uRecords=static_cast<std::size_t>(aState.range(0));
         auto const uUnique=static_cast<std::size_t>(aState.range(1));
         auto const aDistribution=static_cast<Distribution>(aState.range(2));
         auto const uBlockBytes=static_cast<std::size_t>(aState.range(3))*1024u;
         auto const iThreads=static_cast<int>(aState.range(4));
         auto const strText=GenerateSynthetic(uRecords,uUnique,aDistribution);
         oneapi::tbb::task_arena aArena(iThreads);
         auto const aReference=Solve<true>(Strategy::StandardIndexed,strText);
         auto const aExpected=[&]() {
            if constexpr(Full) return aReference;
            else return FinishTop(aReference.vecRanked);
            }();
         // Always validate the complete frequency distribution as well.
         if(aArena.execute([&]{return Solve<true>(aStrategy,strText,uBlockBytes);})!=aReference ||
            aArena.execute([&]{return Solve<Full>(aStrategy,strText,uBlockBytes);})!=aExpected)
            throw std::logic_error("Benchmark preflight mismatch");
         for(auto const aIteration:aState) {
            (void)aIteration;
            auto aResult=aArena.execute([&]{return Solve<Full>(aStrategy,strText,uBlockBytes);});
            benchmark::DoNotOptimize(aResult.uProduct);
            if constexpr(Full) {
               benchmark::DoNotOptimize(aResult.vecRanked.data());
               benchmark::DoNotOptimize(aResult.vecRanked.size());
               }
            else benchmark::DoNotOptimize(aResult.arrTop.data());
            benchmark::ClobberMemory();
            }
         // Repeat the independent check after the timed loop.
         if(aArena.execute([&]{return Solve<Full>(aStrategy,strText,uBlockBytes);})!=aExpected)
            throw std::logic_error("Benchmark postflight mismatch");
         aState.SetItemsProcessed(aState.iterations()*static_cast<std::int64_t>(uRecords));
         aState.SetBytesProcessed(aState.iterations()*static_cast<std::int64_t>(strText.size()));
         }
      catch(std::exception const& aError) {
         bFailed=true;
         aState.SkipWithError(aError.what());
         }
      }

   void RegisterSuite() {
      auto const iMax=oneapi::tbb::this_task_arena::max_concurrency();
      auto const iDefault=std::max(1,std::min(iMax,16));
      for(auto const& [aStrategy,svName]:arrStrategies) {
         bool const bParallel=aStrategy==Strategy::FlatIndexed || aStrategy==Strategy::FlatBlocks ||
            aStrategy==Strategy::ThreadLocal || aStrategy==Strategy::ParallelSort;
         bool const bBlocks=aStrategy==Strategy::FlatBlocks || aStrategy==Strategy::ThreadLocal;
         auto Register=[&]<bool Full>() {
            auto const strName=std::string(Full?"Full/":"Compute/")+std::string(svName);
            auto* pBenchmark=benchmark::RegisterBenchmark(strName,
               [aStrategy](benchmark::State& aState) {RunBenchmark<Full>(aState,aStrategy);});
            pBenchmark->ArgNames({"records","unique","distribution","block_kib","threads"})
               ->UseRealTime()->Unit(benchmark::kMillisecond);
            auto const iThreads=bParallel?iDefault:1;
            // Compact default grid; named sweeps isolate individual parameters.
            for(auto iRecords:{10000,100000,1000000,10000000})
               pBenchmark->Args({iRecords,256,1,1024,iThreads});
            for(auto iUnique:{16,4096,65536})
               pBenchmark->Args({1000000,iUnique,1,1024,iThreads});
            for(auto iDistribution:{0,2})
               pBenchmark->Args({1000000,4096,iDistribution,1024,iThreads});
            if(bParallel)
               for(auto iConcurrency:{1,2,4,8,16,32})
                  if(iConcurrency<=iMax && iConcurrency!=iDefault)
                     pBenchmark->Args({1000000,256,1,1024,iConcurrency});
            if(bBlocks)
               for(auto iBlock:{16,64,256,4096})
                  pBenchmark->Args({1000000,256,1,iBlock,iThreads});
            };
         Register.template operator()<false>();
         Register.template operator()<true>();
         }
      }
   }

int main(int iArgc,char** pszArgv) {
   try {
      if(iArgc==2 && std::string_view(pszArgv[1])=="--verify") return Verify()?0:1;
      benchmark::Initialize(&iArgc,pszArgv);
      if(benchmark::ReportUnrecognizedArguments(iArgc,pszArgv)) return 2;
      RegisterSuite();
      auto const uCases=benchmark::RunSpecifiedBenchmarks();
      benchmark::Shutdown();
      return bFailed || !uCases ? 1:0;
      }
   catch(std::exception const& aError) {
      std::cerr<<aError.what()<<'\n';
      return 2;
      }
   }
