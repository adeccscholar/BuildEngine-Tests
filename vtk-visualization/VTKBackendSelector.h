// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#pragma once

#if defined(_WIN32) && defined(VTK_MANAGED_MESA_RUNTIME)
#include <windows.h>
#include <array>
#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

namespace vtkstudio {

/**
\brief Native backend selector for the existing VTK Win32 rendering window.
\details Uses the same Mesa Gallium driver and DXGI adapter contract as the
   BuildEngine OpenGL showcases. No OpenGL context is replaced in-process.
*/
class VTKBackendSelector final {
   HWND hParent {};
   HWND hDriver {};
   HWND hAdapter {};
   HWND hDriverLabel {};
   HWND hAdapterLabel {};
   int iActiveDriver {};
   int iActiveAdapter {};
   int iResolution {};
   bool bLaunched {};
   int iLastWidth {-1};

   static HWND MakeLabel(HWND const hParent, wchar_t const* const wszText) {
      return CreateWindowExW(0,L"STATIC",wszText,WS_CHILD|WS_VISIBLE,
         0,0,100,22,hParent,nullptr,GetModuleHandleW(nullptr),nullptr);
   }

   static HWND MakeCombo(HWND const hParent) {
      return CreateWindowExW(0,L"COMBOBOX",L"",
         WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
         0,0,190,300,hParent,nullptr,GetModuleHandleW(nullptr),nullptr);
   }

