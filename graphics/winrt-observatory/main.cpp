// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Native Windows Runtime ABI observatory. No ATL/WRL/TAEF or Windows Kits.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <unknwn.h>
#include <commctrl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <format>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using HString=void*;
using RoInitializeFn=HRESULT (WINAPI*)(unsigned);
using RoUninitializeFn=void (WINAPI*)();
using CreateStringFn=HRESULT (WINAPI*)(wchar_t const*,unsigned,HString*);
using DeleteStringFn=HRESULT (WINAPI*)(HString);
using RawStringFn=wchar_t const* (WINAPI*)(HString,unsigned*);
using ActivateFn=HRESULT (WINAPI*)(HString,void**);
using FactoryFn=HRESULT (WINAPI*)(HString,GUID const&,void**);

inline constexpr GUID iidActivationFactory {
   0x00000035,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}
};

/**
\brief Minimal Windows Runtime IInspectable ABI.
\details Uses the official COM vtable layout independently of projections.
\warning Not a replacement for the complete generated C++/WinRT API.
*/
struct Inspectable:IUnknown {
   virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG*,IID**)=0;
   virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HString*)=0;
   virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int*)=0;
};

/**
\brief Owns a native COM interface by reference count.
\details No ATL or WRL is used.
\tparam T COM interface with Release().
*/
template<typename T> class ComPtr final {
   T* pValue {};
public:
   ComPtr()=default;
   ComPtr(ComPtr const&)=delete;
   ComPtr& operator=(ComPtr const&)=delete;
   ~ComPtr() { if(pValue)pValue->Release(); }
   [[nodiscard]] T** Put() noexcept { return &pValue; }
   [[nodiscard]] T* Get() const noexcept { return pValue; }
};

/**
\brief Loads and initializes the Windows-provided WinRT activation ABI.
\details combase.dll is obtained from Windows System32, not from a
   BuildEngine SDK or unmanaged PATH location.
*/
class Runtime final {
   HMODULE hModule {};
   bool bInitialized {};
public:
   RoInitializeFn pInitialize {};
   RoUninitializeFn pUninitialize {};
   CreateStringFn pCreate {};
   DeleteStringFn pDelete {};
   RawStringFn pRaw {};
   ActivateFn pActivate {};
   FactoryFn pFactory {};

   Runtime() {
      hModule=LoadLibraryExW(L"combase.dll",nullptr,
         LOAD_LIBRARY_SEARCH_SYSTEM32);
      if(!hModule)return;
      pInitialize=reinterpret_cast<RoInitializeFn>(
         GetProcAddress(hModule,"RoInitialize"));
      pUninitialize=reinterpret_cast<RoUninitializeFn>(
         GetProcAddress(hModule,"RoUninitialize"));
      pCreate=reinterpret_cast<CreateStringFn>(
         GetProcAddress(hModule,"WindowsCreateString"));
      pDelete=reinterpret_cast<DeleteStringFn>(
         GetProcAddress(hModule,"WindowsDeleteString"));
      pRaw=reinterpret_cast<RawStringFn>(
         GetProcAddress(hModule,"WindowsGetStringRawBuffer"));
      pActivate=reinterpret_cast<ActivateFn>(
         GetProcAddress(hModule,"RoActivateInstance"));
      pFactory=reinterpret_cast<FactoryFn>(
         GetProcAddress(hModule,"RoGetActivationFactory"));
   }
   Runtime(Runtime const&)=delete;
   Runtime& operator=(Runtime const&)=delete;
   ~Runtime() {
      if(bInitialized)pUninitialize();
      if(hModule)FreeLibrary(hModule);
   }

   /**
   \brief Starts one multithreaded Windows Runtime apartment.
   \details The same apartment is used for every GUI and CLI probe.
   \returns True when all ABI exports are available and initialization passed.
   */
   [[nodiscard]] bool Start() noexcept {
      if(!pInitialize||!pUninitialize||!pCreate||!pDelete||
         !pRaw||!pActivate||!pFactory)return false;
      HRESULT const hr=pInitialize(1); // RO_INIT_MULTITHREADED
      bInitialized=SUCCEEDED(hr);
      return bInitialized;
   }

