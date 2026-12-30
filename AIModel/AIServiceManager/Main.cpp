#include <vcl.h>
#pragma hdrstop
#include <tchar.h>
#include <Windows.h>
#include <exception>
#include "MainForm.h"

USEFORM("MainForm.cpp", MainForm);

int WINAPI _tWinMain(HINSTANCE, HINSTANCE, LPTSTR, int) {
   wchar_t const* szStage = L"Application initialization";
   try {
      ::OutputDebugStringW(L"AIServiceManager: entering WinMain\n");
      Application->Initialize();
      Application->MainFormOnTaskBar = true;
      szStage = L"Main form creation";
      ::OutputDebugStringW(L"AIServiceManager: creating main form\n");
      Application->CreateForm(__classid(TMainForm), &MainForm);
      szStage = L"Application message loop";
      ::OutputDebugStringW(L"AIServiceManager: entering message loop\n");
      Application->Run();
      return 0;
      }
   catch(Exception const& theError) {
      UnicodeString const strMessage = UnicodeString(szStage) + L": " + theError.Message;
      ::MessageBoxW(nullptr, strMessage.c_str(), L"AIServiceManager startup error", MB_OK | MB_ICONERROR);
      }
   catch(std::exception const& theError) {
      UnicodeString const strMessage = UnicodeString(szStage) + L": " + UnicodeString(theError.what());
      ::MessageBoxW(nullptr, strMessage.c_str(), L"AIServiceManager startup error", MB_OK | MB_ICONERROR);
      }
   catch(...) {
      ::MessageBoxW(nullptr, szStage, L"AIServiceManager: unknown startup exception", MB_OK | MB_ICONERROR);
      }
   return 1;
   }
