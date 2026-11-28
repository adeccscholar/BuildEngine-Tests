#pragma once

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <ranges>
#include <utility>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace adecc::graphics {

/**
\brief Describes a reproducible DirectX Prism Gallium/GPU comparison case.
\details Each run is a fresh, supervised BCC64X console process. The Vulkan
   device is selected through a verified ICD filter by the child executable.
*/
struct PrismBenchmarkCase final {
   std::wstring_view wszId;
   std::wstring_view wszBackend;
   std::wstring_view wszAdapter;
   std::wstring_view wszIcd;
   DWORD uTimeoutMilliseconds;
};

/**
\brief Owns a Windows handle with deterministic cleanup.
\details Used for the child process, its log file and its kill-on-close job.
*/
class PrismHandle final {
   HANDLE hHandle {nullptr};
public:
   explicit PrismHandle(HANDLE const hValue=nullptr) noexcept:hHandle(hValue) {}
   PrismHandle(PrismHandle const&)=delete;
   PrismHandle& operator=(PrismHandle const&)=delete;
   ~PrismHandle() noexcept {
      if(hHandle && hHandle!=INVALID_HANDLE_VALUE)
         CloseHandle(hHandle);
   }
   [[nodiscard]] HANDLE Get() const noexcept { return hHandle; }
};

/**
\brief Captures exactly one trial including its raw evidence paths.
\details No missing measurement is replaced with zero or inferred from a
   different backend. The CSV row retains FAIL and TIMEOUT outcomes.
*/
struct PrismBenchmarkResult final {
   std::string strCase;
   std::string strProfile;
   unsigned uTrial {};
   std::string strStatus {"FAIL"};
   DWORD uExitCode {125};
   std::string strSamples;
   std::string strMean;
   std::string strMedian;
   std::string strP95;
   std::string strMinimum;
   std::string strMaximum;
   std::string strWallSeconds;
   std::string strFrames;
   std::string strFps;
   std::string strGpuSamples;
   std::string strGpuMean;
   std::string strGpuMedian;
   std::string strGpuP95;
   std::string strRenderer;
   std::string strReason;
   std::string strRelativeLog;
};

/**
\brief Extracts a pipe-delimited benchmark field without parsing renderer bars.
\details The renderer is the final field and may contain arbitrary vertical
   bars from GL_VENDOR/GL_RENDERER/GL_VERSION. Other keys end at the next bar.
\param svResult One complete SHOWCASE|BENCHMARK|PASS diagnostic line.
\param svKey Field key excluding delimiters.
\returns Field content or an empty string if absent.
\throw std::bad_alloc On allocation failure.
*/
[[nodiscard]] inline std::string PrismField(std::string_view const svResult,
   std::string_view const svKey) {
   std::string const strNeedle=std::format("|{}=",svKey);
   std::size_t const uStart=svResult.find(strNeedle);
   if(uStart==std::string_view::npos)
      return {};
   std::size_t const uFirst=uStart+strNeedle.size();
   if(svKey=="renderer")
      return std::string {svResult.substr(uFirst)};
   std::size_t const uLast=svResult.find('|',uFirst);
   return std::string {svResult.substr(uFirst,
      uLast==std::string_view::npos?uLast:uLast-uFirst)};
}

/**
\brief Encodes arbitrary diagnostic strings as one RFC 4180 CSV field.
\details Quotes are escaped, and original text is retained.
\param svField Unescaped CSV field text.
\returns Quoted CSV field.
\throw std::bad_alloc On allocation failure.
*/
[[nodiscard]] inline std::string PrismCsvField(
   std::string_view const svField) {
   std::string strQuoted {"\""};
   for(char const ch : svField) {
      if(ch=='"')
         strQuoted+="\"\"";
      else if(ch=='\r'||ch=='\n')
         strQuoted+=' ';
      else
         strQuoted+=ch;
   }
   strQuoted+='"';
   return strQuoted;
}