   /**
   \brief Reads an HSTRING using its explicit UTF-16 length.
   \param aValue A valid Windows Runtime HSTRING, or null.
   \returns A string preserving embedded U+0000 code units.
   */
   [[nodiscard]] std::wstring Read(HString const aValue) const {
      if(!aValue)return {};
      unsigned uSize {};
      wchar_t const* const szData=pRaw(aValue,&uSize);
      return szData?std::wstring(szData,uSize):std::wstring {};
   }
};

struct Result final {
   std::wstring strClass;
   HRESULT hrFactory {E_FAIL};
   HRESULT hrActivate {E_FAIL};
   HRESULT hrIids {E_FAIL};
   HRESULT hrClassName {E_FAIL};
   HRESULT hrTrust {E_FAIL};
   std::wstring strResolved;
   int iTrustLevel {-1};
   std::vector<IID> vecIids;
   double flMicroseconds {};
};

/**
\brief Activates a real WinRT runtime class and inspects its metadata.
\details Factory and activation status are recorded independently;
   an unactivatable class is a visible failed result, never fabricated.
\param theRuntime Initialized Windows Runtime ABI.
\param svClass Fully qualified runtime class identifier.
\returns HRESULTs, actual class metadata and measured elapsed time.
*/
[[nodiscard]] Result Probe(Runtime const& theRuntime,
   std::wstring_view const svClass) {
   Result aResult;
   aResult.strClass=svClass;
   HString aClassName {};
   HRESULT const hrName=theRuntime.pCreate(
      svClass.data(),static_cast<unsigned>(svClass.size()),&aClassName);
   if(FAILED(hrName)) {
      aResult.hrFactory=hrName;
      aResult.hrActivate=hrName;
      return aResult;
   }
   auto const theStart=std::chrono::steady_clock::now();
   ComPtr<Inspectable> pFactory;
   aResult.hrFactory=theRuntime.pFactory(aClassName,
      iidActivationFactory,reinterpret_cast<void**>(pFactory.Put()));
   ComPtr<Inspectable> pInstance;
   aResult.hrActivate=theRuntime.pActivate(aClassName,
      reinterpret_cast<void**>(pInstance.Put()));
   if(SUCCEEDED(aResult.hrActivate)&&pInstance.Get()) {
      HString aRuntimeName {};
      aResult.hrClassName=pInstance.Get()->GetRuntimeClassName(
         &aRuntimeName);
      if(SUCCEEDED(aResult.hrClassName))
         aResult.strResolved=theRuntime.Read(aRuntimeName);
      if(aRuntimeName)(void)theRuntime.pDelete(aRuntimeName);
      aResult.hrTrust=pInstance.Get()->GetTrustLevel(&aResult.iTrustLevel);
      ULONG uCount {};
      IID* pIds {};
      aResult.hrIids=pInstance.Get()->GetIids(&uCount,&pIds);
      if(SUCCEEDED(aResult.hrIids)&&pIds&&uCount)
         aResult.vecIids.assign(pIds,pIds+uCount);
      if(pIds)CoTaskMemFree(pIds);
   }
   aResult.flMicroseconds=std::chrono::duration<double,std::micro>(
      std::chrono::steady_clock::now()-theStart).count();
   (void)theRuntime.pDelete(aClassName);
   return aResult;
}

[[nodiscard]] bool Passed(Result const& aResult) noexcept {
   return SUCCEEDED(aResult.hrFactory)&&
      SUCCEEDED(aResult.hrActivate)&&
      SUCCEEDED(aResult.hrClassName)&&
      !aResult.strResolved.empty()&&
      SUCCEEDED(aResult.hrIids);
}

constexpr std::array<std::wstring_view,3> arrClasses {
   L"Windows.Globalization.Calendar",
   L"Windows.Data.Json.JsonObject",
   L"Windows.Foundation.Collections.PropertySet"
};

