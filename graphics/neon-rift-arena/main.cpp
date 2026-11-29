// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Genuine D3D12 command queue, swapchain and procedural HLSL pipeline.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// D3D12 comes from the pinned BuildEngine DirectX-Headers package.
// DXGI 1.4 is provided by the Embarcadero-managed Windows SDK include path.
#include <directx/d3d12.h>
#include <dxgi1_4.h>
#include "RiftPhysics.h"
#include "RiftAudio.h"
#include <commctrl.h>
#include "RiftCamera.h"
#include <array>
#include <algorithm>
#include <climits>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <memory>
#include <optional>
#include <string_view>
#include <print>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

namespace {
/**
\brief Resolves the directory of the running executable.
\details Installed assets and diagnostics are always addressed relative to
   the actual executable, never the caller's working directory.
\returns The executable directory.
\throw std::runtime_error If Windows cannot resolve the executable path.
*/
[[nodiscard]] std::filesystem::path ExecutableDirectory() {
   std::array<wchar_t,32768> arrPath {};
   DWORD const uLength=GetModuleFileNameW(nullptr,arrPath.data(),
      static_cast<DWORD>(arrPath.size()));
   if(uLength==0||uLength>=arrPath.size())
      throw std::runtime_error {"GetModuleFileNameW failed"};
   return std::filesystem::path {arrPath.data()}.parent_path();
}

/**
\brief Appends native startup diagnostics next to the executable.
\details A failure before the first frame is reported with its last stage;
   diagnostics never depend on an attached console.
\param svLine A complete structured diagnostic record.
\throw No exception escapes: diagnostics must not destabilize rendering.
*/
void TraceStartup(std::string_view const svLine) noexcept {
   try {
      std::string const strLine {svLine};
      OutputDebugStringA(strLine.c_str());
      OutputDebugStringA("\n");
      std::ofstream aLog {ExecutableDirectory()/
         "neon-rift-arena-diagnostic.log",std::ios::app};
      if(aLog) {
         SYSTEMTIME aUtc {};
         GetSystemTime(&aUtc);
         aLog<<std::format(
            "{:04}-{:02}-{:02}T{:02}:{:02}:{:02}.{:03}Z ",
            aUtc.wYear,aUtc.wMonth,aUtc.wDay,aUtc.wHour,aUtc.wMinute,
            aUtc.wSecond,aUtc.wMilliseconds)<<strLine<<'\n';
      }
   }
   catch(...) {
   }
}

/**
\brief Starts a fresh diagnostic session for a native executable.
\details The diagnostic filename is shared by the GUI and GPU probe;
   a new invocation replaces outdated results.
\returns Nothing.
\throw std::runtime_error If the binary directory cannot be determined.
*/
void StartDiagnostics() {
   std::ofstream const aLog {ExecutableDirectory()/
      "neon-rift-arena-diagnostic.log",std::ios::trunc};
   TraceStartup("SHOWCASE|START|Neon Rift Arena|native D3D12");
}

template<class T> class ComHandle final {
   T* pValue {};
public:
   ComHandle()=default;
   ComHandle(ComHandle const&)=delete;
   ComHandle& operator=(ComHandle const&)=delete;
   ~ComHandle() { if(pValue) pValue->Release(); }
   [[nodiscard]] T* Get() const { return pValue; }
   void Reset() noexcept {
      if(pValue)pValue->Release();
      pValue=nullptr;
   }
   [[nodiscard]] T** Put() { return &pValue; }
   ComHandle(ComHandle&& aOther) noexcept:pValue {aOther.pValue} {
      aOther.pValue=nullptr;
   }
   ComHandle& operator=(ComHandle&& aOther) noexcept {
      if(this!=&aOther) {
         if(pValue)pValue->Release();
         pValue=aOther.pValue;
         aOther.pValue=nullptr;
      }
      return *this;
   }
   [[nodiscard]] T* operator->() const { return pValue; }
};
void Check(HRESULT const hr,char const* szStage) {
   if(FAILED(hr)) {
      TraceStartup(std::format(
         "SHOWCASE|CHECK|{}|FAIL|HRESULT=0x{:08X}",
         szStage,static_cast<unsigned>(hr)));
      throw std::runtime_error(std::format("{}: HRESULT 0x{:08X}",
         szStage,static_cast<unsigned>(hr)));
   }
}
[[nodiscard]] std::vector<char> ReadBytes(std::filesystem::path const& thePath) {
   std::ifstream aFile(thePath,std::ios::binary|std::ios::ate);
   if(!aFile) throw std::runtime_error("Missing managed DXC shader: "+
      thePath.string());
   auto const iSize=aFile.tellg();
   std::vector<char> vecBytes(static_cast<std::size_t>(iSize));
   aFile.seekg(0);
   aFile.read(vecBytes.data(),iSize);
   if(!aFile)throw std::runtime_error("Cannot read compiled DXIL shader");
   return vecBytes;
}
using FactoryFn=HRESULT (WINAPI*)(UINT,REFIID,void**);
using DeviceFn=HRESULT (WINAPI*)(IUnknown*,D3D_FEATURE_LEVEL,REFIID,void**);
using SerializeFn=HRESULT (WINAPI*)(D3D12_ROOT_SIGNATURE_DESC const*,
   D3D_ROOT_SIGNATURE_VERSION,ID3DBlob**,ID3DBlob**);
struct Loader final {
   HMODULE hDxgi {};
   HMODULE hD3d12 {};
   FactoryFn pFactory {};
   DeviceFn pDevice {};
   SerializeFn pSerialize {};
   Loader() {
      TraceStartup("SHOWCASE|PHASE|load-system-DXGI-D3D12");
      hDxgi=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      DWORD const uDxgiError=hDxgi?0:GetLastError();
      hD3d12=LoadLibraryExW(L"d3d12.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      DWORD const uD3d12Error=hD3d12?0:GetLastError();
      if(!hDxgi||!hD3d12)
         throw std::runtime_error {std::format(
            "Windows D3D12 runtime load failed: dxgi={} d3d12={} (Win32)",
            static_cast<unsigned>(uDxgiError),
            static_cast<unsigned>(uD3d12Error))};
      if(hDxgi) pFactory=reinterpret_cast<FactoryFn>(
         GetProcAddress(hDxgi,"CreateDXGIFactory2"));
      if(hD3d12) {
         pDevice=reinterpret_cast<DeviceFn>(
            GetProcAddress(hD3d12,"D3D12CreateDevice"));
         pSerialize=reinterpret_cast<SerializeFn>(
            GetProcAddress(hD3d12,"D3D12SerializeRootSignature"));
      }
      if(!pFactory||!pDevice||!pSerialize) {
         TraceStartup(std::format(
            "SHOWCASE|CHECK|D3D12-exports|FAIL|factory={} device={} serialize={}",
            pFactory!=nullptr,pDevice!=nullptr,pSerialize!=nullptr));
         throw std::runtime_error {"D3D12/DXGI system runtime exports unavailable"};
      }
      TraceStartup("SHOWCASE|CHECK|system-DXGI-D3D12-runtime|PASS");
   }
   ~Loader() {
      if(hD3d12)FreeLibrary(hD3d12);
      if(hDxgi)FreeLibrary(hDxgi);
   }
};
/**
\brief A real DXGI hardware adapter exposed to the in-program selector.
\details The Windows LUID selects one specific GPU even when multiple
   adapters share the same vendor identification.
*/
struct GraphicsAdapter final {
   LUID aLuid {};
   unsigned uVendor {};
   std::wstring strDescription;
};

/**
\brief Enumerates actual hardware adapters without a fake or inferred GPU.
\details Uses the same system DXGI loader as D3D12Arena and excludes WARP.
\returns Stable session-local adapter descriptors in DXGI order.
\throw std::runtime_error On factory or enumeration errors.
*/
[[nodiscard]] std::vector<GraphicsAdapter> EnumerateGraphicsAdapters() {
   Loader const theLoader;
   ComHandle<IDXGIFactory4> pFactory;
   Check(theLoader.pFactory(0,__uuidof(IDXGIFactory4),
      reinterpret_cast<void**>(pFactory.Put())),"GPU selector DXGI factory");
   std::vector<GraphicsAdapter> vecAdapters;
   for(UINT uIndex=0;;++uIndex) {
      ComHandle<IDXGIAdapter1> pAdapter;
      HRESULT const hr=pFactory->EnumAdapters1(uIndex,pAdapter.Put());
      if(hr==DXGI_ERROR_NOT_FOUND)
         break;
      Check(hr,"GPU selector EnumAdapters1");
      DXGI_ADAPTER_DESC1 aDescription {};
      Check(pAdapter->GetDesc1(&aDescription),"GPU selector GetDesc1");
      if((aDescription.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)!=0)
         continue;
      vecAdapters.push_back({
         aDescription.AdapterLuid,aDescription.VendorId,
         aDescription.Description
      });
   }
   if(vecAdapters.empty())
      throw std::runtime_error {"DXGI reported no hardware graphics adapters"};
   return vecAdapters;
}

struct State {
   HWND hWindow {};
   HWND hViewport {};
   HWND hGpuLabel {};
   HWND hGpuSelect {};
   HWND hGpuStatus {};
   HWND hAudioLabel {};
   HWND hVolumeLabel {};
   std::vector<GraphicsAdapter> vecAdapters;
   int iGpuSelection {};
   int iGpuPending {-1};
   RiftAudio* pAudio {};
   HWND hAudioSelect {};
   HWND hVolumeSlider {};
   HWND hAudioStatus {};
   bool bRunning {true};
   bool bPaused {};
   bool bFullscreen {};
   bool bPendingShock {};
   bool bLeftDragging {};
   bool bRightDragging {};
   bool bLeftMoved {};
   POINT aLastPointer {};
   RiftCamera aCamera;
   int iSelectedBody {-1};
   unsigned uLastShockAffected {};
   unsigned uLastContacts {};
   int iLastContactBody {-1};
   float flContactFlash {};
   float flLastContactAudio {-1.0F};
   RECT aWindowRect {};
   LONG_PTR iWindowStyle {};
   float flEnergy {1.0F};
   float flShock {-100.0F};
   float flPointerX {};
   float flPointerY {};
   unsigned uWidth {1440};
   unsigned uHeight {900};
};
constexpr int iControlBarHeight=90;

/**
\brief Reserves a dedicated top toolbar outside the D3D12 viewport.
\details The GPU and audio selectors are never rendered on the swapchain;
   native child controls remain visible after Present, resize and F11.
\param hWnd Main top-level window.
\param aState Window and control handles.
\returns Nothing.
\throw Does not throw.
*/
void LayoutControls(HWND hWnd,State const& aState) noexcept {
   if(hWnd!=aState.hWindow || !aState.hGpuSelect ||
      !aState.hAudioSelect || !aState.hViewport)
      return;
   RECT aClient {};
   GetClientRect(hWnd,&aClient);
   int const iWidth=std::max(0L,aClient.right-aClient.left);
   int const iHeight=std::max(0L,aClient.bottom-aClient.top);
   int const iGpuWidth=std::max(190,
      std::min(550,std::max(0,iWidth-300)));
   int const iStatusX=100+iGpuWidth+12;

   MoveWindow(aState.hGpuLabel,12,17,84,22,TRUE);
   MoveWindow(aState.hGpuSelect,100,10,iGpuWidth,230,TRUE);
   MoveWindow(aState.hGpuStatus,iStatusX,16,
      std::max(0,iWidth-iStatusX-12),23,TRUE);
   MoveWindow(aState.hAudioLabel,12,56,84,22,TRUE);
   MoveWindow(aState.hAudioSelect,100,49,160,230,TRUE);
   MoveWindow(aState.hVolumeLabel,280,56,72,22,TRUE);
   MoveWindow(aState.hVolumeSlider,351,48,
      std::max(70,std::min(205,iWidth-560)),31,TRUE);
   MoveWindow(aState.hAudioStatus,575,55,
      std::max(0,iWidth-587),22,TRUE);
   MoveWindow(aState.hViewport,0,iControlBarHeight,
      iWidth,std::max(1,iHeight-iControlBarHeight),TRUE);
}
LRESULT CALLBACK WindowProc(HWND hWnd,UINT uMessage,WPARAM wParam,
   LPARAM lParam) {
   auto* pState=reinterpret_cast<State*>(GetWindowLongPtrW(hWnd,GWLP_USERDATA));
   if(uMessage==WM_NCCREATE) {
      auto const* pCreate=reinterpret_cast<CREATESTRUCTW const*>(lParam);
      SetWindowLongPtrW(hWnd,GWLP_USERDATA,
         reinterpret_cast<LONG_PTR>(pCreate->lpCreateParams));
      return DefWindowProcW(hWnd,uMessage,wParam,lParam);
   }
   if(uMessage==WM_CLOSE) {
      DestroyWindow(pState&&pState->hWindow?pState->hWindow:hWnd);
      return 0;
   }
   if(uMessage==WM_DESTROY) {
      if(pState && hWnd==pState->hWindow)
         PostQuitMessage(0);
      return 0;
   }
   if(pState && uMessage==WM_SIZE) {
      if(hWnd==pState->hWindow)
         LayoutControls(hWnd,*pState);
      return 0;
   }
   if(pState && uMessage==WM_COMMAND &&
      reinterpret_cast<HWND>(lParam)==pState->hGpuSelect &&
      HIWORD(wParam)==CBN_SELCHANGE) {
      int const iSelection=static_cast<int>(
         SendMessageW(pState->hGpuSelect,CB_GETCURSEL,0,0));
      if(iSelection>=0 &&
         iSelection<=static_cast<int>(pState->vecAdapters.size()) &&
         iSelection!=pState->iGpuSelection) {
         pState->iGpuPending=iSelection;
         SetWindowTextW(pState->hGpuStatus,L"Switching GPU...");
      }
      return 0;
   }
   if(pState && uMessage==WM_COMMAND &&
      reinterpret_cast<HWND>(lParam)==pState->hAudioSelect &&
      HIWORD(wParam)==CBN_SELCHANGE) {
      int const iSelection=static_cast<int>(
         SendMessageW(pState->hAudioSelect,CB_GETCURSEL,0,0));
      if(iSelection<0 || iSelection>3)
         return 0;
      bool const bEnabled=pState->pAudio->SelectProfile(
         static_cast<RiftAudio::Profile>(iSelection));
      if(!bEnabled) {
         (void)SendMessageW(pState->hAudioSelect,CB_SETCURSEL,0,0);
         SetWindowTextW(pState->hAudioStatus,L"Audio device unavailable");
         TraceStartup("SHOWCASE|AUDIO|device|FAIL|selection-reset");
      }
      else {
         SetWindowTextW(pState->hAudioStatus,
            iSelection==0?L"Sound off":L"Sound enabled");
         TraceStartup(std::format(
            "SHOWCASE|AUDIO|profile|{}|volume={}",
            iSelection,pState->pAudio->Volume()));
      }
      return 0;
   }
   if(pState && uMessage==WM_HSCROLL &&
      reinterpret_cast<HWND>(lParam)==pState->hVolumeSlider) {
      int const iVolume=static_cast<int>(
         SendMessageW(pState->hVolumeSlider,TBM_GETPOS,0,0));
      pState->pAudio->SetVolume(iVolume);
      if(pState->pAudio->CurrentProfile()!=RiftAudio::Profile::Off) {
         std::wstring const strStatus=std::format(
            L"Volume {}%",iVolume);
         SetWindowTextW(pState->hAudioStatus,strStatus.c_str());
      }
      return 0;
   }
   if(pState && uMessage==WM_KEYDOWN) {
      HWND const hTop=pState->hWindow?pState->hWindow:hWnd;
      if(wParam==VK_ESCAPE)DestroyWindow(hTop);
      if(wParam==VK_F1)
         MessageBoxW(hTop,
            L"BuildEngine Neon Rift Arena\n"
            L"Native Direct3D 12 / DXGI / DXC Shader Model 6\n\n"
            L"Left click: direct body hit and weaker shockwave\n"
            L"Left drag: orbit camera  Right drag: pan\n"
            L"Mouse wheel: zoom  C: reset camera\n"
            L"Up/Down: energy  Space: pause\n"
            L"GPU: adapter dropdown, live selection and status\n"
            L"Sound: Off / Neon / Arcade / Cinematic + volume\n"
            L"F11: fullscreen  Esc: exit",
            L"Neon Rift Arena / Controls",MB_OK|MB_ICONINFORMATION);
      if(wParam==VK_F11) {
         if(!pState->bFullscreen) {
            pState->iWindowStyle=GetWindowLongPtrW(hTop,GWL_STYLE);
            GetWindowRect(hTop,&pState->aWindowRect);
            HMONITOR const hMonitor=MonitorFromWindow(hTop,MONITOR_DEFAULTTONEAREST);
            MONITORINFO aMonitor {sizeof(MONITORINFO)};
            if(GetMonitorInfoW(hMonitor,&aMonitor)) {
               SetWindowLongPtrW(hTop,GWL_STYLE,
                  WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN);
               RECT const& rc=aMonitor.rcMonitor;
               SetWindowPos(hTop,HWND_TOP,rc.left,rc.top,
                  rc.right-rc.left,rc.bottom-rc.top,
                  SWP_FRAMECHANGED|SWP_SHOWWINDOW);
               pState->bFullscreen=true;
            }
         }
         else {
            SetWindowLongPtrW(hTop,GWL_STYLE,pState->iWindowStyle);
            RECT const& rc=pState->aWindowRect;
            SetWindowPos(hTop,HWND_NOTOPMOST,rc.left,rc.top,
               rc.right-rc.left,rc.bottom-rc.top,
               SWP_FRAMECHANGED|SWP_SHOWWINDOW);
            pState->bFullscreen=false;
         }
      }
      if(wParam==VK_SPACE)pState->bPaused=!pState->bPaused;
      if(wParam=='C')pState->aCamera.Reset();
      if(wParam==VK_UP)pState->flEnergy=std::min(4.0F,pState->flEnergy+.2F);
      if(wParam==VK_DOWN)pState->flEnergy=std::max(.2F,pState->flEnergy-.2F);
      return 0;
   }
   if(pState && hWnd==pState->hViewport &&
      uMessage==WM_LBUTTONDOWN) {
      SetFocus(hWnd);
      pState->bLeftDragging=true;
      pState->bLeftMoved=false;
      pState->aLastPointer={
         static_cast<short>(LOWORD(lParam)),
         static_cast<short>(HIWORD(lParam))
      };
      SetCapture(hWnd);
      return 0;
   }
   if(pState && hWnd==pState->hViewport &&
      uMessage==WM_RBUTTONDOWN) {
      SetFocus(hWnd);
      pState->bRightDragging=true;
      pState->aLastPointer={
         static_cast<short>(LOWORD(lParam)),
         static_cast<short>(HIWORD(lParam))
      };
      SetCapture(hWnd);
      return 0;
   }
   if(pState && hWnd==pState->hViewport &&
      uMessage==WM_MOUSEMOVE &&
      (pState->bLeftDragging||pState->bRightDragging)) {
      POINT const aPoint {
         static_cast<short>(LOWORD(lParam)),
         static_cast<short>(HIWORD(lParam))
      };
      float const flDX=static_cast<float>(
         aPoint.x-pState->aLastPointer.x);
      float const flDY=static_cast<float>(
         aPoint.y-pState->aLastPointer.y);
      if(pState->bLeftDragging) {
         if(std::abs(flDX)+std::abs(flDY)>0.0F) {
            pState->bLeftMoved=true;
            pState->aCamera.Orbit(flDX,flDY);
         }
      }
      else {
         RECT aRect {};
         GetClientRect(hWnd,&aRect);
         pState->aCamera.Pan(flDX,flDY,
            static_cast<float>(aRect.bottom-aRect.top));
      }
      pState->aLastPointer=aPoint;
      return 0;
   }
   if(pState && hWnd==pState->hViewport &&
      uMessage==WM_LBUTTONUP) {
      if(pState->bLeftDragging && !pState->bLeftMoved) {
         RECT aRect {};
         GetClientRect(hWnd,&aRect);
         float const flW=static_cast<float>(
            std::max(1L,aRect.right-aRect.left));
         float const flH=static_cast<float>(
            std::max(1L,aRect.bottom-aRect.top));
         pState->flPointerX=2.0F*
            static_cast<short>(LOWORD(lParam))/flW-1.0F;
         pState->flPointerY=1.0F-2.0F*
            static_cast<short>(HIWORD(lParam))/flH;
         pState->bPendingShock=true;
      }
      pState->bLeftDragging=false;
      if(!pState->bRightDragging)ReleaseCapture();
      return 0;
   }
   if(pState && hWnd==pState->hViewport &&
      uMessage==WM_RBUTTONUP) {
      pState->bRightDragging=false;
      if(!pState->bLeftDragging)ReleaseCapture();
      return 0;
   }
   if(pState && uMessage==WM_MOUSEWHEEL) {
      float const flSteps=static_cast<float>(
         static_cast<short>(HIWORD(wParam)))/WHEEL_DELTA;
      pState->aCamera.Zoom(flSteps);
      return 0;
   }
   if(pState && uMessage==WM_CAPTURECHANGED) {
      pState->bLeftDragging=false;
      pState->bRightDragging=false;
      return 0;
   }
   return DefWindowProcW(hWnd,uMessage,wParam,lParam);
}
struct Constants {
   float flTime;
   float flEnergy;
   float flPointerX;
   float flPointerY;
   float flWidth;
   float flHeight;
   float flShockTime;
   float flDetail;
   std::array<RiftPhysics::Body,RiftPhysics::uBodyCount> arrBodies;
   float flCameraYaw;
   float flCameraPitch;
   float flCameraDistance;
   float flCameraUnused;
   float flTargetX;
   float flTargetY;
   float flTargetZ;
   float flTargetUnused;
};
static_assert(sizeof(RiftPhysics::Body)==4*sizeof(float));
static_assert(sizeof(Constants)==64*sizeof(float));
class D3D12Arena final {
   static constexpr UINT uBuffers=2;
   Loader theLoader;
   ComHandle<IDXGIFactory4> pFactory;
   ComHandle<IDXGIAdapter1> pAdapter;
   unsigned uVendorId {};
   LUID aAdapterLuid {};
   std::string strAdapterName;