/**
\brief Returns the actual executable filename from the Windows process.
\details No system PATH search is permitted for the benchmark executable.
\returns Full executable path.
\throw std::runtime_error If the system cannot resolve the executable.
*/
[[nodiscard]] inline std::filesystem::path PrismExecutable() {
   std::array<wchar_t,32768> arrPath {};
   DWORD const uLength=GetModuleFileNameW(nullptr,arrPath.data(),
      static_cast<DWORD>(arrPath.size()));
   if(!uLength||uLength>=arrPath.size())
      throw std::runtime_error {std::format(
         "Benchmark executable path unavailable (Win32 error {})",
         GetLastError())};
   return std::filesystem::path {
      std::wstring {arrPath.data(),uLength}};
}

/**
\brief Reads child diagnostic evidence and rejects missing measurement fields.
\details The exit code and exact BENCHMARK PASS marker must both succeed;
   otherwise the run cannot contribute to statistical comparisons.
\param theLog Path to the child diagnostic log.
\param aResult Mutable record for this specific trial.
\returns Nothing.
\throw std::ios_base::failure Only if exceptions are explicitly enabled.
*/
inline void PrismReadResult(std::filesystem::path const& theLog,
   PrismBenchmarkResult& aResult) {
   std::ifstream aInput {theLog};
   std::string strLine;
   std::string strLast;
   std::string strBenchmark;
   while(std::getline(aInput,strLine)) {
      if(!strLine.empty())
         strLast=strLine;
      if(strLine.starts_with("SHOWCASE|BENCHMARK|PASS|") ||
         strLine.starts_with("SHOWCASE|BENCHMARK|FAIL|"))
         strBenchmark=strLine;
   }
   aResult.strRelativeLog=theLog.parent_path().filename().string()+
      "/directx-prism-diagnostic.log";
   if(aResult.uExitCode!=0) {
      if(aResult.uExitCode==124)
         aResult.strReason="driver call timed out";
      else if(aResult.strReason.empty())
         aResult.strReason=strLast.empty()?
            std::format("child process exited with {}",aResult.uExitCode):strLast;
      return;
   }
   if(!strBenchmark.starts_with("SHOWCASE|BENCHMARK|PASS|")) {
      aResult.strReason=strBenchmark.empty()?
         "no complete GPU benchmark result":strBenchmark;
      return;
   }
   aResult.strProfile=PrismField(strBenchmark,"profile");
   aResult.strSamples=PrismField(strBenchmark,"samples");
   aResult.strMean=PrismField(strBenchmark,"mean_ms");
   aResult.strMedian=PrismField(strBenchmark,"median_ms");
   aResult.strP95=PrismField(strBenchmark,"p95_ms");
   aResult.strMinimum=PrismField(strBenchmark,"min_ms");
   aResult.strMaximum=PrismField(strBenchmark,"max_ms");
   aResult.strWallSeconds=PrismField(strBenchmark,"wall_seconds");
   aResult.strFrames=PrismField(strBenchmark,"frames");
   aResult.strFps=PrismField(strBenchmark,"fps");
   aResult.strGpuSamples=PrismField(strBenchmark,"gpu_samples");
   aResult.strGpuMean=PrismField(strBenchmark,"gpu_mean_ms");
   aResult.strGpuMedian=PrismField(strBenchmark,"gpu_median_ms");
   aResult.strGpuP95=PrismField(strBenchmark,"gpu_p95_ms");
   aResult.strRenderer=PrismField(strBenchmark,"renderer");
   std::string const strExpectedSamples=aResult.strProfile=="quick"?"40":
      aResult.strProfile=="full"?"200":"";
   if(strExpectedSamples.empty()||aResult.strSamples!=strExpectedSamples ||
      aResult.strMean.empty() ||
      aResult.strMedian.empty() || aResult.strP95.empty() ||
      aResult.strRenderer.empty()) {
      aResult.strReason="incomplete or noncanonical benchmark sample set";
      return;
   }
   aResult.strStatus="PASS";
   aResult.strReason="Completed Google Benchmark synchronized wall-time samples";
}