/**
\brief Verifies length-aware WinRT strings containing an embedded null.
\param theRuntime Initialized WinRT ABI.
\returns True if all nine UTF-16 code units survive the roundtrip.
*/
[[nodiscard]] bool VerifyHString(Runtime const& theRuntime) {
   constexpr wchar_t arrText[] {
      L'W',L'i',L'n',L'R',L'T',0,L'A',L'B',L'I'
   };
   HString aValue {};
   HRESULT const hr=theRuntime.pCreate(arrText,9,&aValue);
   bool const bPassed=SUCCEEDED(hr)&&
      theRuntime.Read(aValue)==std::wstring(arrText,9);
   if(aValue)(void)theRuntime.pDelete(aValue);
   return bPassed;
}

[[nodiscard]] int Verify() {
   Runtime theRuntime;
   if(!theRuntime.Start()) {
      std::puts("SHOWCASE|CHECK|winrt-runtime|FAIL");
      std::puts("SHOWCASE|RESULT|FAIL");
      return 1;
   }
   bool bPassed=VerifyHString(theRuntime);
   std::printf("SHOWCASE|CHECK|winrt-hstring-roundtrip|%s\n",
      bPassed?"PASS":"FAIL");
   for(std::wstring_view const svClass:arrClasses) {
      Result const aResult=Probe(theRuntime,svClass);
      bool const bClass=Passed(aResult);
      std::printf("WINRT|CLASS|%ls|factory=0x%08X|instance=0x%08X|"
         "iids=%zu|trust=%d|elapsed_us=%.2f\n",
         aResult.strClass.c_str(),
         static_cast<unsigned>(aResult.hrFactory),
         static_cast<unsigned>(aResult.hrActivate),
         aResult.vecIids.size(),aResult.iTrustLevel,
         aResult.flMicroseconds);
      std::printf("SHOWCASE|CHECK|winrt-activation|%s|class=%ls\n",
         bClass?"PASS":"FAIL",aResult.strClass.c_str());
      bPassed &=bClass;
   }
   std::printf("SHOWCASE|RESULT|%s\n",bPassed?"PASS":"FAIL");
   return bPassed?0:1;
}

#if !defined(ADECC_WINRT_CLI)

enum class Control:int {
   Combo=1101,
   Inspect=1102,
   All=1103,
   String=1104,
   Copy=1105,
   List=1106,
   Detail=1107,
   Status=1108
};

struct GuiState final {
   Runtime& theRuntime;
   HWND hWindow {};
   HWND hHeading {};
   HWND hIntro {};
   HWND hCombo {};
   HWND hInspect {};
   HWND hAll {};
   HWND hString {};
   HWND hCopy {};
   HWND hListLabel {};
   HWND hDetailLabel {};
   HWND hList {};
   HWND hDetail {};
   HWND hStatus {};
   std::vector<Result> vecResults;
   std::wstring strReport;
};

void SetStatus(GuiState const& aState,
   std::wstring const& strText) noexcept {
   if(aState.hStatus)
      (void)SendMessageW(aState.hStatus,SB_SETTEXTW,0,
         reinterpret_cast<LPARAM>(strText.c_str()));
}

/**
\brief Converts real WinRT interface IDs to canonical Windows GUID text.
\param aId An actual IInspectable::GetIids entry.
\returns A readable GUID.
*/
[[nodiscard]] std::wstring FormatGuid(IID const& aId) {
   std::array<wchar_t,40> arrValue {};
   return StringFromGUID2(aId,arrValue.data(),
      static_cast<int>(arrValue.size()))?
      std::wstring(arrValue.data()):L"<GUID conversion failed>";
}

