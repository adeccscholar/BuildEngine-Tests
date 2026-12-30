#include <vcl.h>
#pragma hdrstop
#include "MainForm.h"
#include <curl/curl.h>
#include <tchar.h>
int WINAPI _tWinMain(HINSTANCE,HINSTANCE,LPTSTR,int) {
   if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) return 1;
   int iResult=0;
   try {
      Application->Initialize();
      Application->MainFormOnTaskBar=true;
      Application->CreateForm(__classid(TMainForm), &MainForm);
      Application->Run();
      }
   catch(Exception& a) { Application->ShowException(&a); iResult=1; }
   catch(...) { iResult=1; }
   curl_global_cleanup();
   return iResult;
   }
