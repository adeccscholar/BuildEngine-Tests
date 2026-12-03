#include "../../graphics/common/GraphicsDllImports.h"
#include "../../graphics/common/NativeShowcase.h"
#include "../Common/Input.h"
#include "../Common/Measure.h"
#include "ParallelSolver.h"
#include <implot.h>
#include <array>
#include <climits>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace {
   // Independently constructed synthetic fixture: 4 distinct IDs, 14 records.
   constexpr std::array<std::string_view,14> arrSynthetic{
      "101","203","307","101","409","203","101",
      "307","203","101","307","203","101","101"};
   using namespace aoc::day1;
   struct Run {
      Result aResult;
      double flStandard {},flParallel {};
      std::size_t uLines {};
      Frequency uOther {};
      std::array<double,64> arrTop{},arrRest{};
      std::size_t uVisible {};
      };
   Run Calculate(std::span<std::string_view const> aLines) {
      auto [aReference,flReference]=aoc::Measure([&]{return SolveStandard(aLines);});
      auto [aParallel,flParallel]=aoc::Measure([&]{return SolveParallel(aLines);});
      if(aReference!=aParallel) throw std::logic_error("Solver disagreement");
      Run aRun{std::move(aParallel),flReference,flParallel,aLines.size()};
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
      auto const aRun=Calculate(arrSynthetic);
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
      auto Start=[&](std::string strPath) {
         strError.clear();
         aJob=std::async(std::launch::async,[strPath=std::move(strPath)] {
            if(strPath.empty()) return Calculate(arrSynthetic);
            aoc::Input aInput{std::filesystem::u8path(strPath)};
            return Calculate(aInput.Lines());
            });
         };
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
         if(ImGui::Button("Analyze file")) Start(arrPath.data());
         ImGui::SameLine();
         if(ImGui::Button("Synthetic data")) Start("");
         ImGui::EndDisabled();
         if(aJob.valid()) ImGui::TextUnformatted("Aggregating records...");
         if(!strError.empty()) ImGui::TextWrapped("%s",strError.c_str());
         if(aRun) {
            auto const& aResult=aRun->aResult;
            ImGui::Text("Records: %llu | Unique: %llu | Product: %llu",
               static_cast<unsigned long long>(aRun->uLines),
               static_cast<unsigned long long>(aResult.vecRanked.size()),
               static_cast<unsigned long long>(aResult.uProduct));
            ImGui::Text("Standard: %.3f ms | Boost + oneTBB: %.3f ms",aRun->flStandard,aRun->flParallel);
            ImGui::Text("Top 3: %llu / %llu / %llu | Records outside chart: %llu",
               static_cast<unsigned long long>(aResult.vecRanked[0].uId),
               static_cast<unsigned long long>(aResult.vecRanked[1].uId),
               static_cast<unsigned long long>(aResult.vecRanked[2].uId),
               static_cast<unsigned long long>(aRun->uOther));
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
            }
         ImGui::End();
         aApp.EndFrame();
         }
      return 0;
      }
   catch(std::exception const&) { return 2; }
   }