/**
\brief Executes one deterministic benchmark trial as an isolated Win32 child.
\details Uses the existing CLI executable with the private isolated-child
   marker, so no second supervisor is spawned. A Windows Job Object kills
   the child on timeout or supervisor destruction. Console and diagnostic
   evidence are written into a trial-specific directory.
\param theCase Selected backend and GPU.
\param uTrial Zero-based repetition.
\param theRoot Dedicated benchmark-suite output root.
\returns Complete trial status and parsed evidence.
\throw std::runtime_error On filesystem or Win32 setup errors.
*/
[[nodiscard]] inline PrismBenchmarkResult PrismRunOne(
   PrismBenchmarkCase const& theCase,unsigned const uTrial,
   std::filesystem::path const& theRoot,std::string_view const svProfile) {
   PrismBenchmarkResult aResult;
   aResult.strCase=std::string {
      theCase.wszId.begin(),theCase.wszId.end()};
   aResult.uTrial=uTrial+1;
   aResult.strProfile=std::string {svProfile};

   std::filesystem::path const theCaseDir=theRoot/
      (std::wstring {theCase.wszId}+L"-"+std::to_wstring(uTrial+1));
   std::filesystem::create_directories(theCaseDir);
   std::filesystem::path const theConsole=theCaseDir/L"console.log";
   std::filesystem::path const theDiagnostic=
      theCaseDir/L"directx-prism-diagnostic.log";
   SECURITY_ATTRIBUTES theSecurity {};
   theSecurity.nLength=sizeof(theSecurity);
   theSecurity.bInheritHandle=TRUE;
   PrismHandle const theOutput {CreateFileW(theConsole.c_str(),
      GENERIC_WRITE,FILE_SHARE_READ,&theSecurity,CREATE_ALWAYS,
      FILE_ATTRIBUTE_NORMAL,nullptr)};
   if(theOutput.Get()==INVALID_HANDLE_VALUE)
      throw std::runtime_error {std::format(
         "Cannot create benchmark console log (Win32 error {})",
         GetLastError())};

   std::filesystem::path const theExecutable=PrismExecutable();
   std::wstring strExecutable=theExecutable.wstring();
   std::wstring strCommand=L"\""+strExecutable+
      L"\" --benchmark-gl --isolated-child --mesa-backend=";
   strCommand+=theCase.wszBackend;
   strCommand+=L" --mesa-adapter=";
   strCommand+=theCase.wszAdapter;
   strCommand+=L" --benchmark-profile=";
   strCommand+=std::wstring {svProfile.begin(),svProfile.end()};
   if(!theCase.wszIcd.empty()) {
      strCommand+=L" --zink-icd=";
      strCommand+=theCase.wszIcd;
   }

   PrismHandle const theJob {CreateJobObjectW(nullptr,nullptr)};
   if(!theJob.Get())
      throw std::runtime_error {"CreateJobObjectW failed"};
   JOBOBJECT_EXTENDED_LIMIT_INFORMATION theJobInfo {};
   theJobInfo.BasicLimitInformation.LimitFlags=
      JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
   if(!SetInformationJobObject(theJob.Get(),
      JobObjectExtendedLimitInformation,&theJobInfo,sizeof(theJobInfo)))
      throw std::runtime_error {"SetInformationJobObject failed"};

   STARTUPINFOW theStartup {};
   theStartup.cb=sizeof(theStartup);
   theStartup.dwFlags=STARTF_USESTDHANDLES;
   theStartup.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
   theStartup.hStdOutput=theOutput.Get();
   theStartup.hStdError=theOutput.Get();
   PROCESS_INFORMATION theChild {};
   std::wstring const strWorkingDirectory=theCaseDir.wstring();
   std::fprintf(stderr,
      "BENCH_SUITE|START|case=%s trial=%u timeout_ms=%lu\n",
      aResult.strCase.c_str(),aResult.uTrial,
      static_cast<unsigned long>(theCase.uTimeoutMilliseconds));
   std::fflush(stderr);
   if(!CreateProcessW(strExecutable.c_str(),strCommand.data(),
      nullptr,nullptr,TRUE,CREATE_SUSPENDED,nullptr,
      strWorkingDirectory.c_str(),&theStartup,&theChild)) {
      aResult.strReason=std::format("CreateProcessW error {}",GetLastError());
      PrismReadResult(theDiagnostic,aResult);
      return aResult;
   }
   PrismHandle const theProcess {theChild.hProcess};
   PrismHandle const theThread {theChild.hThread};
   if(!AssignProcessToJobObject(theJob.Get(),theProcess.Get())) {
      aResult.strReason=std::format(
         "AssignProcessToJobObject error {}",GetLastError());
      TerminateProcess(theProcess.Get(),125U);
      WaitForSingleObject(theProcess.Get(),3000U);
      return aResult;
   }
   if(ResumeThread(theThread.Get())==static_cast<DWORD>(-1)) {
      aResult.strReason=std::format("ResumeThread error {}",GetLastError());
      TerminateJobObject(theJob.Get(),125U);
      WaitForSingleObject(theProcess.Get(),3000U);
      return aResult;
   }

   DWORD uWait=WAIT_TIMEOUT;
   DWORD uElapsed {};
   std::string strLastStage;
   while(uElapsed<theCase.uTimeoutMilliseconds) {
      DWORD const uSlice=std::min<DWORD>(
         2000UL,theCase.uTimeoutMilliseconds-uElapsed);
      uWait=WaitForSingleObject(theProcess.Get(),uSlice);
      if(uWait!=WAIT_TIMEOUT)
         break;
      uElapsed+=uSlice;
      std::ifstream aProgress {theDiagnostic};
      std::string strCurrent;
      std::string strLine;
      while(std::getline(aProgress,strLine))
         if(!strLine.empty()) strCurrent=strLine;
      if(strCurrent!=strLastStage && !strCurrent.empty()) {
         strLastStage=strCurrent;
         std::fprintf(stderr,"BENCH_SUITE|PROGRESS|case=%s trial=%u %s\n",
            aResult.strCase.c_str(),aResult.uTrial,strCurrent.c_str());
         std::fflush(stderr);
      }
      else if(uElapsed%10000UL==0) {
         std::fprintf(stderr,
            "BENCH_SUITE|HEARTBEAT|case=%s trial=%u elapsed_ms=%lu last=%s\n",
            aResult.strCase.c_str(),aResult.uTrial,
            static_cast<unsigned long>(uElapsed),strLastStage.c_str());
         std::fflush(stderr);
      }
   }
   if(uWait==WAIT_TIMEOUT) {
      aResult.uExitCode=124;
      aResult.strStatus="TIMEOUT";
      TerminateJobObject(theJob.Get(),124U);
      (void)WaitForSingleObject(theProcess.Get(),3000U);
      PrismReadResult(theDiagnostic,aResult);
      return aResult;
   }
   if(uWait!=WAIT_OBJECT_0) {
      aResult.strReason=std::format(
         "WaitForSingleObject error {}",GetLastError());
      TerminateJobObject(theJob.Get(),125U);
      (void)WaitForSingleObject(theProcess.Get(),3000U);
      return aResult;
   }
   if(!GetExitCodeProcess(theProcess.Get(),&aResult.uExitCode)) {
      aResult.strReason=std::format(
         "GetExitCodeProcess error {}",GetLastError());
      return aResult;
   }
   PrismReadResult(theDiagnostic,aResult);
   return aResult;
}