[[nodiscard]] std::wstring FormatResult(Result const& aResult) {
   std::wstring strResult=std::format(
      L"WINDOWS RUNTIME / CLASS INSPECTOR\r\n\r\n"
      L"Requested class:\r\n{}\r\n\r\n"
      L"RoGetActivationFactory: 0x{:08X}\r\n"
      L"RoActivateInstance:    0x{:08X}\r\n"
      L"GetRuntimeClassName:   0x{:08X}\r\n"
      L"GetIids:              0x{:08X}\r\n"
      L"GetTrustLevel:        0x{:08X}\r\n\r\n"
      L"Resolved class:\r\n{}\r\n\r\n"
      L"Trust level: {}\r\n"
      L"Elapsed activation: {:.2f} us\r\n"
      L"Interface IDs ({}):\r\n",
      aResult.strClass,static_cast<unsigned>(aResult.hrFactory),
      static_cast<unsigned>(aResult.hrActivate),
      static_cast<unsigned>(aResult.hrClassName),
      static_cast<unsigned>(aResult.hrIids),
      static_cast<unsigned>(aResult.hrTrust),
      aResult.strResolved.empty()?L"<not available>":aResult.strResolved,
      aResult.iTrustLevel,aResult.flMicroseconds,
      aResult.vecIids.size());
   for(std::size_t u=0;u<aResult.vecIids.size();++u)
      strResult+=std::format(L"  {}. {}\r\n",u+1,
         FormatGuid(aResult.vecIids[u]));
   if(aResult.vecIids.empty())
      strResult+=L"  No interface identifiers returned.\r\n";
   strResult+=L"\r\nWinRT: native combase.dll activation ABI\r\n"
      L"UI: native Win32 and common controls (comctl32.dll)";
   return strResult;
}

void ShowResult(GuiState& aState,int const iIndex) {
   if(iIndex<0||iIndex>=static_cast<int>(aState.vecResults.size()))
      return;
   Result const& aResult=aState.vecResults[
      static_cast<std::size_t>(iIndex)];
   aState.strReport=FormatResult(aResult);
   SetWindowTextW(aState.hDetail,aState.strReport.c_str());
   SetStatus(aState,std::format(
      L"{} | factory 0x{:08X} | instance 0x{:08X} | {:.2f} us",
      aResult.strClass,static_cast<unsigned>(aResult.hrFactory),
      static_cast<unsigned>(aResult.hrActivate),
      aResult.flMicroseconds));
}

void SetCell(HWND hList,int const iRow,int const iColumn,
   std::wstring strText) {
   LVITEMW aCell {};
   aCell.iSubItem=iColumn;
   aCell.pszText=strText.data();
   (void)SendMessageW(hList,LVM_SETITEMTEXTW,iRow,
      reinterpret_cast<LPARAM>(&aCell));
}

void Populate(GuiState& aState,int const iSelected) {
   (void)SendMessageW(aState.hList,LVM_DELETEALLITEMS,0,0);
   for(std::size_t u=0;u<aState.vecResults.size();++u) {
      Result const& aResult=aState.vecResults[u];
      std::wstring strName=aResult.strClass;
      LVITEMW aRow {};
      aRow.mask=LVIF_TEXT;
      aRow.iItem=static_cast<int>(u);
      aRow.pszText=strName.data();
      (void)SendMessageW(aState.hList,LVM_INSERTITEMW,0,
         reinterpret_cast<LPARAM>(&aRow));
      int const iRow=static_cast<int>(u);
      SetCell(aState.hList,iRow,1,
         std::format(L"0x{:08X}",static_cast<unsigned>(aResult.hrFactory)));
      SetCell(aState.hList,iRow,2,
         std::format(L"0x{:08X}",static_cast<unsigned>(aResult.hrActivate)));
      SetCell(aState.hList,iRow,3,
         std::format(L"{}",aResult.vecIids.size()));
      SetCell(aState.hList,iRow,4,
         std::format(L"{:.1f}",aResult.flMicroseconds));
      SetCell(aState.hList,iRow,5,Passed(aResult)?L"PASS":L"FAIL");
   }
   if(aState.vecResults.empty()) {
      SetWindowTextW(aState.hDetail,L"Select a WinRT class and Inspect.");
      return;
   }
   int const iIndex=std::clamp(iSelected,0,
      static_cast<int>(aState.vecResults.size())-1);
   LVITEMW aSelected {};
   aSelected.stateMask=LVIS_SELECTED|LVIS_FOCUSED;
   aSelected.state=LVIS_SELECTED|LVIS_FOCUSED;
   (void)SendMessageW(aState.hList,LVM_SETITEMSTATE,iIndex,
      reinterpret_cast<LPARAM>(&aSelected));
   ShowResult(aState,iIndex);
}

