#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <chrono>
#include <thread>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <stdexcept>
#include <vector>
#include <psapi.h>
#include <cstdint>
#include <algorithm>
#include <mutex>

namespace adecc::ai {
/** \brief Optional NVIDIA driver telemetry and cooperative thermal governor.
\details Polls all NVIDIA adapters conservatively, without assuming Vulkan
ordinals equal NVML indices. No driver power settings are changed.
\note CPU temperature is not available through this interface.
*/
class ResourceMonitor {
   using device_ty = void*;
   using init_ty = int (*)();
   using count_ty = int (*)(unsigned*);
   using handle_ty = int (*)(unsigned,device_ty*);
   using temp_ty = int (*)(device_ty,unsigned,unsigned*);
   using value_ty = int (*)(device_ty,unsigned*);
   struct ProcessorPower { ULONG Number, MaxMhz, CurrentMhz, MhzLimit, MaxIdleState, CurrentIdleState; };
   struct GpuMemory { unsigned long long total, free, used; };
   struct GpuUtilization { unsigned gpu, memory; };
   using power_info_ty = LONG (WINAPI*)(int,void*,ULONG,void*,ULONG);
   using process_info_ty = BOOL (WINAPI*)(HANDLE,PROCESS_MEMORY_COUNTERS*,DWORD);
   using performance_info_ty = BOOL (WINAPI*)(PPERFORMANCE_INFORMATION,DWORD);
   using gpu_memory_ty = int (*)(device_ty,GpuMemory*);
   using gpu_util_ty = int (*)(device_ty,GpuUtilization*);
   HMODULE aPowerModule = nullptr, aPsapiModule = nullptr;
   power_info_ty pCpuPower = nullptr;
   process_info_ty pProcessInfo = nullptr;
   performance_info_ty pPerformance = nullptr;
   gpu_memory_ty pGpuMemory = nullptr;
   gpu_util_ty pGpuUtil = nullptr;
   std::uint64_t uPreviousIdle=0,uPreviousTotal=0,uPreviousProcess=0;
   bool bCpuBaseline=false;
   unsigned uSlowSeconds=0;
   std::chrono::steady_clock::time_point aCpuCooldown {}, aLastStatus {};
   HMODULE aModule = nullptr;
   init_ty pShutdown = nullptr;
   temp_ty pTemperature = nullptr;
   value_ty pPower = nullptr;
   value_ty pPState = nullptr;
   temp_ty pClock = nullptr;
   std::vector<device_ty> vecDevices;
   std::chrono::steady_clock::time_point aLast {};
   std::ofstream aLog;
   bool bPaused = false;
   unsigned uStop = 82, uResume = 74;
   template<typename fn_ty> fn_ty Symbol(char const* szName) {
      return reinterpret_cast<fn_ty>(GetProcAddress(aModule,szName));
      }
public:
   ResourceMonitor() {
      aPowerModule = LoadLibraryExW(L"powrprof.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      aPsapiModule = LoadLibraryExW(L"psapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      if(aPowerModule) pCpuPower = reinterpret_cast<power_info_ty>(GetProcAddress(aPowerModule,"CallNtPowerInformation"));
      if(aPsapiModule) {
         pProcessInfo = reinterpret_cast<process_info_ty>(GetProcAddress(aPsapiModule,"GetProcessMemoryInfo"));
         pPerformance = reinterpret_cast<performance_info_ty>(GetProcAddress(aPsapiModule,"GetPerformanceInfo"));
         }
      std::cerr << "[RESOURCE] CPU frequency telemetry: " << (pCpuPower?"available":"unavailable") << '\n';
      aModule = LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      if(!aModule) {
         wchar_t szProgramFiles[32768] {};
         auto const uLength = GetEnvironmentVariableW(L"ProgramW6432",szProgramFiles,32768);
         if(uLength && uLength < 32768) {
            auto const aPath = std::filesystem::path(szProgramFiles) / L"NVIDIA Corporation" / L"NVSMI" / L"nvml.dll";
            aModule = LoadLibraryExW(aPath.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            }
         }
      if(!aModule) { std::cerr << "[THERMAL] NVML unavailable; no GPU protection\n"; return; }
      auto const pInit = Symbol<init_ty>("nvmlInit_v2");
      auto const pCount = Symbol<count_ty>("nvmlDeviceGetCount_v2");
      auto const pHandle = Symbol<handle_ty>("nvmlDeviceGetHandleByIndex_v2");
      pTemperature = Symbol<temp_ty>("nvmlDeviceGetTemperature");
      pPower = Symbol<value_ty>("nvmlDeviceGetPowerUsage");
      pPState = Symbol<value_ty>("nvmlDeviceGetPerformanceState");
      pClock = Symbol<temp_ty>("nvmlDeviceGetClockInfo");
      pGpuMemory = Symbol<gpu_memory_ty>("nvmlDeviceGetMemoryInfo");
      pGpuUtil = Symbol<gpu_util_ty>("nvmlDeviceGetUtilizationRates");
      if(!pInit || !pCount || !pHandle || !pTemperature || pInit() != 0) {
         std::cerr << "[THERMAL] NVML initialization failed\n"; return;
         }
      pShutdown = Symbol<init_ty>("nvmlShutdown");
      unsigned uCount = 0;
      if(pCount(&uCount) == 0)
         for(unsigned u = 0; u < uCount; ++u) {
            device_ty aDevice = nullptr;
            if(pHandle(u,&aDevice) == 0) vecDevices.push_back(aDevice);
            }
      std::cerr << "[THERMAL] NVIDIA adapters monitored: " << vecDevices.size() << '\n';
      }
   ~ResourceMonitor() {
      if(pShutdown) pShutdown();
      if(aModule) FreeLibrary(aModule);
      if(aPowerModule) FreeLibrary(aPowerModule);
      if(aPsapiModule) FreeLibrary(aPsapiModule);
      }
   ResourceMonitor(ResourceMonitor const&) = delete;
   ResourceMonitor& operator=(ResourceMonitor const&) = delete;
   void Configure(std::filesystem::path const& aPath,unsigned uHigh=82,unsigned uLow=74) {
      if(uLow >= uHigh || uHigh > 90) throw std::invalid_argument("Invalid thermal thresholds");
      uStop = uHigh; uResume = uLow;
      auto aNewPath = aPath.parent_path() / "resources-v2.csv";
      bool const bHeader = !std::filesystem::exists(aNewPath) || std::filesystem::file_size(aNewPath)==0;
      aLog.open(aNewPath,std::ios::app);
      if(!aLog) throw std::runtime_error("Cannot open resource log");
      if(bHeader) aLog << "unix_ms,cpu_percent,process_cpu_percent,cpu_mean_mhz,cpu_min_mhz,cpu_mean_limit_mhz,ram_total,ram_available,process_working_set,process_private,commit_total,commit_limit,gpu_index,gpu_temp_c,gpu_power_mw,gpu_clock_mhz,gpu_used_bytes,gpu_total_bytes,gpu_percent,gpu_paused,cpu_cooldown\n";
      }
   void Checkpoint() {
      static std::mutex aMutex;
      std::lock_guard aLock(aMutex);
      using namespace std::chrono;
      do {
         auto const aNow = steady_clock::now();
         if(!bPaused && aNow >= aCpuCooldown && aNow-aLast < seconds(1)) return;
         aLast = aNow;
         auto ToTicks = [](FILETIME const& a) {
            return (static_cast<std::uint64_t>(a.dwHighDateTime)<<32) | a.dwLowDateTime;
            };
         FILETIME aIdle{},aKernel{},aUser{},aCreation{},aExit{},aProcKernel{},aProcUser{};
         double flCpu=-1,flProcess=-1;
         if(GetSystemTimes(&aIdle,&aKernel,&aUser) &&
            GetProcessTimes(GetCurrentProcess(),&aCreation,&aExit,&aProcKernel,&aProcUser)) {
            auto const uIdle=ToTicks(aIdle),uTotal=ToTicks(aKernel)+ToTicks(aUser);
            auto const uProcess=ToTicks(aProcKernel)+ToTicks(aProcUser);
            if(bCpuBaseline && uTotal>uPreviousTotal && uIdle>=uPreviousIdle && uProcess>=uPreviousProcess) {
               auto const flDelta=static_cast<double>(uTotal-uPreviousTotal);
               flCpu=100.0*(1.0-static_cast<double>(uIdle-uPreviousIdle)/flDelta);
               flProcess=100.0*static_cast<double>(uProcess-uPreviousProcess)/flDelta;
               }
            uPreviousIdle=uIdle; uPreviousTotal=uTotal; uPreviousProcess=uProcess; bCpuBaseline=true;
            }
         SYSTEM_INFO aSystem{}; GetSystemInfo(&aSystem);
         long long iMean=-1,iMin=-1,iLimit=-1;
         std::vector<ProcessorPower> vecPower(aSystem.dwNumberOfProcessors);
         if(pCpuPower && !vecPower.empty() && pCpuPower(11,nullptr,0,vecPower.data(),
            static_cast<ULONG>(vecPower.size()*sizeof(ProcessorPower)))==0) {
            std::uint64_t uSum=0,uLimit=0; unsigned uMin=~0u,uCount=0;
            for(auto const& a : vecPower) if(a.CurrentMhz) {
               uSum+=a.CurrentMhz; uLimit+=a.MhzLimit;
               uMin=std::min(uMin,static_cast<unsigned>(a.CurrentMhz)); ++uCount;
               }
            if(uCount) { iMean=uSum/uCount; iMin=uMin; iLimit=uLimit/uCount; }
            }
         MEMORYSTATUSEX aMemory{}; aMemory.dwLength=sizeof(aMemory);
         bool const bMemory=GlobalMemoryStatusEx(&aMemory)!=0;
         PROCESS_MEMORY_COUNTERS_EX aProcess{}; aProcess.cb=sizeof(aProcess);
         bool const bProcess=pProcessInfo && pProcessInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&aProcess),sizeof(aProcess));
         PERFORMANCE_INFORMATION aPerf{}; aPerf.cb=sizeof(aPerf);
         bool const bPerf=pPerformance && pPerformance(&aPerf,sizeof(aPerf));
         auto Value=[](bool b,auto u)->long long { return b?static_cast<long long>(u):-1; };
         // Low clock alone is not evidence of throttling. Bound each cooldown
         // and permit a fresh workload observation before another pause.
         if(aNow>=aCpuCooldown) {
            if(iMean>0 && iMean<1000 && flCpu>=15 && flProcess>=3) ++uSlowSeconds;
            else uSlowSeconds=0;
            if(uSlowSeconds>=10) {
               aCpuCooldown=aNow+seconds(15); uSlowSeconds=0;
               std::cerr << "[RESOURCE] CPU cooldown: " << iMean << " MHz, load " << flCpu << "%\n";
               }
            }
         unsigned uMax=0,uValid=0;
         std::vector<std::string> vecGpuStatus;
         auto Log=[&](long long iGpu,long long iTemp,long long iPower,long long iClock,
                      long long iUsed,long long iTotal,long long iUtil) {
            if(!aLog) return;
            aLog << duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()
                 << ',' << flCpu << ',' << flProcess << ',' << iMean << ',' << iMin << ',' << iLimit
                 << ',' << Value(bMemory,aMemory.ullTotalPhys) << ',' << Value(bMemory,aMemory.ullAvailPhys)
                 << ',' << Value(bProcess,aProcess.WorkingSetSize) << ',' << Value(bProcess,aProcess.PrivateUsage)
                 << ',' << Value(bPerf,aPerf.CommitTotal*aPerf.PageSize) << ',' << Value(bPerf,aPerf.CommitLimit*aPerf.PageSize)
                 << ',' << iGpu << ',' << iTemp << ',' << iPower << ',' << iClock << ',' << iUsed << ',' << iTotal
                 << ',' << iUtil << ',' << bPaused << ',' << (aNow<aCpuCooldown) << '\n';
            };
         for(std::size_t u=0;u<vecDevices.size();++u) {
            auto aDevice=vecDevices[u];
            unsigned uTemp=0,uPower=0,uClock=0,uPState=0;
            bool const bPState=pPState && pPState(aDevice,&uPState)==0;
            GpuMemory aGpuMemory{}; GpuUtilization aUtil{};
            bool const bTemp=pTemperature && pTemperature(aDevice,0,&uTemp)==0;
            if(bTemp) { ++uValid; uMax=std::max(uMax,uTemp); }
            bool const bPower=pPower && pPower(aDevice,&uPower)==0;
            bool const bClock=pClock && pClock(aDevice,0,&uClock)==0;
            bool const bGpuMemory=pGpuMemory && pGpuMemory(aDevice,&aGpuMemory)==0;
            bool const bUtil=pGpuUtil && pGpuUtil(aDevice,&aUtil)==0;
            vecGpuStatus.push_back("GPU "+std::to_string(u)+": "+std::to_string(Value(bTemp,uTemp))+" C; load "+std::to_string(Value(bUtil,aUtil.gpu))+"%; memory activity "+std::to_string(Value(bUtil,aUtil.memory))+"%; VRAM "+std::to_string(Value(bGpuMemory,aGpuMemory.used/1048576))+"/"+std::to_string(Value(bGpuMemory,aGpuMemory.total/1048576))+" MiB; clock "+std::to_string(Value(bClock,uClock))+" MHz; power "+std::to_string(Value(bPower,uPower))+" mW; P-state "+(bPState?"P"+std::to_string(uPState):"unavailable"));
            Log(u,Value(bTemp,uTemp),Value(bPower,uPower),Value(bClock,uClock),
                Value(bGpuMemory,aGpuMemory.used),Value(bGpuMemory,aGpuMemory.total),Value(bUtil,aUtil.gpu));
            }
         if(vecDevices.empty()) Log(-1,-1,-1,-1,-1,-1,-1);
         if(aLog) aLog.flush();
         if(aNow-aLastStatus>=seconds(10)) {
            aLastStatus=aNow;
            std::cerr << "[RESOURCE] CPU " << flCpu << "% / " << iMean << " MHz; RAM available "
                      << Value(bMemory,aMemory.ullAvailPhys/1048576) << " MiB; GPU "
                      << Value(uValid!=0,uMax) << " C; process CPU " << flProcess << "%\n";
            for(auto const& str:vecGpuStatus) std::cerr << "[RESOURCE] " << str << '\n';
            if(bMemory && aMemory.ullAvailPhys<1024ull*1024*1024)
               std::cerr << "[RESOURCE] Low available physical memory\n";
            }
         if(!uValid && bPaused) throw std::runtime_error("Thermal telemetry lost during cooldown");
         if(uValid && !bPaused && uMax>=uStop) {
            bPaused=true; std::cerr << "[THERMAL] Paused at " << uMax << " C\n";
            }
         if(uValid && bPaused && uMax<=uResume) {
            bPaused=false; std::cerr << "[THERMAL] Resumed at " << uMax << " C\n";
            }
         if(bPaused || steady_clock::now()<aCpuCooldown) std::this_thread::sleep_for(seconds(1));
         } while(bPaused || steady_clock::now()<aCpuCooldown);
      }
   };
inline ResourceMonitor& Resources() {
   static ResourceMonitor aMonitor;
   return aMonitor;
   }
}