/**
\brief Computes the median of a finite, nonempty collection.
\details Copies and sorts values for robust multi-trial aggregation.
\param vecValues Collected PASS-only trial measurements.
\returns Median or NaN if the collection is empty.
\throw std::bad_alloc On allocation failure.
*/
[[nodiscard]] inline double PrismMedian(std::vector<double> vecValues) {
   if(vecValues.empty())
      return 0.0;
   std::ranges::sort(vecValues);
   std::size_t const uMiddle=vecValues.size()/2;
   return vecValues.size()%2?vecValues[uMiddle]:
      (vecValues[uMiddle-1]+vecValues[uMiddle])*0.5;
}

/**
\brief Runs the complete common-scene Mesa comparison suite.
\details Five backend/GPU combinations are attempted sequentially in
   separate processes: Softpipe CPU, D3D12 Intel/NVIDIA and Zink
   NVIDIA/Intel. The known Intel Zink WGL hang has a 45-second limit.
   All outcomes are retained; only PASS runs can contribute statistics.
   The default is one trial per combination; increase to three for a stable
   final comparison. No Python, scripts, nonmanaged DLLs or extra toolchains.
\param uTrials Number of repetitions per case (1..10).
\returns Zero when every case passes, one for any failed or timed-out case.
\throw std::runtime_error For invalid trials, filesystem or native failures.
*/
/**
\brief Checks whether one benchmark case belongs to a requested suite subset.
\details Filtering does not alter shader parameters, trial count, or timing.
\param theCase Named backend/GPU combination.
\param svCases One of all, hardware, stable-hardware, cpu.
\returns True only when the case belongs to the selected subset.
\throw Nothing.
*/
[[nodiscard]] inline bool PrismCaseSelected(
   PrismBenchmarkCase const& theCase,std::string_view const svCases) noexcept {
   bool const bCpu=theCase.wszBackend==L"softpipe";
   if(svCases=="all") return true;
   if(svCases=="hardware") return !bCpu;
   if(svCases=="stable-hardware")
      return theCase.wszId==L"d3d12-intel" ||
         theCase.wszId==L"d3d12-nvidia" ||
         theCase.wszId==L"zink-nvidia";
   return svCases=="cpu" && bCpu;
}