void InspectAll(GuiState& aState) {
   aState.vecResults.clear();
   for(std::wstring_view const svClass:arrClasses)
      aState.vecResults.push_back(Probe(aState.theRuntime,svClass));
   Populate(aState,0);
}

[[nodiscard]] std::wstring ComboClass(HWND hCombo) {
   int const iLength=GetWindowTextLengthW(hCombo);
   if(iLength<=0)return {};
   std::wstring strValue(static_cast<std::size_t>(iLength)+1,L'\0');
   int const iRead=GetWindowTextW(hCombo,strValue.data(),iLength+1);
   strValue.resize(static_cast<std::size_t>(std::max(0,iRead)));
   std::size_t const uFirst=strValue.find_first_not_of(L" \t\r\n");
   if(uFirst==std::wstring::npos)return {};
   std::size_t const uLast=strValue.find_last_not_of(L" \t\r\n");
   return strValue.substr(uFirst,uLast-uFirst+1);
}

void InspectOne(GuiState& aState) {
   std::wstring const strClass=ComboClass(aState.hCombo);
   if(strClass.empty()) {
      SetStatus(aState,L"Please enter a Windows Runtime class name.");
      return;
   }
   Result const aResult=Probe(aState.theRuntime,strClass);
   auto const aExisting=std::find_if(
      aState.vecResults.begin(),aState.vecResults.end(),
      [&strClass](Result const& aPrevious) {
         return aPrevious.strClass==strClass;
      });
   int iSelected {};
   if(aExisting!=aState.vecResults.end()) {
      iSelected=static_cast<int>(
         std::distance(aState.vecResults.begin(),aExisting));
      *aExisting=aResult;
   }
   else {
      iSelected=static_cast<int>(aState.vecResults.size());
      aState.vecResults.push_back(aResult);
   }
   Populate(aState,iSelected);
}

void InspectString(GuiState& aState) {
   bool const bPassed=VerifyHString(aState.theRuntime);
   aState.strReport=std::format(
      L"HSTRING / WinRT string ABI\r\n\r\n"
      L"WindowsCreateString -> WindowsGetStringRawBuffer -> "
      L"WindowsDeleteString\r\n\r\n"
      L"Source: 9 UTF-16 code units\r\n"
      L"Data: W i n R T U+0000 A B I\r\n"
      L"Embedded null character preserved: {}\r\n\r\n"
      L"RESULT: {}\r\n\r\n"
      L"Unlike a null-terminated Win32 string, a WinRT HSTRING "
      L"retains explicit length information.",
      bPassed?L"yes":L"no",bPassed?L"PASS":L"FAIL");
   SetWindowTextW(aState.hDetail,aState.strReport.c_str());
   SetStatus(aState,bPassed?L"HSTRING roundtrip PASS":
      L"HSTRING roundtrip FAIL");
}

[[nodiscard]] bool CopyReport(HWND hOwner,
   std::wstring const& strReport) {
   if(strReport.empty()||!OpenClipboard(hOwner))return false;
   if(!EmptyClipboard()) {
      CloseClipboard();
      return false;
   }
   std::size_t const uBytes=(strReport.size()+1)*sizeof(wchar_t);
   HGLOBAL hData=GlobalAlloc(GMEM_MOVEABLE,uBytes);
   if(!hData) {
      CloseClipboard();
      return false;
   }
   void* pData=GlobalLock(hData);
   if(!pData) {
      GlobalFree(hData);
      CloseClipboard();
      return false;
   }
   std::memcpy(pData,strReport.c_str(),uBytes);
   GlobalUnlock(hData);
   if(!SetClipboardData(CF_UNICODETEXT,hData)) {
      GlobalFree(hData);
      CloseClipboard();
      return false;
   }
   CloseClipboard();
   return true;
}

