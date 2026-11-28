#pragma once

#include "MesaRuntime.h"

#include <SDL.h>
#include <SDL_syswm.h>
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace adecc::graphics {

/**
\brief Selection parsed from a WinMain command line.
\details The process command line has no effect until applied before SDL/WGL.
*/
struct MesaSelection final {
   tensor_nebula::MesaDriver theDriver {tensor_nebula::MesaDriver::d3d12};
   tensor_nebula::PreferredAdapter theAdapter {
      tensor_nebula::PreferredAdapter::automatic};
};

/**
\brief Reads the explicit Mesa driver and adapter switches from WinMain.
\details Only exact supported tokens are accepted; unknown existing showcase
   arguments are ignored so file paths and unrelated options remain intact.
\param pszArguments Raw WinMain argument string, without executable path.
\returns Requested Mesa selection.
\throw std::invalid_argument On an unsupported explicit Mesa value.
*/
[[nodiscard]] inline MesaSelection ParseMesaSelection(
   char const* const pszArguments) {
   MesaSelection aSelection {};
   std::string_view const svArguments=pszArguments?pszArguments:"";
   for(std::string_view const svPrefix : {
      std::string_view{"--mesa-backend="},
      std::string_view{"--mesa-adapter="}}) {
      std::size_t const uStart=svArguments.find(svPrefix);
      if(uStart==std::string_view::npos)
         continue;
      std::size_t const uValue=uStart+svPrefix.size();
      std::size_t const uEnd=svArguments.find_first_of(" \t\r\n\"",uValue);
      std::string_view const svValue=svArguments.substr(uValue,uEnd-uValue);
      if(svPrefix=="--mesa-backend=")
         aSelection.theDriver=tensor_nebula::ParseMesaBackend(svValue);
      else
         aSelection.theAdapter=tensor_nebula::ParseMesaAdapter(svValue);
   }
   if(aSelection.theDriver==tensor_nebula::MesaDriver::zink)
      aSelection.theAdapter=tensor_nebula::PreferredAdapter::automatic;
   return aSelection;
}

/**
\brief Native Win32 COMBOBOX pair for SDL2 OpenGL demos without Dear ImGui.
\details One list chooses Softpipe, D3D12 or experimental Zink. The second chooses the DXGI adapter. Changing either selection
   launches a new process before any GL context is created. This class
   does not claim that a backend is available merely because it is listed.
*/
class NativeMesaSelector final {
   SDL_Window* const pWindow;
   HWND hDriver {};
   HWND hAdapter {};
   HWND hDriverLabel {};
   HWND hAdapterLabel {};
   tensor_nebula::MesaDriver const theDriver;
   tensor_nebula::PreferredAdapter const theAdapter;
   bool bLaunched {};
   int iLastLayoutWidth {-1};
   int iTopOffset {};
   bool bVisible=true;

   static HWND CreateCombo(HWND const hParent,int const iX,int const iY,
      int const iWidth) {
      return CreateWindowExW(0,L"COMBOBOX",L"",
         WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
         iX,iY,iWidth,350,hParent,nullptr,GetModuleHandleW(nullptr),nullptr);
   }

   static HWND CreateLabel(HWND const hParent,wchar_t const* const wszText,
      int const iX,int const iY) {
      return CreateWindowExW(0,L"STATIC",wszText,WS_CHILD|WS_VISIBLE,
         iX,iY,115,20,hParent,nullptr,GetModuleHandleW(nullptr),nullptr);
   }

public:
   /**
   \brief Creates and initializes native comboboxes over an SDL2 window.
   \details SDL must already have created its underlying Win32 HWND.
   \param pSDLWindow Active SDL2 window.
   \param aDriver Active Gallium backend.
   \param aAdapter Active DXGI adapter request.
   \throw std::runtime_error If native Win32 control creation fails.
   */
   NativeMesaSelector(SDL_Window* const pSDLWindow,
      tensor_nebula::MesaDriver const aDriver,
      tensor_nebula::PreferredAdapter const aAdapter) :
      pWindow(pSDLWindow),theDriver(aDriver),theAdapter(aAdapter) {
      SDL_SysWMinfo aInfo {};
      SDL_VERSION(&aInfo.version);
      if(!SDL_GetWindowWMInfo(pWindow,&aInfo) ||
         aInfo.subsystem!=SDL_SYSWM_WINDOWS)
         throw std::runtime_error {"SDL2 Win32 HWND unavailable for backend selector"};
      HWND const hParent=aInfo.info.win.window;
      int iWidth {}, iHeight {};
      SDL_GetWindowSize(pWindow,&iWidth,&iHeight);
      int const iLeft=std::max(4,iWidth-305);
      hDriverLabel=CreateLabel(hParent,L"OpenGL backend",iLeft,7);
      hDriver=CreateCombo(hParent,iLeft+112,4,185);
      hAdapterLabel=CreateLabel(hParent,L"GPU adapter",iLeft,35);
      hAdapter=CreateCombo(hParent,iLeft+112,32,185);
      if(!hDriver || !hAdapter || !hDriverLabel || !hAdapterLabel)
         throw std::runtime_error {"Win32 backend combo creation failed"};
      for(wchar_t const* const wszName : {
         L"Softpipe / CPU",L"Mesa D3D12",L"Zink / Vulkan (experimental)"})
         SendMessageW(hDriver,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wszName));
      for(wchar_t const* const wszName : {L"Automatic",L"Intel",L"NVIDIA"})
         SendMessageW(hAdapter,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wszName));
      SendMessageW(hDriver,CB_SETCURSEL,static_cast<WPARAM>(theDriver),0);
      SendMessageW(hAdapter,CB_SETCURSEL,static_cast<WPARAM>(theAdapter),0);
      ShowWindow(hAdapter,theDriver==tensor_nebula::MesaDriver::d3d12?SW_SHOW:SW_HIDE);
      ShowWindow(hAdapterLabel,theDriver==tensor_nebula::MesaDriver::d3d12?SW_SHOW:SW_HIDE);
   }

   NativeMesaSelector(NativeMesaSelector const&)=delete;
   NativeMesaSelector& operator=(NativeMesaSelector const&)=delete;

   ~NativeMesaSelector() {
      for(HWND const hControl : {hDriver,hAdapter,hDriverLabel,hAdapterLabel})
         if(hControl && IsWindow(hControl))
            DestroyWindow(hControl);
   }

   /**
   \brief Moves the native controls when the SDL client area changes size.
   \returns Nothing.
   \throw Nothing intentionally.
   */
   void Layout() {
      int iWidth {}, iHeight {};
      SDL_GetWindowSize(pWindow,&iWidth,&iHeight);
      if(iWidth==iLastLayoutWidth) return;
      iLastLayoutWidth=iWidth;
      int const iLeft=std::max(4,iWidth-305);
      if(hDriverLabel) SetWindowPos(hDriverLabel,nullptr,iLeft,7+iTopOffset,112,20,SWP_NOZORDER);
      if(hDriver) SetWindowPos(hDriver,nullptr,iLeft+112,4+iTopOffset,185,350,SWP_NOZORDER);
      if(hAdapterLabel) SetWindowPos(hAdapterLabel,nullptr,iLeft,35+iTopOffset,112,20,SWP_NOZORDER);
      if(hAdapter) SetWindowPos(hAdapter,nullptr,iLeft+112,32+iTopOffset,185,350,SWP_NOZORDER);
   }

   /**
   \brief Sets an optional vertical docking offset for the native selectors.
   \details Existing consumers retain offset zero. The Earth HUD uses 52
      pixels so the backend controls do not cover its top-right menu.
   \param iOffset Logical Windows client pixels from the original location.
   \returns Nothing.
   \throw Nothing.
   */
   void SetTopOffset(int const iOffset) noexcept {
      iTopOffset=std::max(0,iOffset);
      iLastLayoutWidth=-1;
      Layout();
   }

   /**
   \brief Hides or restores native backend controls as one coherent panel.
   \param bShow True when controls should be accessible.
   \returns Nothing.
   \throw Nothing.
   */
   void SetVisible(bool const bShow) noexcept {
      bVisible=bShow;
      for(HWND const hControl : {hDriver,hDriverLabel}) {
         if(hControl)
            ShowWindow(hControl,bVisible?SW_SHOW:SW_HIDE);
      }
      bool const bAdapterVisible=bVisible &&
         static_cast<int>(SendMessageW(hDriver,CB_GETCURSEL,0,0))==
            static_cast<int>(tensor_nebula::MesaDriver::d3d12);
      for(HWND const hControl : {hAdapter,hAdapterLabel}) {
         if(hControl)
            ShowWindow(hControl,bAdapterVisible?SW_SHOW:SW_HIDE);
      }
   }

   /**
   \brief Detects a changed selection and launches its replacement process.
   \details Zink selection requires Vulkan Loader, ICD and renderer acceptance.
      The old process continues on launch failure.
   \returns True if a replacement process was launched.
   \throw No C++ exception escapes.
   */
   [[nodiscard]] bool Poll() noexcept {
      if(bLaunched)
         return true;
      int const iDriver=static_cast<int>(SendMessageW(hDriver,CB_GETCURSEL,0,0));
      int const iAdapter=static_cast<int>(SendMessageW(hAdapter,CB_GETCURSEL,0,0));
      if(iDriver<0 || iAdapter<0)
         return false;
      if(iDriver==static_cast<int>(tensor_nebula::MesaDriver::zink)) {
         // Vulkan device selection is not the Windows DXGI name override.
         SendMessageW(hAdapter,CB_SETCURSEL,
            static_cast<WPARAM>(tensor_nebula::PreferredAdapter::automatic),0);
      }
      if(iDriver==static_cast<int>(theDriver) &&
         iAdapter==static_cast<int>(theAdapter))
         return false;
      ShowWindow(hAdapter,bVisible && iDriver==static_cast<int>(
         tensor_nebula::MesaDriver::d3d12)?SW_SHOW:SW_HIDE);
      ShowWindow(hAdapterLabel,bVisible && iDriver==static_cast<int>(
         tensor_nebula::MesaDriver::d3d12)?SW_SHOW:SW_HIDE);
      try {
         bLaunched=LaunchMesaSelection(
            static_cast<tensor_nebula::MesaDriver>(iDriver),
            static_cast<tensor_nebula::PreferredAdapter>(iAdapter));
      }
      catch(std::exception const& aError) {
         MessageBoxA(nullptr,aError.what(),"Backend restart failed",MB_ICONERROR|MB_OK);
         SendMessageW(hDriver,CB_SETCURSEL,static_cast<WPARAM>(theDriver),0);
         SendMessageW(hAdapter,CB_SETCURSEL,static_cast<WPARAM>(theAdapter),0);
      }
      return bLaunched;
   }
};

} // namespace adecc::graphics