/**
\brief Runs a reproducible Google Benchmark suite for selected backends.
\details Selected cases use identical shader, profile and timing contract;
   unselected cases are omitted from the CSV and aggregate, not marked FAIL.
\param uTrials Number of repetitions per selected case.
\param svProfile quick or full fixed workload.
\param svCases all, hardware, stable-hardware or cpu, without changing
   individual workloads. stable-hardware excludes the currently blocked Intel
   Zink path but does not reclassify it as a working benchmark.
\returns Zero when all selected cases passed.
\throw std::invalid_argument On an unsupported selection or count.
\throw std::runtime_error On native or filesystem setup errors.
*/
[[nodiscard]] inline int RunPrismBenchmarkSuite(unsigned const uTrials,
   std::string_view const svProfile,std::string_view const svCases) {
   if(svCases!="all"&&svCases!="hardware"&&
      svCases!="stable-hardware"&&svCases!="cpu")
      throw std::invalid_argument {
         "Benchmark case selector must be all, hardware, stable-hardware or cpu"};
   if(svProfile!="quick"&&svProfile!="full")
      throw std::invalid_argument {"Benchmark profile must be quick or full"};
   if(uTrials<1||uTrials>10)
      throw std::invalid_argument {"Benchmark trials must be 1..10"};
   static constexpr std::array<PrismBenchmarkCase,5> arrCases {{
      {L"d3d12-intel",L"d3d12",L"intel",L"",120000UL},
      {L"d3d12-nvidia",L"d3d12",L"nvidia",L"",120000UL},
      {L"zink-nvidia",L"zink",L"auto",L"nvidia",120000UL},
      {L"zink-intel",L"zink",L"auto",L"intel",30000UL},
      {L"softpipe-cpu",L"softpipe",L"auto",L"",60000UL}
   }};
   SYSTEMTIME theUtc {};
   GetSystemTime(&theUtc);
   std::wstring const strRunId=std::format(
      L"{:04}{:02}{:02}T{:02}{:02}{:02}Z-{}",
      theUtc.wYear,theUtc.wMonth,theUtc.wDay,theUtc.wHour,
      theUtc.wMinute,theUtc.wSecond,GetCurrentProcessId());
   std::filesystem::path const theRoot=
      std::filesystem::current_path()/L"benchmark-results"/strRunId;
   std::filesystem::create_directories(theRoot);
   std::ofstream aCsv {theRoot/L"results.csv",std::ios::trunc};
   aCsv<<"case,profile,trial,status,exit_code,samples,mean_wall_ms,"
      "median_wall_ms,p95_wall_ms,min_wall_ms,max_wall_ms,"
      "wall_seconds,frames,wall_fps,gpu_samples,gpu_mean_ms,"
      "gpu_median_ms,gpu_p95_ms,renderer,reason,diagnostic_log,google_json,wall_samples_csv,gpu_samples_csv\n";
   std::vector<PrismBenchmarkResult> vecResults;
   vecResults.reserve(arrCases.size()*uTrials);
   for(PrismBenchmarkCase const& theCase : arrCases) {
      if(!PrismCaseSelected(theCase,svCases)) continue;
      for(unsigned uTrial=0;uTrial<uTrials;++uTrial) {
         PrismBenchmarkResult aResult=PrismRunOne(
            theCase,uTrial,theRoot,svProfile);
         std::fprintf(stderr,
            "BENCH_SUITE|RESULT|case=%s trial=%u status=%s "
            "exit=%lu median_ms=%s p95_ms=%s\n",
            aResult.strCase.c_str(),aResult.uTrial,
            aResult.strStatus.c_str(),
            static_cast<unsigned long>(aResult.uExitCode),
            aResult.strMedian.c_str(),aResult.strP95.c_str());
         std::fflush(stderr);
         std::array<std::string,24> const arrFields {
            aResult.strCase,aResult.strProfile,
            std::to_string(aResult.uTrial),
            aResult.strStatus,std::to_string(aResult.uExitCode),
            aResult.strSamples,aResult.strMean,aResult.strMedian,
            aResult.strP95,aResult.strMinimum,aResult.strMaximum,
            aResult.strWallSeconds,aResult.strFrames,aResult.strFps,
            aResult.strGpuSamples,aResult.strGpuMean,
            aResult.strGpuMedian,aResult.strGpuP95,
            aResult.strRenderer,aResult.strReason,aResult.strRelativeLog,
            aResult.strRelativeLog.substr(0,
               aResult.strRelativeLog.find_last_of('/')+1)+"google-benchmark.json",
            aResult.strRelativeLog.substr(0,
               aResult.strRelativeLog.find_last_of('/')+1)+"wall-samples.csv",
            aResult.strRelativeLog.substr(0,
               aResult.strRelativeLog.find_last_of('/')+1)+"gpu-samples.csv"
         };
         for(std::size_t uField=0;uField<arrFields.size();++uField) {
            if(uField) aCsv<<',';
            aCsv<<PrismCsvField(arrFields[uField]);
         }
         aCsv<<'\n';
         aCsv.flush();
         vecResults.push_back(std::move(aResult));
      }
   }
   aCsv.flush();

   std::ofstream aSummary {theRoot/L"comparison.csv",std::ios::trunc};
   aSummary<<"case,profile,trials,pass,median_of_medians_wall_ms,"
      "median_p95_wall_ms,comparison_status\n";
   bool bAllPassed=true;
   for(PrismBenchmarkCase const& theCase : arrCases) {
      if(!PrismCaseSelected(theCase,svCases)) continue;
      std::string const strCase {
         theCase.wszId.begin(),theCase.wszId.end()};
      std::vector<double> vecMedians;
      std::vector<double> vecP95;
      for(PrismBenchmarkResult const& theResult : vecResults) {
         if(theResult.strCase!=strCase)
            continue;
         if(theResult.strStatus=="PASS") {
            vecMedians.push_back(std::stod(theResult.strMedian));
            vecP95.push_back(std::stod(theResult.strP95));
         }
      }
      bool const bComplete=vecMedians.size()==uTrials;
      bAllPassed=bAllPassed && bComplete;
      aSummary<<PrismCsvField(strCase)<<','<<PrismCsvField(svProfile)<<','
         <<uTrials<<','
         <<vecMedians.size()<<',';
      if(bComplete) {
         aSummary<<std::format("{:.6f},{:.6f},PASS",
            PrismMedian(vecMedians),PrismMedian(vecP95));
      }
      else {
         aSummary<<",,INCOMPLETE";
      }
      aSummary<<'\n';
   }
   aSummary.flush();
   std::string const strRootText=theRoot.string();
   std::fprintf(stderr,
      "BENCH_SUITE|RESULT|%s|cases=%.*s|profile=%.*s|folder=%s\n",
      bAllPassed?"PASS":"INCOMPLETE",
      static_cast<int>(svCases.size()),svCases.data(),
      static_cast<int>(svProfile.size()),svProfile.data(),
      strRootText.c_str());
   std::fflush(stderr);
   return bAllPassed?0:1;
}

} // namespace adecc::graphics
