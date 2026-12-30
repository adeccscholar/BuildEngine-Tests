#pragma once
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <stop_token>
#include <stdexcept>
#include <pugixml.hpp>
namespace adecc::models {
struct NativeHandle {
   HANDLE a {};
   explicit NativeHandle(HANDLE h = nullptr) : a(h) {}
   ~NativeHandle() { if(a && a != INVALID_HANDLE_VALUE) CloseHandle(a); }
   NativeHandle(NativeHandle const&) = delete;
   NativeHandle& operator=(NativeHandle const&) = delete;
   };
inline std::wstring Quote(std::wstring const& str) {
   std::wstring strResult=L"\"";
   std::size_t uSlash=0;
   for(wchar_t c : str) {
      if(c==L'\\') { ++uSlash; continue; }
      strResult.append(c==L'"' ? 2*uSlash+1 : uSlash,L'\\');
      uSlash=0;
      strResult+=c;
      }
   strResult.append(2*uSlash,L'\\');
   return strResult+L"\"";
   }
template<class callback_ty>
DWORD RunProcess(std::filesystem::path const& theExe, std::vector<std::wstring> const& vecArgs,
   std::filesystem::path const& theWorking, std::filesystem::path const& theLog,
   std::stop_token theStop, callback_ty theCallback) {
   if(theStop.stop_requested()) return ERROR_CANCELLED;
   std::filesystem::create_directories(theLog.parent_path());
   SECURITY_ATTRIBUTES aSecurity {sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};
   NativeHandle aLog(CreateFileW(theLog.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
      &aSecurity,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
   NativeHandle aInput(CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
      &aSecurity,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
   NativeHandle aJob(CreateJobObjectW(nullptr,nullptr));
   if(aLog.a==INVALID_HANDLE_VALUE || aInput.a==INVALID_HANDLE_VALUE || !aJob.a)
      throw std::runtime_error("Process resources unavailable");
   JOBOBJECT_EXTENDED_LIMIT_INFORMATION aLimits {};
   aLimits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
   if(!SetInformationJobObject(aJob.a,JobObjectExtendedLimitInformation,&aLimits,sizeof(aLimits)))
      throw std::runtime_error("Job configuration failed");
   STARTUPINFOW aStartup {};
   aStartup.cb=sizeof(aStartup);
   aStartup.dwFlags=STARTF_USESTDHANDLES;
   aStartup.hStdOutput=aLog.a;
   aStartup.hStdError=aLog.a;
   aStartup.hStdInput=aInput.a;
   std::wstring strCommand=Quote(theExe.wstring());
   for(auto const& a : vecArgs) strCommand+=L" "+Quote(a);
   PROCESS_INFORMATION aInfo {};
   if(!CreateProcessW(theExe.c_str(),strCommand.data(),nullptr,nullptr,TRUE,
      CREATE_SUSPENDED|CREATE_NO_WINDOW,nullptr,theWorking.c_str(),&aStartup,&aInfo))
      throw std::runtime_error("CreateProcessW failed");
   NativeHandle aProcess(aInfo.hProcess), aThread(aInfo.hThread);
   if(!AssignProcessToJobObject(aJob.a,aProcess.a) || ResumeThread(aThread.a)==DWORD(-1)) {
      TerminateProcess(aProcess.a,1);
      throw std::runtime_error("Process job assignment or resume failed");
      }
   theCallback(L"Process started; output: "+theLog.wstring());
   for(;;) {
      if(theStop.stop_requested()) TerminateJobObject(aJob.a,ERROR_CANCELLED);
      auto const uWait=WaitForSingleObject(aProcess.a,100);
      if(uWait==WAIT_OBJECT_0) break;
      if(uWait!=WAIT_TIMEOUT) throw std::runtime_error("Process wait failed");
      }
   DWORD uExit {};
   if(!GetExitCodeProcess(aProcess.a,&uExit)) throw std::runtime_error("Exit code unavailable");
   return uExit;
   }
}
