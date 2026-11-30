// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
#pragma once

#if defined(_WIN32)
#include <windows.h>
#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

namespace vtkstudio {

/**
\brief The requested Mesa backend and DXGI adapter, not a measured GPU identity.
\details A selected adapter becomes active only if the new OpenGL context
   reports the expected driver. Zink currently supports automatic selection.
*/
struct GraphicsSelection final {
   std::string strDriver {"d3d12"};
   std::string strAdapter {"auto"};
   bool bAccepted {};
};

/**
\brief Native Win32 two-combobox graphics selector.
\details No external UI framework or DLL is required. The dialog is displayed
   before creating the initial VTK OpenGL context, or on an explicit request
   that restarts the process. D3D12 offers Intel/NVIDIA/auto adapter preference.
*/
class GraphicsSelectionDialog final {
   struct State final {
      HWND hWindow {};
      HWND hDriver {};
      HWND hAdapter {};
      GraphicsSelection aSelection;
   };

   static constexpr int iDriverControl=101;
   static constexpr int iAdapterControl=102;
   static constexpr int iApplyControl=103;
   static constexpr int iCancelControl=104;

   static LRESULT CALLBACK WindowProc(HWND const hWindow,UINT const uMessage,
      WPARAM const theWParam,LPARAM const theLParam) {
      auto* const pState=reinterpret_cast<State*>(
         GetWindowLongPtrW(hWindow,GWLP_USERDATA));
      if(uMessage==WM_NCCREATE) {
         auto* const pCreate=reinterpret_cast<CREATESTRUCTW*>(theLParam);
         (void)SetWindowLongPtrW(hWindow,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(pCreate->lpCreateParams));
         return TRUE;
      }
      if(uMessage==WM_CREATE && pState) {
         HINSTANCE const hInstance=GetModuleHandleW(nullptr);
         (void)CreateWindowExW(0,L"STATIC",L"Graphics backend",
            WS_CHILD|WS_VISIBLE,18,18,330,22,hWindow,nullptr,hInstance,nullptr);
         pState->hDriver=CreateWindowExW(0,L"COMBOBOX",L"",
            WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
            18,44,332,180,hWindow,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(iDriverControl)),
            hInstance,nullptr);
         (void)CreateWindowExW(0,L"STATIC",L"Preferred D3D12 adapter",
            WS_CHILD|WS_VISIBLE,18,88,330,22,hWindow,nullptr,hInstance,nullptr);
         pState->hAdapter=CreateWindowExW(0,L"COMBOBOX",L"",
            WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
            18,114,332,180,hWindow,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(iAdapterControl)),
            hInstance,nullptr);
         for(wchar_t const* const wszDriver : {
            L"D3D12 (Mesa Gallium)",L"Zink (Vulkan)",L"Softpipe (CPU)"}) {
            (void)SendMessageW(pState->hDriver,CB_ADDSTRING,0,
               reinterpret_cast<LPARAM>(wszDriver));
         }
         for(wchar_t const* const wszAdapter : {
            L"Automatic",L"Intel",L"NVIDIA"}) {
            (void)SendMessageW(pState->hAdapter,CB_ADDSTRING,0,
               reinterpret_cast<LPARAM>(wszAdapter));
         }
         int const iDriver=pState->aSelection.strDriver=="zink"?1:
            pState->aSelection.strDriver=="softpipe"?2:0;
         int const iAdapter=pState->aSelection.strAdapter=="intel"?1:
            pState->aSelection.strAdapter=="nvidia"?2:0;
         (void)SendMessageW(pState->hDriver,CB_SETCURSEL,
            static_cast<WPARAM>(iDriver),0);
         (void)SendMessageW(pState->hAdapter,CB_SETCURSEL,
            static_cast<WPARAM>(iDriver==0?iAdapter:0),0);
         EnableWindow(pState->hAdapter,iDriver==0);
         (void)CreateWindowExW(0,L"STATIC",
            L"Selection is a preference; verify the actual GL renderer.",
            WS_CHILD|WS_VISIBLE,18,160,345,24,hWindow,nullptr,hInstance,nullptr);
         (void)CreateWindowExW(0,L"BUTTON",L"Apply",
            WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,
            171,202,85,30,hWindow,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(iApplyControl)),
            hInstance,nullptr);
         (void)CreateWindowExW(0,L"BUTTON",L"Cancel",
            WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
            265,202,85,30,hWindow,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(iCancelControl)),
            hInstance,nullptr);
         return 0;
      }
      if(uMessage==WM_COMMAND && pState) {
         int const iControl=LOWORD(theWParam);
         if(iControl==iDriverControl && HIWORD(theWParam)==CBN_SELCHANGE) {
            bool const bD3d12=SendMessageW(pState->hDriver,
               CB_GETCURSEL,0,0)==0;
            EnableWindow(pState->hAdapter,bD3d12);
            if(!bD3d12)
               (void)SendMessageW(pState->hAdapter,CB_SETCURSEL,0,0);
         }
         if(iControl==iApplyControl) {
            LRESULT const iDriver=SendMessageW(pState->hDriver,CB_GETCURSEL,0,0);
            LRESULT const iAdapter=SendMessageW(pState->hAdapter,CB_GETCURSEL,0,0);
            pState->aSelection.strDriver=iDriver==1?"zink":
               iDriver==2?"softpipe":"d3d12";
            pState->aSelection.strAdapter=iDriver!=0?"auto":
               iAdapter==1?"intel":iAdapter==2?"nvidia":"auto";
            pState->aSelection.bAccepted=true;
            DestroyWindow(hWindow);
            return 0;
         }
         if(iControl==iCancelControl) {
            DestroyWindow(hWindow);
            return 0;
         }
      }
      if(uMessage==WM_CLOSE) {
         DestroyWindow(hWindow);
         return 0;
      }
      return DefWindowProcW(hWindow,uMessage,theWParam,theLParam);
   }

