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
   HMODULE aModule = nullptr;
   init_ty pShutdown = nullptr;
   temp_ty pTemperature = nullptr;
   value_ty pPower = nullptr;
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
      pClock = Symbol<temp_ty>("nvmlDeviceGetClockInfo");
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
      }
   ResourceMonitor(ResourceMonitor const&) = delete;
   ResourceMonitor& operator=(ResourceMonitor const&) = delete;
   void Configure(std::filesystem::path const& aPath,unsigned uHigh=82,unsigned uLow=74) {
      if(uLow >= uHigh || uHigh > 90) throw std::invalid_argument("Invalid thermal thresholds");
      uStop = uHigh; uResume = uLow;
      aLog.open(aPath,std::ios::app);
      if(!aLog) throw std::runtime_error("Cannot open resource log");
      }
   void Checkpoint() {
      using namespace std::chrono;
      if(vecDevices.empty()) return;
      do {
         auto const aNow = steady_clock::now();
         if(!bPaused && aNow-aLast < seconds(1)) return;
         aLast = aNow;
         unsigned uMax = 0, uValid = 0;
         for(auto aDevice : vecDevices) {
            unsigned uTemp=0,uPower=0,uClock=0;
            if(pTemperature(aDevice,0,&uTemp) != 0) continue;
            ++uValid;
            if(uTemp > uMax) uMax = uTemp;
            bool const bPower = pPower && pPower(aDevice,&uPower)==0;
            bool const bClock = pClock && pClock(aDevice,0,&uClock)==0;
            MEMORYSTATUSEX aMemory {}; aMemory.dwLength=sizeof(aMemory);
            bool const bMemory = GlobalMemoryStatusEx(&aMemory)!=0;
            if(aLog) {
               aLog << duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()
                    << ',' << uTemp << ',' << (bPower?static_cast<long long>(uPower):-1)
                    << ',' << (bClock?static_cast<long long>(uClock):-1)
                    << ',' << (bMemory?static_cast<long long>(aMemory.ullAvailPhys):-1) << '\n';
               aLog.flush();
               }
            }
         if(!uValid) {
            if(bPaused) throw std::runtime_error("Thermal telemetry lost during cooldown");
            return;
            }
         if(!bPaused && uMax >= uStop) {
            bPaused=true;
            std::cerr << "[THERMAL] Paused at " << uMax << " C\n";
            }
         if(bPaused && uMax <= uResume) {
            bPaused=false;
            std::cerr << "[THERMAL] Resumed at " << uMax << " C\n";
            }
         if(bPaused) std::this_thread::sleep_for(seconds(1));
         } while(bPaused);
      }
   };
inline ResourceMonitor& Resources() {
   static ResourceMonitor aMonitor;
   return aMonitor;
   }
}