void Layout(GuiState const& aState) {
   if(!aState.hWindow||!aState.hList||!aState.hStatus)return;
   RECT aRect {};
   GetClientRect(aState.hWindow,&aRect);
   int const iWidth=aRect.right-aRect.left;
   int const iHeight=aRect.bottom-aRect.top;
   int const iSplit=std::clamp(iWidth*55/100,455,iWidth-300);
   int const iPanelHeight=std::max(100,iHeight-194);
   MoveWindow(aState.hHeading,20,14,iWidth-40,32,TRUE);
   MoveWindow(aState.hIntro,20,49,iWidth-40,20,TRUE);
   MoveWindow(aState.hCombo,20,84,iWidth-558,240,TRUE);
   MoveWindow(aState.hInspect,iWidth-525,83,119,30,TRUE);
   MoveWindow(aState.hAll,iWidth-398,83,114,30,TRUE);
   MoveWindow(aState.hString,iWidth-276,83,124,30,TRUE);
   MoveWindow(aState.hCopy,iWidth-144,83,124,30,TRUE);
   MoveWindow(aState.hListLabel,20,132,iSplit-22,22,TRUE);
   MoveWindow(aState.hDetailLabel,iSplit+9,132,
      iWidth-iSplit-28,22,TRUE);
   MoveWindow(aState.hList,20,158,iSplit-25,iPanelHeight,TRUE);
   MoveWindow(aState.hDetail,iSplit+9,158,
      iWidth-iSplit-29,iPanelHeight,TRUE);
   (void)SendMessageW(aState.hStatus,WM_SIZE,0,0);
}

LRESULT CALLBACK WindowProc(HWND hWnd,UINT uMessage,
   WPARAM wParam,LPARAM lParam) {
   auto* pState=reinterpret_cast<GuiState*>(
      GetWindowLongPtrW(hWnd,GWLP_USERDATA));
   if(uMessage==WM_NCCREATE) {
      auto const* pCreate=reinterpret_cast<CREATESTRUCTW const*>(lParam);
      SetWindowLongPtrW(hWnd,GWLP_USERDATA,
         reinterpret_cast<LONG_PTR>(pCreate->lpCreateParams));
      return TRUE;
   }
   if(uMessage==WM_GETMINMAXINFO) {
      auto* pLimits=reinterpret_cast<MINMAXINFO*>(lParam);
      pLimits->ptMinTrackSize={920,530};
      return 0;
   }
   if(uMessage==WM_SIZE && pState) {
      Layout(*pState);
      return 0;
   }
   if(uMessage==WM_COMMAND && pState) {
      switch(LOWORD(wParam)) {
         case static_cast<int>(Control::Inspect):
            if(HIWORD(wParam)==BN_CLICKED)InspectOne(*pState);
            return 0;
         case static_cast<int>(Control::All):
            if(HIWORD(wParam)==BN_CLICKED)InspectAll(*pState);
            return 0;
         case static_cast<int>(Control::String):
            if(HIWORD(wParam)==BN_CLICKED)InspectString(*pState);
            return 0;
         case static_cast<int>(Control::Copy):
            if(HIWORD(wParam)==BN_CLICKED)
               SetStatus(*pState,CopyReport(hWnd,pState->strReport)?
                  L"Copied current WinRT report to clipboard.":
                  L"Clipboard copy failed.");
            return 0;
      }
   }
   if(uMessage==WM_NOTIFY && pState) {
      auto const* pNotice=reinterpret_cast<NMHDR const*>(lParam);
      if(pNotice->hwndFrom==pState->hList &&
         pNotice->code==LVN_ITEMCHANGED) {
         auto const* pItem=reinterpret_cast<NMLISTVIEW const*>(lParam);
         if((pItem->uNewState&LVIS_SELECTED)!=0 &&
            (pItem->uOldState&LVIS_SELECTED)==0)
            ShowResult(*pState,pItem->iItem);
      }
   }
   if(uMessage==WM_CLOSE) {
      DestroyWindow(hWnd);
      return 0;
   }
   if(uMessage==WM_DESTROY) {
      PostQuitMessage(0);
      return 0;
   }
   return DefWindowProcW(hWnd,uMessage,wParam,lParam);
}

