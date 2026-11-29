// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Native WinRT ABI observatory: no ATL, WRL or Windows Kits headers.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <unknwn.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <format>
#include <print>
#include <string>
#include <string_view>
#include <vector>

namespace {
using HString = void*;
using RoInitializeFn = HRESULT (WINAPI*)(unsigned);
using RoUninitializeFn = void (WINAPI*)();
using CreateStringFn = HRESULT (WINAPI*)(wchar_t const*,unsigned,HString*);
using DeleteStringFn = HRESULT (WINAPI*)(HString);
using RawStringFn = wchar_t const* (WINAPI*)(HString,unsigned*);
using ActivateFn = HRESULT (WINAPI*)(HString,void**);
using FactoryFn = HRESULT (WINAPI*)(HString,GUID const&,void**);
inline constexpr GUID IID_Inspectable {0xAF86E2E0,0xB12D,0x4C6A,
   {0x9C,0x5A,0xD7,0xAA,0x65,0x10,0x1E,0x90}};
inline constexpr GUID IID_ActivationFactory {0x00000035,0x0000,0x0000,
   {0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};

struct Inspectable : IUnknown {
   virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG*,IID**) = 0;
   virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HString*) = 0;
   virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int*) = 0;
};
template<typename T> class ComPtr final {
   T* pValue {};
public:
   ComPtr()=default;
   ComPtr(ComPtr const&)=delete;
   ComPtr& operator=(ComPtr const&)=delete;
   ~ComPtr() { if(pValue) pValue->Release(); }
   [[nodiscard]] T** Put() { return &pValue; }
   [[nodiscard]] T* Get() const { return pValue; }
};
struct Runtime final {
   HMODULE hCombase {};
   RoInitializeFn pInitialize {};
   RoUninitializeFn pUninitialize {};
   CreateStringFn pCreate {};
   DeleteStringFn pDelete {};
   RawStringFn pRaw {};
   ActivateFn pActivate {};
   FactoryFn pFactory {};
   bool bInitialized {};
   Runtime() {
      hCombase=LoadLibraryW(L"combase.dll");
      if(hCombase) {
         pInitialize=reinterpret_cast<RoInitializeFn>(
            GetProcAddress(hCombase,"RoInitialize"));
         pUninitialize=reinterpret_cast<RoUninitializeFn>(
            GetProcAddress(hCombase,"RoUninitialize"));
         pCreate=reinterpret_cast<CreateStringFn>(
            GetProcAddress(hCombase,"WindowsCreateString"));
         pDelete=reinterpret_cast<DeleteStringFn>(
            GetProcAddress(hCombase,"WindowsDeleteString"));
         pRaw=reinterpret_cast<RawStringFn>(
            GetProcAddress(hCombase,"WindowsGetStringRawBuffer"));
         pActivate=reinterpret_cast<ActivateFn>(
            GetProcAddress(hCombase,"RoActivateInstance"));
         pFactory=reinterpret_cast<FactoryFn>(
            GetProcAddress(hCombase,"RoGetActivationFactory"));
      }
   }
   Runtime(Runtime const&)=delete;
   Runtime& operator=(Runtime const&)=delete;
   ~Runtime() {
      if(bInitialized) pUninitialize();
      if(hCombase) FreeLibrary(hCombase);
   }
   [[nodiscard]] bool Start() {
      if(!pInitialize||!pUninitialize||!pCreate||!pDelete||
         !pRaw||!pActivate||!pFactory) return false;
      HRESULT const hr=pInitialize(1); // RO_INIT_MULTITHREADED
      bInitialized=SUCCEEDED(hr);
      return bInitialized;
   }
   [[nodiscard]] std::wstring Read(HString aValue) const {
      if(!aValue) return {};
      unsigned uLength {};
      wchar_t const* pChars=pRaw(aValue,&uLength);
      return pChars?std::wstring(pChars,uLength):std::wstring {};
   }
};
struct Result {
   std::wstring strClass;
   HRESULT hrFactory {};
   HRESULT hrActivate {};
   std::wstring strResolved;
   int iTrustLevel {-1};
   unsigned uInterfaces {};
   double flMicroseconds {};
};
[[nodiscard]] Result Probe(Runtime const& theRuntime,
   std::wstring_view svClass) {
   Result aResult;
   aResult.strClass=svClass;
   HString aName {};
   HRESULT hr=theRuntime.pCreate(svClass.data(),
      static_cast<unsigned>(svClass.size()),&aName);
   if(FAILED(hr)) {
      aResult.hrFactory=aResult.hrActivate=hr;
      return aResult;
   }
   auto const theStart=std::chrono::steady_clock::now();
   ComPtr<Inspectable> aFactory;
   aResult.hrFactory=theRuntime.pFactory(aName,
      IID_ActivationFactory,reinterpret_cast<void**>(aFactory.Put()));
   ComPtr<Inspectable> anInstance;
   aResult.hrActivate=theRuntime.pActivate(aName,
      reinterpret_cast<void**>(anInstance.Put()));
   if(SUCCEEDED(aResult.hrActivate)&&anInstance.Get()) {
      HString aRuntimeClass {};
      if(SUCCEEDED(anInstance.Get()->GetRuntimeClassName(&aRuntimeClass))) {
         aResult.strResolved=theRuntime.Read(aRuntimeClass);
         theRuntime.pDelete(aRuntimeClass);
      }
      (void)anInstance.Get()->GetTrustLevel(&aResult.iTrustLevel);
      ULONG uCount {};
      IID* pIids {};
      if(SUCCEEDED(anInstance.Get()->GetIids(&uCount,&pIids))) {
         aResult.uInterfaces=uCount;
         CoTaskMemFree(pIids);
      }
   }
   aResult.flMicroseconds=std::chrono::duration<double,std::micro>(
      std::chrono::steady_clock::now()-theStart).count();
   theRuntime.pDelete(aName);
   return aResult;
}
constexpr std::array<std::wstring_view,3> arrClasses {
   L"Windows.Globalization.Calendar",
   L"Windows.Data.Json.JsonObject",
   L"Windows.Foundation.Collections.PropertySet"
};
void Print(Result const& aResult) {
   std::printf("WINRT|CLASS|%ls|factory=0x%08lX|instance=0x%08lX|"
      "interfaces=%u|trust=%d|elapsed_us=%.2f\n",
      aResult.strClass.c_str(),
      static_cast<unsigned long>(aResult.hrFactory),
      static_cast<unsigned long>(aResult.hrActivate),
      aResult.uInterfaces,aResult.iTrustLevel,aResult.flMicroseconds);
}
[[nodiscard]] int Verify() {
   Runtime theRuntime;
   if(!theRuntime.Start()) {
      std::puts("SHOWCASE|CHECK|winrt-runtime|FAIL");
      std::puts("SHOWCASE|RESULT|FAIL");
      return 1;
   }
   bool bAll=true;
   // Embedded NUL is valid WinRT string content: verify length, not strlen.
   constexpr wchar_t arrText[] {L'W',L'i',L'n',L'R',L'T',0,L'A',L'B',L'I'};
   HString aString {};
   HRESULT const hrString=theRuntime.pCreate(arrText,9,&aString);
   bool const bRoundtrip=SUCCEEDED(hrString)&&
      theRuntime.Read(aString)==std::wstring(arrText,9);
   if(aString)theRuntime.pDelete(aString);
   std::printf("SHOWCASE|CHECK|winrt-hstring-roundtrip|%s\n",
      bRoundtrip?"PASS":"FAIL");
   bAll &=bRoundtrip;
   for(auto const svClass:arrClasses) {
      Result const aResult=Probe(theRuntime,svClass);
      Print(aResult);
      bool const bOk=SUCCEEDED(aResult.hrFactory)&&
         SUCCEEDED(aResult.hrActivate)&&!aResult.strResolved.empty()&&
         aResult.uInterfaces>0;
      std::printf("SHOWCASE|CHECK|winrt-activation|%s|class=%ls\n",
         bOk?"PASS":"FAIL",aResult.strClass.c_str());
      bAll &=bOk;
   }
   std::printf("SHOWCASE|RESULT|%s\n",bAll?"PASS":"FAIL");
   return bAll?0:1;
}
LRESULT CALLBACK WindowProc(HWND hWnd,UINT uMessage,WPARAM wParam,
   LPARAM lParam) {
   if(uMessage==WM_DESTROY) { PostQuitMessage(0); return 0; }
   return DefWindowProcW(hWnd,uMessage,wParam,lParam);
}
[[nodiscard]] int Interactive(HINSTANCE hInstance) {
   Runtime theRuntime;
   if(!theRuntime.Start()) return 1;
   WNDCLASSW aClass {};
   aClass.lpfnWndProc=WindowProc;
   aClass.hInstance=hInstance;
   aClass.lpszClassName=L"BuildEngineWinRTObservatory";
   aClass.hCursor=LoadCursor(nullptr,IDC_ARROW);
   aClass.hbrBackground=reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
   if(!RegisterClassW(&aClass)) return 2;
   HWND hWnd=CreateWindowExW(0,aClass.lpszClassName,
      L"BuildEngine | Windows Runtime Observatory",
      WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,
      1160,780,nullptr,nullptr,hInstance,nullptr);
   if(!hWnd) return 3;
   std::vector<Result> vecResults;
   auto Refresh=[&]() {
      vecResults.clear();
      for(auto const aClassName:arrClasses)
         vecResults.push_back(Probe(theRuntime,aClassName));
      InvalidateRect(hWnd,nullptr,TRUE);
   };
   Refresh();
   MSG aMessage {};
   while(GetMessageW(&aMessage,nullptr,0,0)>0) {
      if(aMessage.message==WM_KEYDOWN && aMessage.wParam=='R')
         Refresh();
      if(aMessage.message==WM_PAINT) {
         PAINTSTRUCT aPaint {};
         HDC hDC=BeginPaint(hWnd,&aPaint);
         RECT aRect {};
         GetClientRect(hWnd,&aRect);
         HBRUSH hBackground=CreateSolidBrush(RGB(5,16,36));
         FillRect(hDC,&aRect,hBackground);
         DeleteObject(hBackground);
         SetBkMode(hDC,TRANSPARENT);
         SetTextColor(hDC,RGB(75,229,243));
         HFONT hFont=CreateFontW(27,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,
            L"Segoe UI");
         HGDIOBJ hPrevious=SelectObject(hDC,hFont);
         TextOutW(hDC,45,45,L"WINDOWS RUNTIME / ACTIVATION OBSERVATORY",40);
         SelectObject(hDC,hPrevious);
         DeleteObject(hFont);
         SetTextColor(hDC,RGB(206,228,242));
         TextOutW(hDC,46,95,L"Real COM / WinRT activation - R to refresh",40);
         int iY=158;
         for(Result const& aResult:vecResults) {
            std::wstring const strLine=std::format(
               L"{}   Factory 0x{:08X}   Activate 0x{:08X}",
               aResult.strClass,static_cast<unsigned>(aResult.hrFactory),
               static_cast<unsigned>(aResult.hrActivate));
            TextOutW(hDC,48,iY,strLine.c_str(),
               static_cast<int>(strLine.size()));
            iY+=35;
            std::wstring const strDetail=std::format(
               L"Runtime: {}   Interfaces: {}   Trust: {}   {:.1f} us",
               aResult.strResolved,aResult.uInterfaces,
               aResult.iTrustLevel,aResult.flMicroseconds);
            SetTextColor(hDC,RGB(107,217,203));
            TextOutW(hDC,65,iY,strDetail.c_str(),
               static_cast<int>(strDetail.size()));
            SetTextColor(hDC,RGB(206,228,242));
            iY+=115;
         }
         EndPaint(hWnd,&aPaint);
      }
      else { TranslateMessage(&aMessage); DispatchMessageW(&aMessage); }
   }
   return 0;
}
}
int main(int iArgc,char** pArgv) {
   (void)iArgc;(void)pArgv;
   return Verify();
}
int WINAPI wWinMain(HINSTANCE hInstance,HINSTANCE,wchar_t*,int) {
   return Interactive(hInstance);
}