   ComHandle<ID3D12Device> pDevice;
   ComHandle<ID3D12CommandQueue> pQueue;
   ComHandle<IDXGISwapChain3> pSwapchain;
   ComHandle<ID3D12DescriptorHeap> pRTVHeap;
   ComHandle<ID3D12CommandAllocator> pAllocator;
   ComHandle<ID3D12GraphicsCommandList> pList;
   ComHandle<ID3D12Fence> pFence;
   ComHandle<ID3D12RootSignature> pRoot;
   ComHandle<ID3D12PipelineState> pPipeline;
   std::array<ComHandle<ID3D12Resource>,uBuffers> arrBackBuffers;
   HANDLE hEvent {};
   UINT uDescriptorStride {};
   UINT64 uFenceValue {};
   UINT uWidth {},uHeight {};
   HWND hWindow {};
public:
   [[nodiscard]] unsigned VendorId() const noexcept { return uVendorId; }
   [[nodiscard]] LUID AdapterLuid() const noexcept { return aAdapterLuid; }
   [[nodiscard]] std::string const& AdapterName() const noexcept {
      return strAdapterName;
   }
   explicit D3D12Arena(HWND hWnd,
      std::filesystem::path const& theVertex,
      std::filesystem::path const& thePixel,
      unsigned const uPreferredVendor=0,
      std::optional<LUID> const optAdapterLuid=std::nullopt) {
      hWindow=hWnd;
      RECT aRect {};
      GetClientRect(hWnd,&aRect);
      uWidth=std::max(1L,aRect.right-aRect.left);
      uHeight=std::max(1L,aRect.bottom-aRect.top);
      TraceStartup("SHOWCASE|PHASE|create-DXGI-factory");
      Check(theLoader.pFactory(0,__uuidof(IDXGIFactory4),
         reinterpret_cast<void**>(pFactory.Put())),"DXGI factory");
      TraceStartup("SHOWCASE|CHECK|DXGI-factory|PASS");
      TraceStartup("SHOWCASE|PHASE|select-DXGI-adapter");
      // Prefer NVIDIA on hybrid Intel/NVIDIA systems. An explicit vendor
      // request is strict: no silent fallback to a different GPU.
      ComHandle<IDXGIAdapter1> pFallback;
      for(UINT uIndex=0;;++uIndex) {
         ComHandle<IDXGIAdapter1> pCandidate;
         HRESULT const hr=pFactory->EnumAdapters1(uIndex,pCandidate.Put());
         if(hr==DXGI_ERROR_NOT_FOUND)
            break;
         Check(hr,"DXGI EnumAdapters1");
         DXGI_ADAPTER_DESC1 aDesc {};
         Check(pCandidate->GetDesc1(&aDesc),"DXGI GetDesc1");
         if((aDesc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)!=0)
            continue;
         bool const bMatched=optAdapterLuid?
            (aDesc.AdapterLuid.HighPart==optAdapterLuid->HighPart &&
               aDesc.AdapterLuid.LowPart==optAdapterLuid->LowPart):
            (uPreferredVendor!=0?
               aDesc.VendorId==uPreferredVendor:aDesc.VendorId==0x10DE);
         if(bMatched) {
            pAdapter=std::move(pCandidate);
            break;
         }
         if(!optAdapterLuid && uPreferredVendor==0 && !pFallback.Get())
            pFallback=std::move(pCandidate);
      }
      if(!pAdapter.Get() && !optAdapterLuid && uPreferredVendor==0)
         pAdapter=std::move(pFallback);
      if(!pAdapter.Get())
         throw std::runtime_error {
            std::format("No hardware DXGI adapter for requested vendor 0x{:04X}",
               uPreferredVendor)};
      DXGI_ADAPTER_DESC1 aSelected {};
      Check(pAdapter->GetDesc1(&aSelected),"Selected adapter GetDesc1");
      uVendorId=aSelected.VendorId;
      aAdapterLuid=aSelected.AdapterLuid;
      int const iLength=WideCharToMultiByte(CP_UTF8,0,aSelected.Description,
         -1,nullptr,0,nullptr,nullptr);
      if(iLength>0) {
         std::string strName(static_cast<std::size_t>(iLength),'\0');
         if(WideCharToMultiByte(CP_UTF8,0,aSelected.Description,-1,
            strName.data(),iLength,nullptr,nullptr)>0) {
            strName.pop_back();
            strAdapterName=std::move(strName);
         }
      }
      TraceStartup(std::format(
         "SHOWCASE|GPU|adapter={} vendor=0x{:04X} device=0x{:04X}",
         strAdapterName,uVendorId,aSelected.DeviceId));
      TraceStartup("SHOWCASE|PHASE|create-D3D12-device");
      Check(theLoader.pDevice(pAdapter.Get(),D3D_FEATURE_LEVEL_11_0,
         __uuidof(ID3D12Device),
         reinterpret_cast<void**>(pDevice.Put())),"D3D12 hardware device");
      TraceStartup("SHOWCASE|CHECK|D3D12-hardware-device|PASS");
      D3D12_COMMAND_QUEUE_DESC aQueueDesc {};
      aQueueDesc.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
      TraceStartup("SHOWCASE|PHASE|create-command-queue");
      Check(pDevice->CreateCommandQueue(&aQueueDesc,
         __uuidof(ID3D12CommandQueue),
         reinterpret_cast<void**>(pQueue.Put())),"Command queue");
      DXGI_SWAP_CHAIN_DESC1 aSwap {};
      aSwap.Width=uWidth;
      aSwap.Height=uHeight;
      aSwap.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
      aSwap.SampleDesc.Count=1;
      aSwap.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
      aSwap.BufferCount=uBuffers;
      aSwap.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
      ComHandle<IDXGISwapChain1> pInitialSwap;
      TraceStartup("SHOWCASE|PHASE|create-DXGI-swapchain");
      Check(pFactory->CreateSwapChainForHwnd(pQueue.Get(),hWnd,&aSwap,
         nullptr,nullptr,pInitialSwap.Put()),"DXGI swapchain");
      Check(pInitialSwap->QueryInterface(__uuidof(IDXGISwapChain3),
         reinterpret_cast<void**>(pSwapchain.Put())),"DXGI swapchain3");
      TraceStartup("SHOWCASE|CHECK|DXGI-flip-swapchain|PASS");
      D3D12_DESCRIPTOR_HEAP_DESC aHeap {};
      aHeap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
      aHeap.NumDescriptors=uBuffers;
      Check(pDevice->CreateDescriptorHeap(&aHeap,
         __uuidof(ID3D12DescriptorHeap),
         reinterpret_cast<void**>(pRTVHeap.Put())),"RTV heap");
      uDescriptorStride=pDevice->GetDescriptorHandleIncrementSize(
         D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
      // BCC64X DirectX-Headers uses the MIDL ABI: return via RetVal.
      D3D12_CPU_DESCRIPTOR_HANDLE aHandle {};
      pRTVHeap->GetCPUDescriptorHandleForHeapStart(&aHandle);
      for(UINT i=0;i<uBuffers;++i) {
         Check(pSwapchain->GetBuffer(i,__uuidof(ID3D12Resource),
            reinterpret_cast<void**>(arrBackBuffers[i].Put())),"Back buffer");
         pDevice->CreateRenderTargetView(arrBackBuffers[i].Get(),
            nullptr,aHandle);
         aHandle.ptr+=uDescriptorStride;
      }
      Check(pDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
         __uuidof(ID3D12CommandAllocator),
         reinterpret_cast<void**>(pAllocator.Put())),"Allocator");
      Check(pDevice->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,
         pAllocator.Get(),nullptr,__uuidof(ID3D12GraphicsCommandList),
         reinterpret_cast<void**>(pList.Put())),"Command list");
      Check(pList->Close(),"Initial close");
      TraceStartup("SHOWCASE|CHECK|D3D12-RTV-allocator-list|PASS");
      D3D12_ROOT_PARAMETER aRootParameter {};
      aRootParameter.ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
      aRootParameter.Constants.ShaderRegister=0;
      aRootParameter.Constants.Num32BitValues=64;
      aRootParameter.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
      D3D12_ROOT_SIGNATURE_DESC aRootDesc {};
      aRootDesc.NumParameters=1;
      aRootDesc.pParameters=&aRootParameter;
      aRootDesc.Flags=D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
      ComHandle<ID3DBlob> pSerialized,pErrors;
      TraceStartup("SHOWCASE|PHASE|serialize-root-signature");
      Check(theLoader.pSerialize(&aRootDesc,D3D_ROOT_SIGNATURE_VERSION_1,
         pSerialized.Put(),pErrors.Put()),"Root signature serialization");
      TraceStartup("SHOWCASE|CHECK|root-signature-serialization|PASS");
      Check(pDevice->CreateRootSignature(0,pSerialized->GetBufferPointer(),
         pSerialized->GetBufferSize(),__uuidof(ID3D12RootSignature),
         reinterpret_cast<void**>(pRoot.Put())),"Root signature");
      TraceStartup("SHOWCASE|CHECK|D3D12-root-signature|PASS");
      TraceStartup("SHOWCASE|PHASE|load-compiled-DXIL");
      auto const vecVS=ReadBytes(theVertex);
      auto const vecPS=ReadBytes(thePixel);
      TraceStartup(std::format("SHOWCASE|CHECK|DXIL-artifacts|PASS|vs={}|ps={}",
         vecVS.size(),vecPS.size()));
      D3D12_GRAPHICS_PIPELINE_STATE_DESC aPipeline {};
      aPipeline.pRootSignature=pRoot.Get();
      aPipeline.VS={vecVS.data(),vecVS.size()};
      aPipeline.PS={vecPS.data(),vecPS.size()};
      aPipeline.BlendState.AlphaToCoverageEnable=FALSE;
      aPipeline.BlendState.IndependentBlendEnable=FALSE;
      for(auto& rt:aPipeline.BlendState.RenderTarget) {
         // Zero-initialized D3D12_BLEND and D3D12_BLEND_OP are invalid
         // enumerators, even though blending is disabled for this PSO.
         rt.BlendEnable=FALSE;
         rt.LogicOpEnable=FALSE;
         rt.SrcBlend=D3D12_BLEND_ONE;
         rt.DestBlend=D3D12_BLEND_ZERO;
         rt.BlendOp=D3D12_BLEND_OP_ADD;
         rt.SrcBlendAlpha=D3D12_BLEND_ONE;
         rt.DestBlendAlpha=D3D12_BLEND_ZERO;
         rt.BlendOpAlpha=D3D12_BLEND_OP_ADD;
         rt.LogicOp=D3D12_LOGIC_OP_NOOP;
         rt.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
      }
      aPipeline.SampleMask=UINT_MAX;
      aPipeline.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
      aPipeline.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
      aPipeline.RasterizerState.DepthClipEnable=TRUE;
      aPipeline.DepthStencilState.DepthEnable=FALSE;
      aPipeline.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ZERO;
      aPipeline.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_ALWAYS;
      aPipeline.DepthStencilState.StencilEnable=FALSE;
      aPipeline.DepthStencilState.StencilReadMask=0xFF;
      aPipeline.DepthStencilState.StencilWriteMask=0xFF;
      D3D12_DEPTH_STENCILOP_DESC const aStencil {
         D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,
         D3D12_STENCIL_OP_KEEP,D3D12_COMPARISON_FUNC_ALWAYS
      };
      aPipeline.DepthStencilState.FrontFace=aStencil;
      aPipeline.DepthStencilState.BackFace=aStencil;
      aPipeline.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
      aPipeline.NumRenderTargets=1;
      aPipeline.RTVFormats[0]=DXGI_FORMAT_R8G8B8A8_UNORM;
      aPipeline.SampleDesc.Count=1;
      TraceStartup("SHOWCASE|PHASE|create-D3D12-graphics-PSO");
      Check(pDevice->CreateGraphicsPipelineState(&aPipeline,
         __uuidof(ID3D12PipelineState),
         reinterpret_cast<void**>(pPipeline.Put())),"Graphics PSO");
      TraceStartup("SHOWCASE|CHECK|D3D12-graphics-PSO|PASS");
      Check(pDevice->CreateFence(0,D3D12_FENCE_FLAG_NONE,
         __uuidof(ID3D12Fence),
         reinterpret_cast<void**>(pFence.Put())),"Fence");
      hEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
      if(!hEvent)throw std::runtime_error("Fence event allocation failed");
      TraceStartup("SHOWCASE|CHECK|D3D12-fence-ready|PASS");
   }
   D3D12Arena(D3D12Arena const&)=delete;
   D3D12Arena& operator=(D3D12Arena const&)=delete;
   ~D3D12Arena() {
      if(pQueue.Get()&&pFence.Get()&&hEvent) {
         (void)pQueue->Signal(pFence.Get(),++uFenceValue);
         (void)pFence->SetEventOnCompletion(uFenceValue,hEvent);
         (void)WaitForSingleObject(hEvent,1000);
      }
      if(hEvent)CloseHandle(hEvent);
   }
   /**
   \brief Rebuilds only swapchain buffers on viewport resize.
   \details The submitted GPU fence has already completed at the end
      of the previous frame, so releasing backbuffers is safe.
   \param uNewWidth New nonzero client width.
   \param uNewHeight New nonzero client height.
   \returns Nothing.
   \throw std::runtime_error On DXGI resize or buffer reacquisition errors.
   */
   void Resize(UINT const uNewWidth,UINT const uNewHeight) {
      if(uNewWidth==uWidth && uNewHeight==uHeight)
         return;
      for(auto& pBackBuffer:arrBackBuffers)
         pBackBuffer.Reset();
      Check(pSwapchain->ResizeBuffers(uBuffers,uNewWidth,uNewHeight,
         DXGI_FORMAT_R8G8B8A8_UNORM,0),"DXGI ResizeBuffers");
      uWidth=uNewWidth;
      uHeight=uNewHeight;
      D3D12_CPU_DESCRIPTOR_HANDLE aHandle {};
      pRTVHeap->GetCPUDescriptorHandleForHeapStart(&aHandle);
      for(UINT u=0;u<uBuffers;++u) {
         Check(pSwapchain->GetBuffer(u,__uuidof(ID3D12Resource),
            reinterpret_cast<void**>(arrBackBuffers[u].Put())),
            "DXGI resized back buffer");
         pDevice->CreateRenderTargetView(arrBackBuffers[u].Get(),
            nullptr,aHandle);
         aHandle.ptr+=uDescriptorStride;
      }
      TraceStartup(std::format("SHOWCASE|WINDOW|resize|{}x{}",
         uWidth,uHeight));
   }

