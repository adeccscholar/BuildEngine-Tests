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
// SDL2 2.32.10 | Sam Lantinga and contributors | Zlib
// Dear ImGui 1.93.0 | Omar Cornut and contributors | MIT
// ImPlot 1.1 | Evan Pezent and contributors | MIT
// Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

#include "../../graphics/common/GraphicsDllImports.h"
#include "../../graphics/common/NativeShowcase.h"
#include "../Common/AboutImGui.h"
#include "../Common/Input.h"
#include "../Common/Measure.h"
#include "ParallelSolver.h"
#include "Synthetic.h"
#include "HolidayAnswers.h"
#include <oneapi/tbb/task_arena.h>
#include <implot.h>
#include <array>
#include <climits>
#include <future>
#include <optional>
#include <string>
#include <vector>
#include <charconv>
#include <iostream>
#include <limits>
#include <algorithm>
#include <format>

namespace {
   // Independently constructed synthetic fixture: 4 distinct IDs, 14 records.
   constexpr std::array<std::string_view,14> arrSynthetic{
      "101","203","307","101","409","203","101",
      "307","203","101","307","203","101","101"};
   using namespace aoc::day1;
   struct Run {
      Result aResult;
      LeastAnswer aLeast;
      std::array<double,arrStrategies.size()> arrCompute{},arrFull{};
      std::size_t uBlockBytes{};
      int iThreads{};
      std::string strSource;
      std::size_t uBytes {},uRepeats {1};
      std::size_t uLines {};
      Frequency uOther {};
      std::array<double,64> arrTop{},arrRest{};
      std::size_t uVisible {};
      };
   std::string FixtureText() {
      std::string strText;
      for(auto svLine:arrSynthetic) {
         strText.append(svLine);
         strText.push_back('\n');
         }
      return strText;
      }