void SetFont(HWND hControl) {
   if(hControl)
      (void)SendMessageW(hControl,WM_SETFONT,
         reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
}

[[nodiscard]] HWND MakeControl(GuiState const& aState,
   HINSTANCE hInstance,wchar_t const* szClass,wchar_t const* szText,
   DWORD const uStyle,DWORD const uExStyle,Control const theId) {
   HWND hControl=CreateWindowExW(uExStyle,szClass,szText,
      WS_CHILD|WS_VISIBLE|uStyle,0,0,90,24,aState.hWindow,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(theId)),
      hInstance,nullptr);
   if(!hControl)
      throw std::runtime_error {std::format(
         "CreateWindowExW control failed: Win32 {}",
         static_cast<unsigned>(GetLastError()))};
   SetFont(hControl);
   return hControl;
}

void InitializeControls(GuiState& aState,HINSTANCE hInstance) {
   INITCOMMONCONTROLSEX aCommon {
      sizeof(INITCOMMONCONTROLSEX),
      ICC_LISTVIEW_CLASSES|ICC_BAR_CLASSES
   };
   if(!InitCommonControlsEx(&aCommon))
      throw std::runtime_error {"InitCommonControlsEx failed"};

   aState.hHeading=MakeControl(aState,hInstance,L"STATIC",
      L"WINDOWS RUNTIME / ACTIVATION OBSERVATORY",
      SS_LEFT,0,Control::Status);
   aState.hIntro=MakeControl(aState,hInstance,L"STATIC",
      L"Real Windows controls and real WinRT activation   |   F5 refresh   F1 help",
      SS_LEFT,0,Control::Status);
   aState.hCombo=MakeControl(aState,hInstance,L"COMBOBOX",
      nullptr,CBS_DROPDOWN|WS_VSCROLL|WS_TABSTOP,0,Control::Combo);
   (void)SendMessageW(aState.hCombo,CB_LIMITTEXT,240,0);
   for(std::wstring_view const svClass:arrClasses) {
      std::wstring strClass {svClass};
      (void)SendMessageW(aState.hCombo,CB_ADDSTRING,0,
         reinterpret_cast<LPARAM>(strClass.c_str()));
   }
   (void)SendMessageW(aState.hCombo,CB_SETCURSEL,0,0);
   aState.hInspect=MakeControl(aState,hInstance,L"BUTTON",
      L"Inspect",BS_PUSHBUTTON|WS_TABSTOP,0,Control::Inspect);
   aState.hAll=MakeControl(aState,hInstance,L"BUTTON",
      L"Scan all",BS_PUSHBUTTON|WS_TABSTOP,0,Control::All);
   aState.hString=MakeControl(aState,hInstance,L"BUTTON",
      L"HSTRING",BS_PUSHBUTTON|WS_TABSTOP,0,Control::String);
   aState.hCopy=MakeControl(aState,hInstance,L"BUTTON",
      L"Copy report",BS_PUSHBUTTON|WS_TABSTOP,0,Control::Copy);
   aState.hListLabel=MakeControl(aState,hInstance,L"STATIC",
      L"REAL WINRT CLASS ACTIVATIONS",SS_LEFT,0,Control::Status);
   aState.hDetailLabel=MakeControl(aState,hInstance,L"STATIC",
      L"INSPECTABLE / ABI DETAILS",SS_LEFT,0,Control::Status);
   aState.hList=MakeControl(aState,hInstance,WC_LISTVIEWW,nullptr,
      LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP|WS_BORDER,
      WS_EX_CLIENTEDGE,Control::List);
   (void)SendMessageW(aState.hList,LVM_SETEXTENDEDLISTVIEWSTYLE,0,
      LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES|LVS_EX_DOUBLEBUFFER);
   constexpr std::array<std::pair<wchar_t const*,int>,6> arrColumns {{
      {L"Runtime class",285},{L"Factory",100},{L"Instance",100},
      {L"IIDs",47},{L"us",72},{L"Result",69}
   }};
   for(std::size_t u=0;u<arrColumns.size();++u) {
      LVCOLUMNW aColumn {};
      aColumn.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_SUBITEM;
      aColumn.cx=arrColumns[u].second;
      aColumn.iSubItem=static_cast<int>(u);
      aColumn.pszText=const_cast<wchar_t*>(arrColumns[u].first);
      (void)SendMessageW(aState.hList,LVM_INSERTCOLUMNW,u,
         reinterpret_cast<LPARAM>(&aColumn));
   }
   aState.hDetail=MakeControl(aState,hInstance,L"EDIT",L"",
      ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|
         ES_AUTOHSCROLL|WS_HSCROLL|WS_TABSTOP,
      WS_EX_CLIENTEDGE,Control::Detail);
   aState.hStatus=MakeControl(aState,hInstance,STATUSCLASSNAMEW,
      L"Ready",SBARS_SIZEGRIP,0,Control::Status);
   Layout(aState);
}