   /**
   \brief Starts a replacement process with explicit VTK and Mesa arguments.
   \details The current process is terminated by the VTK event loop only
      after CreateProcessW has succeeded.
   \param iDriver Gallium driver index.
   \param iAdapter DXGI adapter preference index.
   \returns True after successful process creation.
   \throw std::runtime_error If the executable or child process cannot be created.
   */
   [[nodiscard]] bool Launch(int const iDriver,int const iAdapter) const {
      static constexpr std::array<std::wstring_view,3> arrDrivers {
         L"softpipe",L"d3d12",L"zink"
      };
      static constexpr std::array<std::wstring_view,3> arrAdapters {
         L"auto",L"intel",L"nvidia"
      };
      std::wstring strExe(32768,L'\0');
      DWORD const uLength=GetModuleFileNameW(nullptr,strExe.data(),
         static_cast<DWORD>(strExe.size()));
      if(!uLength || uLength>=strExe.size())
         throw std::runtime_error {"Cannot resolve VTK showcase executable"};
      strExe.resize(uLength);
      std::wstring strCommand=L"\""+strExe+L"\" --gl-driver ";
      strCommand+=arrDrivers.at(static_cast<std::size_t>(iDriver));
      strCommand+=L" --gl-adapter ";
      strCommand+=arrAdapters.at(static_cast<std::size_t>(iAdapter));
      strCommand+=std::format(L" --resolution {} --backend TBB",iResolution);
      STARTUPINFOW aStartup {};
      aStartup.cb=sizeof(aStartup);
      PROCESS_INFORMATION aProcess {};
      if(!CreateProcessW(strExe.c_str(),strCommand.data(),nullptr,nullptr,
         FALSE,0,nullptr,nullptr,&aStartup,&aProcess))
         throw std::runtime_error(std::format(
            "VTK backend restart failed: Windows error {}",GetLastError()));
      CloseHandle(aProcess.hThread);
      CloseHandle(aProcess.hProcess);
      return true;
   }

public:
   /**
   \brief Constructs two native selectors over an initialized VTK HWND.
   \param hWindow Existing VTK Win32 rendering window.
   \param svDriver Active requested Mesa driver.
   \param svAdapter Active requested D3D12 adapter.
   \param iGrid VTK grid resolution for the restarted process.
   \throw std::runtime_error On invalid HWND or control creation failure.
   */
   VTKBackendSelector(HWND const hWindow,std::string_view const svDriver,
      std::string_view const svAdapter,int const iGrid)
      : hParent(hWindow),iResolution(iGrid) {
      if(!hParent || !IsWindow(hParent))
         throw std::runtime_error {"VTK native window unavailable"};
      iActiveDriver=svDriver=="softpipe"?0:svDriver=="zink"?2:1;
      iActiveAdapter=svAdapter=="intel"?1:svAdapter=="nvidia"?2:0;
      hDriverLabel=MakeLabel(hParent,L"OpenGL backend");
      hDriver=MakeCombo(hParent);
      hAdapterLabel=MakeLabel(hParent,L"GPU adapter");
      hAdapter=MakeCombo(hParent);
      if(!hDriver || !hAdapter || !hDriverLabel || !hAdapterLabel)
         throw std::runtime_error {"Cannot create VTK backend selectors"};
      for(wchar_t const* const wszChoice : {
         L"Softpipe / CPU",L"Mesa D3D12",L"Zink / Vulkan"})
         SendMessageW(hDriver,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wszChoice));
      for(wchar_t const* const wszChoice : {
         L"Automatic",L"Intel",L"NVIDIA"})
         SendMessageW(hAdapter,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wszChoice));
      SendMessageW(hDriver,CB_SETCURSEL,static_cast<WPARAM>(iActiveDriver),0);
      SendMessageW(hAdapter,CB_SETCURSEL,static_cast<WPARAM>(iActiveAdapter),0);
      Layout();
   }

   VTKBackendSelector(VTKBackendSelector const&)=delete;
   VTKBackendSelector& operator=(VTKBackendSelector const&)=delete;

   ~VTKBackendSelector() {
      for(HWND const hControl : {hDriver,hAdapter,hDriverLabel,hAdapterLabel})
         if(hControl && IsWindow(hControl))
            DestroyWindow(hControl);
   }

   /**
   \brief Positions the selector above the VTK graphics viewport.
   \returns Nothing.
   \throw Nothing.
   */
   void Layout() noexcept {
      RECT aClient {};
      if(!GetClientRect(hParent,&aClient))
         return;
      int const iWidth=aClient.right-aClient.left;
      if(iWidth==iLastWidth)
         return;
      iLastWidth=iWidth;
      int const iX=std::max(4,iWidth-322);
      SetWindowPos(hDriverLabel,nullptr,iX,9,112,22,SWP_NOZORDER);
      SetWindowPos(hDriver,nullptr,iX+112,6,205,300,SWP_NOZORDER);
      SetWindowPos(hAdapterLabel,nullptr,iX,40,112,22,SWP_NOZORDER);
      SetWindowPos(hAdapter,nullptr,iX+112,37,205,300,SWP_NOZORDER);
   }

   /**
   \brief Polls UI selection and requests a restart when it changes.
   \details Vulkan Zink currently supports automatic device choice only.
      A failed restart restores the prior selection and keeps the old VTK process.
   \returns True only after a replacement process has started.
   \throw Nothing.
   */
   [[nodiscard]] bool Poll() noexcept {
      if(bLaunched)
         return true;
      int const iDriver=static_cast<int>(SendMessageW(hDriver,CB_GETCURSEL,0,0));
      int iAdapter=static_cast<int>(SendMessageW(hAdapter,CB_GETCURSEL,0,0));
      if(iDriver<0 || iAdapter<0)
         return false;
      bool const bAdapterVisible=iDriver==1;
      ShowWindow(hAdapter,bAdapterVisible?SW_SHOW:SW_HIDE);
      ShowWindow(hAdapterLabel,bAdapterVisible?SW_SHOW:SW_HIDE);
      if(!bAdapterVisible) {
         iAdapter=0;
         SendMessageW(hAdapter,CB_SETCURSEL,0,0);
      }
      if(iDriver==iActiveDriver && iAdapter==iActiveAdapter)
         return false;
      try {
         bLaunched=Launch(iDriver,iAdapter);
      }
      catch(std::exception const& aError) {
         MessageBoxA(hParent,aError.what(),"VTK backend restart failed",
            MB_OK|MB_ICONERROR);
         SendMessageW(hDriver,CB_SETCURSEL,
            static_cast<WPARAM>(iActiveDriver),0);
         SendMessageW(hAdapter,CB_SETCURSEL,
            static_cast<WPARAM>(iActiveAdapter),0);
      }
      return bLaunched;
   }
};

} // namespace vtkstudio
#endif