   Run Calculate(std::string_view svText,std::size_t uRepeats=1,
      std::size_t uBlockBytes=16u*1024u,int iThreads=1) {
      if(!uRepeats || !uBlockBytes || iThreads<1)
         throw std::invalid_argument("Invalid benchmark configuration");
      oneapi::tbb::task_arena aArena(iThreads);
      auto const aReference=Solve<true>(Strategy::StandardIndexed,svText);
      auto const aTop=FinishTop(aReference.vecRanked);
      Run aRun;
      aRun.uBlockBytes=uBlockBytes;
      aRun.iThreads=iThreads;
      std::array<std::vector<double>,arrStrategies.size()> arrComputeTimes,arrFullTimes;
      for(std::size_t uI=0;uI<arrStrategies.size();++uI) {
         auto const aStrategy=arrStrategies[uI].first;
         if(aArena.execute([&]{return Solve<true>(aStrategy,svText,uBlockBytes);})!=aReference ||
            aArena.execute([&]{return Solve<false>(aStrategy,svText,uBlockBytes);})!=aTop)
            throw std::logic_error("Solver disagreement: "+std::string(arrStrategies[uI].second));
         arrComputeTimes[uI].reserve(uRepeats);
         arrFullTimes[uI].reserve(uRepeats);
         }
      for(std::size_t uI=0;uI<uRepeats;++uI) {
         for(std::size_t uJ=0;uJ<arrStrategies.size();++uJ) {
            auto const uMode=(uI+uJ)%arrStrategies.size();
            auto const aStrategy=arrStrategies[uMode].first;
            auto Compute=[&] {
               auto [aResult,flTime]=aoc::Measure([&]{
                  return aArena.execute([&]{return Solve<false>(aStrategy,svText,uBlockBytes);});
                  });
               if(aResult!=aTop) throw std::logic_error("Compute disagreement");
               arrComputeTimes[uMode].push_back(flTime);
               };
            auto Full=[&] {
               auto [aResult,flTime]=aoc::Measure([&]{
                  return aArena.execute([&]{return Solve<true>(aStrategy,svText,uBlockBytes);});
                  });
               if(aResult!=aReference) throw std::logic_error("Full disagreement");
               arrFullTimes[uMode].push_back(flTime);
               };
            if(uI%2) {Full();Compute();}
            else {Compute();Full();}
            }
         }
      auto Median=[](std::vector<double>& vecTimes) -> double {
         std::ranges::sort(vecTimes);
         auto const uMid=vecTimes.size()/2;
         return vecTimes.size()%2 ? vecTimes[uMid] : (vecTimes[uMid-1]+vecTimes[uMid])/2;
         };
      for(std::size_t uI=0;uI<arrStrategies.size();++uI) {
         aRun.arrCompute[uI]=Median(arrComputeTimes[uI]);
         aRun.arrFull[uI]=Median(arrFullTimes[uI]);
         }
      aRun.aResult=aReference;
      aRun.aLeast=EvaluateLeast(aReference);
      aRun.uBytes=svText.size();
      aRun.uRepeats=uRepeats;
      aRun.uLines=adecc::domain::CountLines(svText);
      aRun.uVisible=std::min<std::size_t>(64,aRun.aResult.vecRanked.size());
      for(std::size_t uI=0;uI<aRun.aResult.vecRanked.size();++uI) {
         auto const uCount=aRun.aResult.vecRanked[uI].uCount;
         if(uI<3) aRun.arrTop[uI]=static_cast<double>(uCount);
         else if(uI<aRun.uVisible) aRun.arrRest[uI]=static_cast<double>(uCount);
         else aRun.uOther+=uCount;
         }
      return aRun;
      }
   bool Verify() {
      if(!VerifyHolidayAnswers()) return false;
      auto const strText=FixtureText();
      auto const aRun=Calculate(strText);
      if(SolveBlocks(strText,1)!=aRun.aResult || SolveBlocks(strText,7)!=aRun.aResult) return false;
      std::string strCRLF;
      for(auto svLine:arrSynthetic) {strCRLF.append(svLine);strCRLF.append("\r\n");}
      if(SolveBlocks(strCRLF,5)!=aRun.aResult) return false;
      strCRLF.resize(strCRLF.size()-2);
      if(SolveBlocks(strCRLF,5)!=aRun.aResult) return false;
      auto const strLarge=GenerateSynthetic(500000,256,Distribution::Concentrated);
      auto const aLarge=Calculate(strLarge);
      if(aLarge.uLines!=500000 || aLarge.aResult.uProduct!=6294421) return false;
      return aRun.aResult.uProduct==6294421 && aRun.aResult.vecRanked.size()==4 &&
         aRun.aResult.vecRanked[0]==Entry{101,6} &&
         aRun.aResult.vecRanked[1]==Entry{203,4} &&
         aRun.aResult.vecRanked[2]==Entry{307,3};
      }
   }