void Help(HWND hWindow) {
   MessageBoxW(hWindow,
      L"Windows Runtime Observatory\r\n\r\n"
      L"Native Win32: ComboBox, buttons, ListView, detail editor, status bar.\r\n"
      L"WinRT: apartment initialization, HSTRING, activation factories, "
      L"IInspectable metadata, class names and actual IIDs.\r\n\r\n"
      L"Inspect: activate a chosen class\r\n"
      L"Scan all (F5): run built-in probes\r\n"
      L"HSTRING: verify a length-aware string with an embedded U+0000\r\n"
      L"Copy report: export the current result\r\n",
      L"WinRT Observatory / F1",MB_OK|MB_ICONINFORMATION);
}

[[nodiscard]] int Interactive(HINSTANCE hInstance) {
   Runtime theRuntime;
   if(!theRuntime.Start()) {
      MessageBoxW(nullptr,L"Cannot initialize native Windows Runtime.",
         L"WinRT Observatory",MB_OK|MB_ICONERROR);
      return 1;
   }
   GuiState aState {theRuntime};
   WNDCLASSW aClass {};
   aClass.lpfnWndProc=WindowProc;
   aClass.hInstance=hInstance;
   aClass.lpszClassName=L"BuildEngineWinRTObservatory";
   // In the BCC64X non-UNICODE SDK, IDC_ARROW expands to an ANSI
   // resource pointer. Pass the wide integer-resource representation
   // explicitly to the W entry point.
   aClass.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
   aClass.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
   if(!RegisterClassW(&aClass))
      return 2;
   aState.hWindow=CreateWindowExW(0,aClass.lpszClassName,
      L"BuildEngine | Windows Runtime Observatory | Win32 + WinRT",
      WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
      CW_USEDEFAULT,CW_USEDEFAULT,1320,760,
      nullptr,nullptr,hInstance,&aState);
   if(!aState.hWindow)
      return 3;
   try {
      InitializeControls(aState,hInstance);
      InspectAll(aState);
   }
   catch(std::exception const& theError) {
      MessageBoxA(aState.hWindow,theError.what(),
         "WinRT Observatory - GUI initialization",MB_OK|MB_ICONERROR);
      DestroyWindow(aState.hWindow);
      return 4;
   }
   ShowWindow(aState.hWindow,SW_SHOW);
   UpdateWindow(aState.hWindow);
   MSG aMessage {};
   BOOL bStatus {};
   while((bStatus=GetMessageW(&aMessage,nullptr,0,0))>0) {
      if(aMessage.message==WM_KEYDOWN &&
         aMessage.wParam==VK_F1) {
         Help(aState.hWindow);
         continue;
      }
      if(aMessage.message==WM_KEYDOWN &&
         aMessage.wParam==VK_F5) {
         InspectAll(aState);
         continue;
      }
      if(!IsDialogMessageW(aState.hWindow,&aMessage)) {
         TranslateMessage(&aMessage);
         DispatchMessageW(&aMessage);
      }
   }
   return bStatus<0?5:0;
}
#endif
}

int main(int const iArgc,char** const pArgv) {
#if defined(ADECC_WINRT_CLI)
   if(iArgc>1 && std::string_view(pArgv[1])!="--verify") {
      std::puts("Usage: winrt-observatory-cli --verify");
      return 2;
   }
   return Verify();
#else
   (void)iArgc;
   (void)pArgv;
   // BCC64X WIN32 subsystem still dispatches via main(), exactly like
   // the already accepted DirectX Prism and Neon Rift entry paths.
   return Interactive(GetModuleHandleW(nullptr));
#endif
}