public:
   /**
   \brief Opens the native selector on the current Win32 message thread.
   \details No VTK OpenGL context is created or changed by this dialog.
   \param aCurrent Requested initial driver and adapter.
   \returns Selected driver and adapter, or unaccepted current choice on Cancel.
   \throw std::runtime_error On a Win32 dialog creation or message-loop failure.
   */
   [[nodiscard]] static GraphicsSelection Show(GraphicsSelection const& aCurrent) {
      HINSTANCE const hInstance=GetModuleHandleW(nullptr);
      wchar_t constexpr wszClass[]=L"BuildEngineVTKGraphicsSelection";
      WNDCLASSW aWindowClass {};
      aWindowClass.lpfnWndProc=&WindowProc;
      aWindowClass.hInstance=hInstance;
      aWindowClass.lpszClassName=wszClass;
      aWindowClass.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
      aWindowClass.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
      if(!RegisterClassW(&aWindowClass) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
         throw std::runtime_error("Cannot register graphics selection window");
      State aState {};
      aState.aSelection=aCurrent;
      aState.hWindow=CreateWindowExW(WS_EX_APPWINDOW,wszClass,
         L"VTK Scientific Theater | Graphics selection",
         WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
         CW_USEDEFAULT,CW_USEDEFAULT,388,290,nullptr,nullptr,hInstance,&aState);
      if(!aState.hWindow)
         throw std::runtime_error("Cannot create graphics selection window");
      ShowWindow(aState.hWindow,SW_SHOW);
      UpdateWindow(aState.hWindow);
      MSG aMessage {};
      while(IsWindow(aState.hWindow)) {
         int const iResult=GetMessageW(&aMessage,nullptr,0,0);
         if(iResult<0)
            throw std::runtime_error("Graphics selection message loop failed");
         if(iResult==0) {
            PostQuitMessage(static_cast<int>(aMessage.wParam));
            break;
         }
         TranslateMessage(&aMessage);
         DispatchMessageW(&aMessage);
      }
      return aState.aSelection;
   }
};

/**
\brief Starts a new VTK process so Mesa chooses its WGL driver before context creation.
\details Preserves the CPU backend and voxel resolution, and uses explicit Mesa
   switches to avoid reopening the startup selection dialog.
\param aSelection Requested Mesa driver and adapter.
\param strCpuBackend Existing VTK SMP backend (TBB/OpenMP/Sequential).
\param iResolution Active sampling resolution.
\returns Nothing.
\throw std::runtime_error If the new process cannot be started.
*/
inline void RestartWithGraphics(GraphicsSelection const& aSelection,
   std::string const& strCpuBackend,int const iResolution,bool const bLogging,std::string_view const svPipeline) {
   std::wstring strExe(32768,L'\0');
   DWORD const uLength=GetModuleFileNameW(nullptr,strExe.data(),
      static_cast<DWORD>(strExe.size()));
   if(!uLength || uLength>=strExe.size())
      throw std::runtime_error("Cannot resolve the VTK executable for restart");
   strExe.resize(uLength);
   auto const ToWide=[](std::string const& strValue) -> std::wstring {
      return std::wstring(strValue.begin(),strValue.end());
   };
   std::wstring strCommand=std::format(
      L"\"{}\" --resolution {} --backend {} --gl-driver {} --gl-adapter {}",
      strExe,iResolution,ToWide(strCpuBackend),
      ToWide(aSelection.strDriver),ToWide(aSelection.strAdapter));
   strCommand+=L" --pipeline "+ToWide(std::string {svPipeline});
   if(!bLogging) strCommand+=L" --quiet";
   STARTUPINFOW aStartup {};
   aStartup.cb=sizeof(aStartup);
   PROCESS_INFORMATION aProcess {};
   if(!CreateProcessW(strExe.c_str(),strCommand.data(),nullptr,nullptr,
      FALSE,bLogging?0:CREATE_NO_WINDOW,nullptr,nullptr,&aStartup,&aProcess))
      throw std::runtime_error(std::format(
         "Cannot restart VTK for graphics selection (Win32 error {})",
         static_cast<unsigned>(GetLastError())));
   CloseHandle(aProcess.hThread);
   CloseHandle(aProcess.hProcess);
}

} // namespace vtkstudio
#endif