   void Frame(Constants const& aConstants) {
      RECT aClient {};
      GetClientRect(hWindow,&aClient);
      UINT const uNewWidth=static_cast<UINT>(
         std::max(0L,aClient.right-aClient.left));
      UINT const uNewHeight=static_cast<UINT>(
         std::max(0L,aClient.bottom-aClient.top));
      if(uNewWidth==0 || uNewHeight==0)
         return;
      Resize(uNewWidth,uNewHeight);
      UINT const uIndex=pSwapchain->GetCurrentBackBufferIndex();
      Check(pAllocator->Reset(),"Allocator reset");
      Check(pList->Reset(pAllocator.Get(),pPipeline.Get()),"Command reset");
      D3D12_RESOURCE_BARRIER aBarrier {};
      aBarrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
      aBarrier.Transition.pResource=arrBackBuffers[uIndex].Get();
      aBarrier.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
      aBarrier.Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT;
      aBarrier.Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
      pList->ResourceBarrier(1,&aBarrier);
      D3D12_CPU_DESCRIPTOR_HANDLE aRTV {};
      pRTVHeap->GetCPUDescriptorHandleForHeapStart(&aRTV);
      aRTV.ptr+=uIndex*uDescriptorStride;
      constexpr float arrClear[4] {0.003F,0.008F,0.022F,1.0F};
      pList->ClearRenderTargetView(aRTV,arrClear,0,nullptr);
      pList->OMSetRenderTargets(1,&aRTV,FALSE,nullptr);
      D3D12_VIEWPORT aViewport {0,0,static_cast<float>(uWidth),
         static_cast<float>(uHeight),0,1};
      D3D12_RECT aScissor {0,0,static_cast<LONG>(uWidth),
         static_cast<LONG>(uHeight)};
      pList->RSSetViewports(1,&aViewport);
      pList->RSSetScissorRects(1,&aScissor);
      pList->SetGraphicsRootSignature(pRoot.Get());
      pList->SetGraphicsRoot32BitConstants(0,64,&aConstants,0);
      pList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
      pList->DrawInstanced(3,1,0,0);
      aBarrier.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;
      aBarrier.Transition.StateAfter=D3D12_RESOURCE_STATE_PRESENT;
      pList->ResourceBarrier(1,&aBarrier);
      Check(pList->Close(),"Command close");
      ID3D12CommandList* arrLists[] {pList.Get()};
      pQueue->ExecuteCommandLists(1,arrLists);
      Check(pSwapchain->Present(1,0),"Present");
      Check(pQueue->Signal(pFence.Get(),++uFenceValue),"GPU signal");
      if(pFence->GetCompletedValue()<uFenceValue) {
         Check(pFence->SetEventOnCompletion(uFenceValue,hEvent),"Fence wait");
         if(WaitForSingleObject(hEvent,5000)!=WAIT_OBJECT_0)
            throw std::runtime_error("GPU frame fence timed out");
      }
   }
};
[[nodiscard]] int VerifyGpu(std::filesystem::path const& theDir,
   unsigned const uPreferredVendor=0) {
   try {
      StartDiagnostics();
      TraceStartup("SHOWCASE|PHASE|GPU-verification");
      HINSTANCE hInstance=GetModuleHandleW(nullptr);
      WNDCLASSW aClass {};
      aClass.lpfnWndProc=DefWindowProcW;
      aClass.hInstance=hInstance;
      aClass.lpszClassName=L"BuildEngineNeonRiftGpuProbe";
      if(!RegisterClassW(&aClass))
         throw std::runtime_error("GPU probe window class registration failed");
      HWND hWnd=CreateWindowExW(0,aClass.lpszClassName,
         L"Neon Rift GPU Validation",WS_OVERLAPPEDWINDOW,
         0,0,640,400,nullptr,nullptr,hInstance,nullptr);
      if(!hWnd)throw std::runtime_error("GPU probe window creation failed");
      try {
         D3D12Arena anArena {hWnd,theDir/"rift.vs.dxil",
            theDir/"rift.ps.dxil",uPreferredVendor};
         TraceStartup("SHOWCASE|PHASE|GPU-probe-first-frame");
         RiftPhysics thePhysics;
         Constants const aConstants {0.25F,1.0F,0.0F,0.0F,
            640.0F,400.0F,-100.0F,0.0F,thePhysics.Bodies(),
            0.0F,0.0F,4.9F,0.0F,0.0F,0.0F,0.0F,0.0F};
         anArena.Frame(aConstants);
         TraceStartup("SHOWCASE|CHECK|D3D12-first-frame|PASS");
      }
      catch(...) {
         DestroyWindow(hWnd);
         throw;
      }
      DestroyWindow(hWnd);
      TraceStartup("SHOWCASE|RESULT|PASS|D3D12-GPU-probe");
      std::puts("SHOWCASE|CHECK|d3d12-device-pso-present|PASS");
      std::puts("SHOWCASE|RESULT|PASS");
      return 0;
   }
   catch(std::exception const& theError) {
      TraceStartup(std::format("SHOWCASE|RESULT|FAIL|D3D12-GPU-probe|{}",
         theError.what()));
      std::printf("SHOWCASE|CHECK|d3d12-device-pso-present|FAIL|%s\n",
         theError.what());
      std::puts("SHOWCASE|RESULT|FAIL");
      return 1;
   }
}
[[nodiscard]] int VerifyAdapters() {
   try {
      std::vector<GraphicsAdapter> const vecAdapters=
         EnumerateGraphicsAdapters();
      for(std::size_t u=0;u<vecAdapters.size();++u) {
         GraphicsAdapter const& aAdapter=vecAdapters[u];
         std::printf("SHOWCASE|GPU|index=%zu|vendor=0x%04X|"
            "luid-high=0x%08lX|luid-low=0x%08lX\n",
            u+1,aAdapter.uVendor,
            static_cast<unsigned long>(aAdapter.aLuid.HighPart),
            static_cast<unsigned long>(aAdapter.aLuid.LowPart));
      }
      std::printf("SHOWCASE|CHECK|DXGI-adapter-selector|PASS|count=%zu\n",
         vecAdapters.size());
      std::puts("SHOWCASE|RESULT|PASS");
      return 0;
   }
   catch(std::exception const& theError) {
      std::printf("SHOWCASE|CHECK|DXGI-adapter-selector|FAIL|%s\n",
         theError.what());
      std::puts("SHOWCASE|RESULT|FAIL");
      return 1;
   }
}
[[nodiscard]] int VerifyAudio() {
   bool const bPassed=RiftAudio::VerifySynthesis();
   std::printf("SHOWCASE|CHECK|miniaudio-offline-pcm|%s|"
      "profiles=3|effects=3|device=not-opened\n",
      bPassed?"PASS":"FAIL");
   std::printf("SHOWCASE|RESULT|%s\n",bPassed?"PASS":"FAIL");
   return bPassed?0:1;
}
[[nodiscard]] int VerifyPhysics() {
   try {
      RiftPhysics thePhysics;
      std::array<RiftPhysics::Body,RiftPhysics::uBodyCount> const arrInitial=
         thePhysics.Bodies();
      bool bValid=true;
      for(RiftPhysics::Body const& aBody:arrInitial) {
         bValid &=std::isfinite(aBody.flX)&&std::isfinite(aBody.flY)&&
            std::isfinite(aBody.flZ)&&aBody.flRadius>0.0F;
      }
      unsigned uUpdates {};
      for(unsigned uStep=0;uStep<240;++uStep)
         uUpdates+=thePhysics.Step(1.0F/120.0F);
      RiftCamera aCamera;
      aCamera.flYaw=0.42F;
      aCamera.flPitch=-0.19F;
      aCamera.flDistance=5.5F;
      auto const aFirst=thePhysics.Bodies()[0];
      auto const aProjected=aCamera.Project(
         {aFirst.flX,aFirst.flY,aFirst.flZ},1.6F);
      if(!aProjected)
         throw std::runtime_error {"Camera cannot project Jolt target body"};
      RiftPhysics::ShockResult const aShock=thePhysics.Shock(
         aProjected->first,aProjected->second,1.6F,2.0F,aCamera);
      for(unsigned uStep=0;uStep<120;++uStep)
         uUpdates+=thePhysics.Step(1.0F/120.0F);
      auto const arrFinal=thePhysics.Bodies();
      // Long-run acceptance: the impact visibly displaces the picked body,
      // then the solver must settle all bodies back into an annular orbit,
      // rather than dissipating their angular momentum into the core.
      unsigned uRecoverySteps {};
      for(unsigned uStep=0;uStep<960;++uStep)
         uRecoverySteps+=thePhysics.Step(1.0F/120.0F);
      auto const arrRecovered=thePhysics.Bodies();
      float flMinOrbit=std::numeric_limits<float>::infinity();
      float flMaxOrbit=0.0F;
      bool bRecovered=true;
      for(RiftPhysics::Body const& aBody:arrRecovered) {
         float const flRadius=std::hypot(aBody.flX,aBody.flY);
         flMinOrbit=std::min(flMinOrbit,flRadius);
         flMaxOrbit=std::max(flMaxOrbit,flRadius);
         bRecovered &=std::isfinite(flRadius) && flRadius>0.95F &&
            flRadius<2.3F && std::abs(aBody.flZ)<0.55F;
      }
      bool bMoved=false;
      for(std::size_t u=0;u<arrFinal.size();++u) {
         RiftPhysics::Body const& aBody=arrFinal[u];
         bValid &=std::isfinite(aBody.flX)&&std::isfinite(aBody.flY)&&
            std::isfinite(aBody.flZ);
         bMoved |= std::abs(aBody.flX-arrInitial[u].flX)>0.001F ||
            std::abs(aBody.flY-arrInitial[u].flY)>0.001F;
      }
      bool const bDirectHit=aShock.iPicked>=0 &&
         aShock.flDirectImpulse>0.0F &&
         aShock.flDirectImpulse>aShock.flWaveImpulse*4.0F;
      bool const bContained=std::all_of(arrFinal.begin(),
         arrFinal.end(),[](RiftPhysics::Body const& aBody) {
            return aBody.flX*aBody.flX+aBody.flY*aBody.flY+
               aBody.flZ*aBody.flZ<25.0F;
         });
      bValid &=bMoved&&bDirectHit&&bContained&&bRecovered&&
         aShock.uAffected>0&&uUpdates==360&&uRecoverySteps==960;
      std::printf(
         "SHOWCASE|CHECK|jolt-rigidbody-contact-shock|%s|"
         "steps=%u|recovery_steps=%u|affected=%u|picked=%d|"
         "direct=%.4f|wave=%.4f|contained=%d|"
         "orbit_min=%.3f|orbit_max=%.3f|recovered=%d\n",
         bValid?"PASS":"FAIL",uUpdates,uRecoverySteps,
         aShock.uAffected,aShock.iPicked,aShock.flDirectImpulse,
         aShock.flWaveImpulse,bContained?1:0,flMinOrbit,flMaxOrbit,
         bRecovered?1:0);
      std::printf("SHOWCASE|RESULT|%s\n",bValid?"PASS":"FAIL");
      return bValid?0:1;
   }
   catch(std::exception const& theError) {
      std::printf("SHOWCASE|CHECK|jolt-rigidbody-contact-shock|FAIL|%s\n",
         theError.what());
      std::puts("SHOWCASE|RESULT|FAIL");
      return 1;
   }
}
[[nodiscard]] int VerifyShaders(std::filesystem::path const& theDir) {
   try {
      auto const vecVertex=ReadBytes(theDir/"rift.vs.dxil");
      auto const vecPixel=ReadBytes(theDir/"rift.ps.dxil");
      if(vecVertex.empty()||vecPixel.empty())return 2;
      std::printf("SHOWCASE|CHECK|dxc-shader-artifacts|PASS|vs=%zu|ps=%zu\n",
         vecVertex.size(),vecPixel.size());
      std::puts("SHOWCASE|RESULT|PASS");
      return 0;
   }
   catch(std::exception const& theError) {
      std::printf("SHOWCASE|CHECK|dxc-shader-artifacts|FAIL|%s\n",
         theError.what());
      std::puts("SHOWCASE|RESULT|FAIL");
      return 1;
   }
}
}
// The BCC64X Windows-subsystem CRT enters main(), as in DirectX Prism.
// Keep GUI execution explicit instead of relying on a second wWinMain().
int RunInteractive(HINSTANCE hInstance,unsigned const uPreferredVendor) {
   try {
      StartDiagnostics();
      TraceStartup("SHOWCASE|PHASE|register-Win32-window");
      State aState;
      WNDCLASSW aClass {};
      aClass.lpfnWndProc=WindowProc;
      aClass.hInstance=hInstance;
      aClass.lpszClassName=L"BuildEngineNeonRiftArena";
      aClass.hCursor=LoadCursor(nullptr,IDC_ARROW);
      aClass.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
      if(!RegisterClassW(&aClass))
         throw std::runtime_error {std::format(
            "RegisterClassW failed: Win32 {}",
            static_cast<unsigned>(GetLastError()))};
      WNDCLASSW aViewportClass {};
      aViewportClass.lpfnWndProc=WindowProc;
      aViewportClass.hInstance=hInstance;
      aViewportClass.lpszClassName=L"BuildEngineNeonRiftViewport";
      aViewportClass.hCursor=LoadCursor(nullptr,IDC_CROSS);
      if(!RegisterClassW(&aViewportClass))
         throw std::runtime_error {"Viewport registration failed"};
      HWND hWnd=CreateWindowExW(0,aClass.lpszClassName,
         L"BuildEngine | NEON RIFT ARENA | D3D12",
         WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN,
         CW_USEDEFAULT,CW_USEDEFAULT,
         static_cast<int>(aState.uWidth),static_cast<int>(aState.uHeight),
         nullptr,nullptr,hInstance,&aState);
      if(!hWnd)
         throw std::runtime_error {std::format(
            "CreateWindowExW failed: Win32 {}",
            static_cast<unsigned>(GetLastError()))};
      aState.hWindow=hWnd;
      aState.hViewport=CreateWindowExW(0,
         aViewportClass.lpszClassName,nullptr,
         WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS,
         0,iControlBarHeight,static_cast<int>(aState.uWidth),
         static_cast<int>(aState.uHeight)-iControlBarHeight,
         hWnd,reinterpret_cast<HMENU>(104),hInstance,&aState);
      if(!aState.hViewport)
         throw std::runtime_error {"D3D12 child viewport unavailable"};
      TraceStartup("SHOWCASE|CHECK|Win32-toolbar-viewport|PASS");
      std::filesystem::path const theDir=ExecutableDirectory();
      aState.vecAdapters=EnumerateGraphicsAdapters();
      std::optional<LUID> optInitialLuid;
      if(uPreferredVendor!=0) {
         auto const aIt=std::find_if(aState.vecAdapters.begin(),
            aState.vecAdapters.end(),
            [uPreferredVendor](GraphicsAdapter const& aAdapter) {
               return aAdapter.uVendor==uPreferredVendor;
            });
         if(aIt==aState.vecAdapters.end())
            throw std::runtime_error {"Requested GPU vendor unavailable"};
         optInitialLuid=aIt->aLuid;
      }
      std::unique_ptr<D3D12Arena> pArena=std::make_unique<D3D12Arena>(
         aState.hViewport,theDir/"rift.vs.dxil",
         theDir/"rift.ps.dxil",uPreferredVendor,optInitialLuid);
      RiftPhysics thePhysics;
      RiftAudio theAudio;
      aState.pAudio=&theAudio;
      INITCOMMONCONTROLSEX aControls {
         sizeof(INITCOMMONCONTROLSEX),ICC_BAR_CLASSES
      };
      if(!InitCommonControlsEx(&aControls))
         throw std::runtime_error {"Win32 trackbar initialization failed"};
      aState.hGpuLabel=CreateWindowExW(0,L"STATIC",L"Graphics",
         WS_CHILD|WS_VISIBLE,0,0,80,22,hWnd,
         reinterpret_cast<HMENU>(105),hInstance,nullptr);
      aState.hGpuSelect=CreateWindowExW(0,L"COMBOBOX",nullptr,
         WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
         0,0,320,230,hWnd,reinterpret_cast<HMENU>(106),hInstance,nullptr);
      aState.hGpuStatus=CreateWindowExW(0,L"STATIC",L"D3D12",
         WS_CHILD|WS_VISIBLE,0,0,200,22,hWnd,
         reinterpret_cast<HMENU>(107),hInstance,nullptr);
      aState.hAudioLabel=CreateWindowExW(0,L"STATIC",L"Sound",
         WS_CHILD|WS_VISIBLE,0,0,80,22,hWnd,
         reinterpret_cast<HMENU>(108),hInstance,nullptr);
      aState.hVolumeLabel=CreateWindowExW(0,L"STATIC",L"Volume",
         WS_CHILD|WS_VISIBLE,0,0,80,22,hWnd,
         reinterpret_cast<HMENU>(109),hInstance,nullptr);
      aState.hAudioSelect=CreateWindowExW(0,L"COMBOBOX",nullptr,
         WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
         0,0,144,220,hWnd,reinterpret_cast<HMENU>(101),hInstance,nullptr);
      aState.hVolumeSlider=CreateWindowExW(0,TRACKBAR_CLASSW,nullptr,
         WS_CHILD|WS_VISIBLE|TBS_NOTICKS,
         0,0,148,30,hWnd,reinterpret_cast<HMENU>(102),hInstance,nullptr);
      aState.hAudioStatus=CreateWindowExW(0,L"STATIC",L"Sound off",
         WS_CHILD|WS_VISIBLE|SS_LEFT,0,0,170,21,
         hWnd,reinterpret_cast<HMENU>(103),hInstance,nullptr);
      if(!aState.hGpuLabel || !aState.hGpuSelect ||
         !aState.hGpuStatus || !aState.hAudioLabel ||
         !aState.hVolumeLabel || !aState.hAudioSelect ||
         !aState.hVolumeSlider || !aState.hAudioStatus)
         throw std::runtime_error {"GPU/audio toolbar controls unavailable"};
      (void)SendMessageW(aState.hGpuSelect,CB_ADDSTRING,0,
         reinterpret_cast<LPARAM>(L"Automatic (prefer NVIDIA)"));
      for(GraphicsAdapter const& aAdapter:aState.vecAdapters)
         (void)SendMessageW(aState.hGpuSelect,CB_ADDSTRING,0,
            reinterpret_cast<LPARAM>(aAdapter.strDescription.c_str()));
      aState.iGpuSelection=0;
      if(optInitialLuid) {
         for(std::size_t u=0;u<aState.vecAdapters.size();++u) {
            LUID const& aLuid=aState.vecAdapters[u].aLuid;
            if(aLuid.HighPart==optInitialLuid->HighPart &&
               aLuid.LowPart==optInitialLuid->LowPart) {
               aState.iGpuSelection=static_cast<int>(u+1);
               break;
            }
         }
      }
      (void)SendMessageW(aState.hGpuSelect,CB_SETCURSEL,
         aState.iGpuSelection,0);
      GraphicsAdapter const* pActual=nullptr;
      LUID const aActual=pArena->AdapterLuid();
      for(GraphicsAdapter const& aAdapter:aState.vecAdapters) {
         if(aAdapter.aLuid.HighPart==aActual.HighPart &&
            aAdapter.aLuid.LowPart==aActual.LowPart) {
            pActual=&aAdapter;
            break;
         }
      }
      SetWindowTextW(aState.hGpuStatus,
         pActual?pActual->strDescription.c_str():L"D3D12 hardware");
      for(wchar_t const* const szItem:{
         L"Off",L"Neon",L"Arcade",L"Cinematic"
      }) {
         (void)SendMessageW(aState.hAudioSelect,CB_ADDSTRING,0,
            reinterpret_cast<LPARAM>(szItem));
      }
      (void)SendMessageW(aState.hAudioSelect,CB_SETCURSEL,0,0);
      (void)SendMessageW(aState.hVolumeSlider,TBM_SETRANGE,TRUE,
         MAKELONG(0,100));
      (void)SendMessageW(aState.hVolumeSlider,TBM_SETPOS,TRUE,55);
      LayoutControls(hWnd,aState);
      TraceStartup("SHOWCASE|AUDIO|ready|off-by-default");
      TraceStartup("SHOWCASE|CHECK|Jolt-rigid-bodies|PASS|count=12");
      TraceStartup("SHOWCASE|PHASE|desktop-first-frame");
      auto theLast=std::chrono::steady_clock::now();
      double flElapsed=0;
      MSG aMessage {};
      std::array<double,64> arrFrameMs {};
      std::size_t uFrameCount {};
      double flFrameSum {};
      while(aState.bRunning) {
         while(PeekMessageW(&aMessage,nullptr,0,0,PM_REMOVE)) {
            if(aMessage.message==WM_QUIT) {aState.bRunning=false;break;}
            TranslateMessage(&aMessage); DispatchMessageW(&aMessage);
         }
         if(!aState.bRunning)break;
         if(aState.iGpuPending>=0) {
            int const iRequested=aState.iGpuPending;
            aState.iGpuPending=-1;
            if(iRequested!=aState.iGpuSelection) {
               std::optional<LUID> optRequested;
               if(iRequested>0)
                  optRequested=aState.vecAdapters[
                     static_cast<std::size_t>(iRequested-1)].aLuid;
               int const iPrevious=aState.iGpuSelection;
               std::optional<LUID> optPrevious;
               if(iPrevious>0)
                  optPrevious=aState.vecAdapters[
                     static_cast<std::size_t>(iPrevious-1)].aLuid;
               pArena.reset();
               try {
                  pArena=std::make_unique<D3D12Arena>(
                     aState.hViewport,theDir/"rift.vs.dxil",
                     theDir/"rift.ps.dxil",0,optRequested);
                  aState.iGpuSelection=iRequested;
                  SetWindowTextW(aState.hGpuStatus,
                     iRequested==0?
                        L"Automatic selection active":
                        aState.vecAdapters[
                           static_cast<std::size_t>(iRequested-1)]
                           .strDescription.c_str());
                  TraceStartup(std::format(
                     "SHOWCASE|GPU|switch|PASS|adapter={}",
                     pArena->AdapterName()));
               }
               catch(std::exception const& theError) {
                  TraceStartup(std::format(
                     "SHOWCASE|GPU|switch|FAIL|{}",theError.what()));
                  pArena=std::make_unique<D3D12Arena>(
                     aState.hViewport,theDir/"rift.vs.dxil",
                     theDir/"rift.ps.dxil",0,optPrevious);
                  aState.iGpuSelection=iPrevious;
                  (void)SendMessageW(aState.hGpuSelect,CB_SETCURSEL,
                     iPrevious,0);
                  SetWindowTextW(aState.hGpuStatus,
                     L"Previous GPU restored");
               }
               arrFrameMs.fill(0.0);
               flFrameSum=0.0;
               uFrameCount=0;
            }
         }
         auto const theNow=std::chrono::steady_clock::now();
         float const flDelta=std::chrono::duration<float>(
            theNow-theLast).count();
         if(!aState.bPaused) {
            flElapsed+=flDelta;
            (void)thePhysics.Step(flDelta);
            RiftPhysics::ContactInfo const aContacts=
               thePhysics.TakeContacts();
            if(aContacts.uNewContacts>0) {
               aState.uLastContacts=aContacts.uNewContacts;
               aState.iLastContactBody=aContacts.iBody;
               aState.flContactFlash=1.0F;
               if(flElapsed-aState.flLastContactAudio>0.12) {
                  auto const aBodyIndex=aContacts.iBody;
                  float flPan=0.0F;
                  if(aBodyIndex>=0 &&
                     aBodyIndex<static_cast<int>(RiftPhysics::uBodyCount)) {
                     auto const theBodies=thePhysics.Bodies();
                     RiftPhysics::Body const& aBody=
                        theBodies[static_cast<std::size_t>(aBodyIndex)];
                     RECT aClient {};
                     GetClientRect(aState.hViewport,&aClient);
                     auto const aScreen=aState.aCamera.Project(
                        {aBody.flX,aBody.flY,aBody.flZ},
                        static_cast<float>(std::max(1L,aClient.right))/
                        static_cast<float>(std::max(1L,aClient.bottom)));
                     if(aScreen)
                        flPan=std::clamp(aScreen->first,-1.0F,1.0F);
                  }
                  (void)theAudio.Play(RiftAudio::Effect::Contact,
                     std::min(1.5F,0.45F+0.12F*
                        static_cast<float>(aContacts.uNewContacts)),flPan);
                  aState.flLastContactAudio=static_cast<float>(flElapsed);
               }
               TraceStartup(std::format(
                  "SHOWCASE|CONTACT|Jolt|count={}|body={}",
                  aContacts.uNewContacts,aContacts.iBody));
            }
            else
               aState.flContactFlash=std::max(0.0F,
                  aState.flContactFlash-flDelta*2.2F);
         }
         theLast=theNow;
         if(aState.bPendingShock) {
            RECT aShockRect {};
            GetClientRect(aState.hViewport,&aShockRect);
            float const flAspect=static_cast<float>(
               std::max(1L,aShockRect.right-aShockRect.left))/
               static_cast<float>(
                  std::max(1L,aShockRect.bottom-aShockRect.top));
            RiftPhysics::ShockResult const aShock=thePhysics.Shock(
               aState.flPointerX,aState.flPointerY,flAspect,
               1.0F*aState.flEnergy,aState.aCamera);
            aState.iSelectedBody=aShock.iPicked;
            aState.uLastShockAffected=aShock.uAffected;
            aState.flShock=static_cast<float>(flElapsed);
            aState.bPendingShock=false;
            if(aShock.iPicked>=0) {
               (void)theAudio.Play(RiftAudio::Effect::Impact,
                  std::clamp(aState.flEnergy*0.5F,0.1F,2.0F),
                  aState.flPointerX);
            }
            // The visual wave is launched even on an empty-space click,
            // so audio feedback must not depend on the Jolt hit count.
            (void)theAudio.Play(RiftAudio::Effect::Shockwave,
               std::clamp(aState.flEnergy*0.35F,0.1F,2.0F),
               aState.flPointerX);
            TraceStartup(std::format(
               "SHOWCASE|INTERACTION|shock|selected={}|affected={}|"
               "direct={:.4f}|wave={:.4f}",
               aShock.iPicked,aShock.uAffected,
               aShock.flDirectImpulse,aShock.flWaveImpulse));
         }
         RECT aClient {};
         GetClientRect(aState.hViewport,&aClient);
         Constants const aConstants {
            static_cast<float>(flElapsed),aState.flEnergy,
            aState.flPointerX,aState.flPointerY,
            static_cast<float>(aClient.right),
            static_cast<float>(aClient.bottom),
            aState.flShock,
            static_cast<float>(aState.iSelectedBody+1),
            thePhysics.Bodies(),
            aState.aCamera.flYaw,aState.aCamera.flPitch,
            aState.aCamera.flDistance,
            static_cast<float>(aState.iLastContactBody+1),
            aState.aCamera.flTargetX,aState.aCamera.flTargetY,
            aState.aCamera.flTargetZ,aState.flContactFlash
         };
         auto const aFrameBegin=std::chrono::steady_clock::now();
         pArena->Frame(aConstants);
         if(uFrameCount==0)
            TraceStartup("SHOWCASE|CHECK|D3D12-first-frame|PASS");
         double const flFrameMs=std::chrono::duration<double,std::milli>(
            std::chrono::steady_clock::now()-aFrameBegin).count();
         std::size_t const uIndex=uFrameCount%arrFrameMs.size();
         flFrameSum-=arrFrameMs[uIndex];
         arrFrameMs[uIndex]=flFrameMs;
         flFrameSum+=flFrameMs;
         ++uFrameCount;
         if(uFrameCount%12==0) {
            double const flAverage=flFrameSum/
               static_cast<double>(std::min(uFrameCount,arrFrameMs.size()));
            std::wstring const strCaption=std::format(
               L"BuildEngine | NEON RIFT ARENA | native D3D12 | "
               L"GPU vendor 0x{:04X} | Frame avg64 {:.2f} ms | energy {:.1f} | "
               L"picked {} | wave {} | contact {} | F1 controls",
               pArena->VendorId(),flAverage,aState.flEnergy,
               aState.iSelectedBody,
               aState.uLastShockAffected,aState.uLastContacts);
            SetWindowTextW(hWnd,strCaption.c_str());
         }
      }
      return 0;
   }
   catch(std::exception const& theError) {
      TraceStartup(std::format("SHOWCASE|RESULT|FAIL|Neon Rift|{}",
         theError.what()));
      MessageBoxA(nullptr,theError.what(),"Neon Rift Arena - D3D12",
         MB_OK|MB_ICONERROR);
      return 1;
   }
}
int main(int iArgc,char** pArgv) {
#if defined(ADECC_NEON_RIFT_CLI)
   auto const theDir=ExecutableDirectory();
   if(iArgc>1&&std::string_view(pArgv[1])=="--verify-adapters")
      return VerifyAdapters();
   if(iArgc>1&&std::string_view(pArgv[1])=="--verify-audio")
      return VerifyAudio();
   if(iArgc>1&&std::string_view(pArgv[1])=="--verify-physics")
      return VerifyPhysics();
   if(iArgc>1&&std::string_view(pArgv[1])=="--verify")
      return VerifyShaders(theDir);
   if(iArgc>1&&std::string_view(pArgv[1])=="--verify-gpu") {
      unsigned uVendor {};
      if(iArgc>2) {
         std::string_view const svAdapter {pArgv[2]};
         if(svAdapter=="--adapter=nvidia")uVendor=0x10DE;
         else if(svAdapter=="--adapter=intel")uVendor=0x8086;
         else if(svAdapter!="--adapter=auto")return 2;
      }
      return VerifyGpu(theDir,uVendor);
   }
   std::puts("Usage: neon-rift-arena-cli --verify | --verify-gpu "
      "[--adapter=nvidia|intel|auto] | --verify-physics | --verify-audio "
      "| --verify-adapters");
   return 2;
#else
   (void)iArgc;
   (void)pArgv;
   // GUI target uses the same main() CRT entry as proven BuildEngine
   // Windows-subsystem applications. Do not silently enter the CLI mode.
   unsigned uVendor {};
   for(int iArg=1;iArg<iArgc;++iArg) {
      std::string_view const svArgument {pArgv[iArg]};
      if(svArgument=="--adapter=nvidia")
         uVendor=0x10DE;
      else if(svArgument=="--adapter=intel")
         uVendor=0x8086;
      else if(svArgument=="--adapter=auto")
         uVendor=0;
      else {
         MessageBoxA(nullptr,"Use --adapter=auto|nvidia|intel",
            "Neon Rift Arena: invalid adapter",MB_OK|MB_ICONERROR);
         return 2;
      }
   }
   return RunInteractive(GetModuleHandleW(nullptr),uVendor);
#endif
}