int main(int iArgc,char** pszArgv) {
   try {
      if(iArgc>1 && std::string_view(pszArgv[1])=="--verify") return Verify()?0:1;
      NativeShowcase aApp{"BuildEngine | Frequency Lab"};
      ImPlot::CreateContext();
      struct PlotGuard { ~PlotGuard(){ImPlot::DestroyContext();} } aGuard;
      std::array<char,4096> arrPath{};
      std::optional<Run> aRun;
      std::future<Run> aJob;
      std::string strError;
      int iSyntheticRecords=1000000;
      int iRepeats=5;
      int iUnique=256;
      int iDistribution=1;
      int iBlock=16;
      int const iMaxThreads=std::max(1,oneapi::tbb::this_task_arena::max_concurrency());
      int iThreads=std::min(16,iMaxThreads);
      bool bFullTiming=false;
      auto Start=[&](std::string strPath,bool bStress=false) {
         strError.clear();
         aRun.reset();
         aJob=std::async(std::launch::async,[strPath=std::move(strPath),bStress,
            uRecords=static_cast<std::size_t>(iSyntheticRecords),
            uUnique=static_cast<std::size_t>(iUnique),
            aDistribution=static_cast<Distribution>(iDistribution),
            uBlockBytes=static_cast<std::size_t>(iBlock)*1024u,
            uRepeats=static_cast<std::size_t>(iRepeats),iThreads] {
            auto Analyze=[&](std::string_view svText,std::string strSource) -> Run {
               auto aResult=Calculate(svText,uRepeats,uBlockBytes,iThreads);
               aResult.strSource=std::move(strSource);
               return aResult;
               };
            if(bStress) {
               auto const strText=GenerateSynthetic(uRecords,uUnique,aDistribution);
               return Analyze(strText,"Synthetic stress data");
               }
            if(strPath.empty()) {
               auto const strText=HolidayFixture();
               return Analyze(strText,"Synthetic fixture");
               }
            std::u8string const strUtf8(strPath.begin(),strPath.end());
            aoc::Input aInput{std::filesystem::path{strUtf8}};
            return Analyze(aInput.Buffer(),strPath);
            });
         };
      if(iArgc>1) {
         std::string_view const svPath=pszArgv[1];
         if(svPath.size()<arrPath.size()) std::copy(svPath.begin(),svPath.end(),arrPath.begin());
         }
      Start(iArgc>1?pszArgv[1]:"");
      while(aApp.Running()) {
         if(aJob.valid() && aJob.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try { aRun=aJob.get(); }
            catch(std::exception const& aError) {strError=aError.what();}
            }
         aApp.BeginFrame();
         ImGui::SetNextWindowPos({0,0});
         ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
         ImGui::Begin("Frequency Lab",nullptr,ImGuiWindowFlags_NoDecoration);
         NativeShowcase::Header("FREQUENCY LAB","DAY 01 | C++23 / Boost / oneTBB / ImPlot");
         ImGui::InputText("Input file",arrPath.data(),arrPath.size());
         ImGui::BeginDisabled(aJob.valid());
         ImGui::InputInt("Synthetic records",&iSyntheticRecords,100000,1000000);
         iSyntheticRecords=std::clamp(iSyntheticRecords,16,10000000);
         ImGui::InputInt("Unique IDs",&iUnique);
         iUnique=std::clamp(iUnique,4,std::min(65536,iSyntheticRecords-12));
         ImGui::Combo("Distribution",&iDistribution,"Near uniform\0Concentrated\0Sparse\0");
         ImGui::InputInt("Block size (KiB)",&iBlock);
         iBlock=std::clamp(iBlock,4,4096);
         ImGui::SliderInt("oneTBB arena slots",&iThreads,1,iMaxThreads);
         ImGui::InputInt("Repetitions",&iRepeats);
         iRepeats=std::clamp(iRepeats,1,30);
         if(ImGui::Button("Analyze file") && arrPath[0]) Start(arrPath.data());
         ImGui::SameLine();
         if(ImGui::Button("Synthetic data")) Start("");
         ImGui::SameLine();
         if(ImGui::Button("Stress benchmark")) Start("",true);
         ImGui::EndDisabled();
         if(aJob.valid()) ImGui::TextUnformatted("Aggregating records...");
         if(!strError.empty()) ImGui::TextWrapped("%s",strError.c_str());
         if(aRun) {
            auto const& aResult=aRun->aResult;
            ImGui::Text("Records: %llu | Unique: %llu | Product: %llu",
               static_cast<unsigned long long>(aRun->uLines),
               static_cast<unsigned long long>(aResult.vecRanked.size()),
               static_cast<unsigned long long>(aResult.uProduct));
            ImGui::TextWrapped("Source: %s",aRun->strSource.c_str());
            ImGui::Text("Median of %llu runs | Block: %llu KiB | Arena: %d slots",
               static_cast<unsigned long long>(aRun->uRepeats),
               static_cast<unsigned long long>(aRun->uBlockBytes/1024),aRun->iThreads);
            ImGui::Text("Input bytes: %llu | File loading and rendering excluded",
               static_cast<unsigned long long>(aRun->uBytes));
            ImGui::TextUnformatted("All eight strategies: exact full and compute results agree.");
            ImGui::Text("Top 3: %llu / %llu / %llu | Records outside chart: %llu",
               static_cast<unsigned long long>(aResult.vecRanked[0].uId),
               static_cast<unsigned long long>(aResult.vecRanked[1].uId),
               static_cast<unsigned long long>(aResult.vecRanked[2].uId),
               static_cast<unsigned long long>(aRun->uOther));
            if(ImGui::BeginTabBar("Result views")) {
               if(ImGui::BeginTabItem("Part One")) {
                  ImGui::SeparatorText("Three most frequent IDs");
                  if(ImGui::BeginTable("Leading IDs",3,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg)) {
                     ImGui::TableSetupColumn("Rank");
                     ImGui::TableSetupColumn("ID");
                     ImGui::TableSetupColumn("Frequency");
                     ImGui::TableHeadersRow();
                     for(std::size_t uI=0;uI<3;++uI) {
                        auto const& aEntry=aResult.vecRanked[uI];
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();ImGui::Text("%zu",uI+1);
                        ImGui::TableNextColumn();ImGui::Text("%llu",static_cast<unsigned long long>(aEntry.uId));
                        ImGui::TableNextColumn();ImGui::Text("%llu",static_cast<unsigned long long>(aEntry.uCount));
                        }
                     ImGui::EndTable();
                     }
                  ImGui::SeparatorText("Part One answer");
                  auto const strAnswer=std::format("{}",aResult.uProduct);
                  auto const strFormula=std::format("{} x {} x {} = {}",
                     aResult.vecRanked[0].uId,aResult.vecRanked[1].uId,
                     aResult.vecRanked[2].uId,strAnswer);
                  ImGui::TextWrapped("%s",strFormula.c_str());
                  ImGui::TextColored(ImVec4{0.25F,0.9F,0.65F,1.0F},"%s",strAnswer.c_str());
                  if(ImGui::Button("Copy Part One answer"))
                     ImGui::SetClipboardText(strAnswer.c_str());
                  ImGui::TextUnformatted("Exact result validated by all eight strategies.");
                  ImGui::EndTabItem();
                  }
               if(ImGui::BeginTabItem("Part Two")) {
                  ImGui::SeparatorText("Three least frequent IDs");
                  if(aRun->aLeast.optResult) {
                     auto const& aLeast=*aRun->aLeast.optResult;
                     if(ImGui::BeginTable("Rare IDs",3,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg)) {
                        ImGui::TableSetupColumn("Rank");
                        ImGui::TableSetupColumn("ID");
                        ImGui::TableSetupColumn("Frequency");
                        ImGui::TableHeadersRow();
                        for(std::size_t uI=0;uI<3;++uI) {
                           auto const& aEntry=aLeast.arrTop[uI];
                           ImGui::TableNextRow();
                           ImGui::TableNextColumn();ImGui::Text("%zu",uI+1);
                           ImGui::TableNextColumn();ImGui::Text("%llu",static_cast<unsigned long long>(aEntry.uId));
                           ImGui::TableNextColumn();ImGui::Text("%llu",static_cast<unsigned long long>(aEntry.uCount));
                           }
                        ImGui::EndTable();
                        }
                     auto const strAnswer=std::format("{}",aLeast.uProduct);
                     auto const strFormula=std::format("{} x {} x {} = {}",
                        aLeast.arrTop[0].uId,aLeast.arrTop[1].uId,aLeast.arrTop[2].uId,strAnswer);
                     ImGui::SeparatorText("Part Two answer");
                     ImGui::TextWrapped("%s",strFormula.c_str());
                     ImGui::TextColored(ImVec4{0.25F,0.9F,0.65F,1.0F},"%s",strAnswer.c_str());
                     if(ImGui::Button("Copy Part Two answer")) ImGui::SetClipboardText(strAnswer.c_str());
                     }
                  else ImGui::TextWrapped("Part Two unavailable: %s",aRun->aLeast.strError.c_str());
                  ImGui::EndTabItem();
                  }
               if(ImGui::BeginTabItem("Performance")) {
                  ImGui::Checkbox("Full ranking timing",&bFullTiming);
                  auto const& arrTimes=bFullTiming?aRun->arrFull:aRun->arrCompute;
                  double const flMax=*std::ranges::max_element(arrTimes);
                  auto const uBest=static_cast<std::size_t>(std::ranges::min_element(arrTimes)-arrTimes.begin());
                  ImGui::Text("Fastest: %s | %.6f ms",arrStrategies[uBest].second.data(),arrTimes[uBest]);
                  if(ImGui::BeginTable("Strategy timings",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerV)) {
                     ImGui::TableSetupColumn("Strategy");
                     ImGui::TableSetupColumn("Median (ms)");
                     ImGui::TableSetupColumn("Relative runtime");
                     ImGui::TableSetupColumn("Speedup");
                     ImGui::TableSetupColumn("M records/s");
                     ImGui::TableHeadersRow();
                     for(std::size_t uI=0;uI<arrStrategies.size();++uI) {
                        ImGui::TableNextRow();ImGui::TableNextColumn();
                        ImGui::TextUnformatted(arrStrategies[uI].second.data());
                        ImGui::TableNextColumn();ImGui::Text("%.6f",arrTimes[uI]);
                        ImGui::TableNextColumn();
                        ImGui::ProgressBar(flMax>0?static_cast<float>(arrTimes[uI]/flMax):0.0F,{-1,0},"");
                        ImGui::TableNextColumn();
                        if(arrTimes[uI]>0) ImGui::Text("%.2fx",arrTimes[0]/arrTimes[uI]);
                        else ImGui::TextUnformatted("n/a");
                        ImGui::TableNextColumn();
                        if(arrTimes[uI]>0) ImGui::Text("%.3f",static_cast<double>(aRun->uLines)/(1000.0*arrTimes[uI]));
                        else ImGui::TextUnformatted("n/a");
                        }
                     ImGui::EndTable();
                     }
                  ImGui::TextWrapped("Interactive wall-clock medians, not Google Benchmark results. "
                     "Rendering continues while analysis runs; use the console benchmark for controlled measurements.");
                  ImGui::EndTabItem();
                  }
               if(ImGui::BeginTabItem("Frequency distribution")) {
            if(ImPlot::BeginPlot("Frequency ranking",{-1,340})) {
               ImPlot::SetupAxes("Rank (zero-based)","Frequency");
               ImPlot::PlotBars("Top three",aRun->arrTop.data(),static_cast<int>(aRun->uVisible),0.8);
               ImPlot::PlotBars("Other categories",aRun->arrRest.data(),static_cast<int>(aRun->uVisible),0.8);
               ImPlot::EndPlot();
               }
            if(ImGui::BeginTable("Exact counts",2,ImGuiTableFlags_ScrollY|ImGuiTableFlags_RowBg,{0,180})) {
               ImGui::TableSetupColumn("ID"); ImGui::TableSetupColumn("Count"); ImGui::TableHeadersRow();
               ImGuiListClipper aClipper;
               auto const uRows=std::min<std::size_t>(aResult.vecRanked.size(),static_cast<std::size_t>(INT_MAX));
               aClipper.Begin(static_cast<int>(uRows));
               while(aClipper.Step()) for(int i=aClipper.DisplayStart;i<aClipper.DisplayEnd;++i) {
                  auto const& a=aResult.vecRanked[static_cast<std::size_t>(i)];
                  ImGui::TableNextRow(); ImGui::TableNextColumn();
                  ImGui::Text("%llu",static_cast<unsigned long long>(a.uId));
                  ImGui::TableNextColumn(); ImGui::Text("%llu",static_cast<unsigned long long>(a.uCount));
                  }
               ImGui::EndTable();
               }
                  ImGui::EndTabItem();
                  }
               ImGui::EndTabBar();
               }
            }
         bool const bAbout=aApp.TakeAboutRequest();
         ImGui::End();
         aoc::about::DrawImGui(bAbout,"Frequency Lab / Day 1",aoc::about::arrDay1,"https://adventofcode.com/2026/day/1");
         aApp.EndFrame();
         }
      return 0;
      }
   catch(std::exception const& aError) { std::cerr << aError.what() << '\n'; return 2; }
   }
