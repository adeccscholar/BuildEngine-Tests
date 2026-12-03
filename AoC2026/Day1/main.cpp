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
#include <charconv>
#include <iostream>
#include <limits>
#include <algorithm>

namespace {
   // Independently constructed synthetic fixture: 4 distinct IDs, 14 records.
   constexpr std::array<std::string_view,14> arrSynthetic{
      "101","203","307","101","409","203","101",
      "307","203","101","307","203","101","101"};
   using namespace aoc::day1;
   struct Run {
      Result aResult;
      double flStandard {},flParallel {},flIndexed {};
      std::size_t uBytes {},uRepeats {1};
      std::size_t uLines {};
      Frequency uOther {};
      std::array<double,64> arrTop{},arrRest{};
      std::size_t uVisible {};
      };
   std::string MakeSynthetic(std::size_t uRecords) {
      if(uRecords<14) throw std::invalid_argument("At least 14 synthetic records required");
      std::string strText;
      if(uRecords>strText.max_size()/22) throw std::length_error("Synthetic input too large");
      strText.reserve(uRecords*12);
      // Three deliberately dominant categories; independent deterministic tail.
      for(std::size_t uI=0;uI<uRecords;++uI) {
         auto const uSlot=uI%10;
         auto const uId=uSlot<4 ? 101u : uSlot<7 ? 203u : uSlot<9 ? 307u :
            1000u+((uI/10)%4096u);
         char arrDigits[32];
         auto const [pEnd,aError]=std::to_chars(arrDigits,arrDigits+sizeof(arrDigits),uId);
         if(aError!=std::errc{}) throw std::logic_error("Synthetic conversion failed");
         strText.append(arrDigits,pEnd);
         strText.push_back('\n');
         }
      return strText;
      }

   std::string FixtureText() {
      std::string strText;
      for(auto svLine:arrSynthetic) {
         strText.append(svLine);
         strText.push_back('\n');
         }
      return strText;
      }

   Run Calculate(std::string_view svText,std::size_t uRepeats=1) {
      if(!uRepeats) throw std::invalid_argument("Zero repetitions");
      // The reference and indexed solver include line-index construction.
      auto MakeLines=[&]() {
         std::vector<std::string_view> vecLines;
         adecc::domain::ForEachLine(svText,[&](std::string_view svLine) {
            vecLines.push_back(svLine);
            });
         return vecLines;
         };
      auto Standard=[&]() {return SolveStandard(MakeLines());};
      auto Indexed=[&]() {return SolveParallel(MakeLines());};
      auto Blocks=[&]() {return SolveBlocks(svText);};
      // Untimed warm-up and correctness checks for all three paths.
      auto aReference=Standard();
      if(Indexed()!=aReference || Blocks()!=aReference)
         throw std::logic_error("Solver disagreement");
      std::array<std::vector<double>,3> arrTimes;
      for(auto& vecTimes:arrTimes) vecTimes.reserve(uRepeats);
      for(std::size_t uI=0;uI<uRepeats;++uI) {
         // Rotate order to avoid a fixed first/last solver advantage.
         for(std::size_t uJ=0;uJ<3;++uJ) {
            auto const uMode=(uI+uJ)%3;
            auto [aResult,flTime]=aoc::Measure([&]() -> Result {
               switch(uMode) {
                  case 0:return Standard();
                  case 1:return Indexed();
                  default:return Blocks();
                  }
               });
            if(aResult!=aReference) throw std::logic_error("Solver disagreement");
            arrTimes[uMode].push_back(flTime);
            }
         }
      auto Median=[](std::vector<double>& vecTimes) -> double {
         std::ranges::sort(vecTimes);
         auto const uMid=vecTimes.size()/2;
         return vecTimes.size()%2 ? vecTimes[uMid] : (vecTimes[uMid-1]+vecTimes[uMid])/2;
         };
      Run aRun;
      aRun.aResult=std::move(aReference);
      aRun.flStandard=Median(arrTimes[0]);
      aRun.flIndexed=Median(arrTimes[1]);
      aRun.flParallel=Median(arrTimes[2]);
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
      auto const strText=FixtureText();
      auto const aRun=Calculate(strText);
      if(SolveBlocks(strText,1)!=aRun.aResult || SolveBlocks(strText,7)!=aRun.aResult) return false;
      std::string strCRLF;
      for(auto svLine:arrSynthetic) {strCRLF.append(svLine);strCRLF.append("\r\n");}
      if(SolveBlocks(strCRLF,5)!=aRun.aResult) return false;
      strCRLF.resize(strCRLF.size()-2);
      if(SolveBlocks(strCRLF,5)!=aRun.aResult) return false;
      auto const strLarge=MakeSynthetic(500000);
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
      auto Start=[&](std::string strPath,bool bStress=false) {
         strError.clear();
         aJob=std::async(std::launch::async,[strPath=std::move(strPath),bStress,uRecords=static_cast<std::size_t>(iSyntheticRecords),uRepeats=static_cast<std::size_t>(iRepeats)] {
            if(bStress) {auto const strText=MakeSynthetic(uRecords);return Calculate(strText,uRepeats);}
            if(strPath.empty()) {auto const strText=FixtureText();return Calculate(strText,uRepeats);}
            aoc::Input aInput{std::filesystem::u8path(strPath)};
            return Calculate(aInput.Buffer(),uRepeats);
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
         ImGui::InputInt("Synthetic records",&iSyntheticRecords,100000,1000000);
         iSyntheticRecords=std::clamp(iSyntheticRecords,14,10000000);
         ImGui::InputInt("Repetitions",&iRepeats);
         iRepeats=std::clamp(iRepeats,1,30);
         if(ImGui::Button("Analyze file")) Start(arrPath.data());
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
            ImGui::Text("Median (%llu runs): Standard %.3f ms | Indexed %.3f ms | Text blocks %.3f ms",
               static_cast<unsigned long long>(aRun->uRepeats),aRun->flStandard,aRun->flIndexed,aRun->flParallel);
            ImGui::Text("Input bytes: %llu | File loading and rendering excluded",static_cast<unsigned long long>(aRun->uBytes));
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
   catch(std::exception const& aError) { std::cerr << aError.what() << '\n'; return 2; }
   }
