#include <vcl.h>
#pragma hdrstop
#include "MainForm.h"
#include "../AIConfiguration.h"
#include "ProcessRunner.h"
#include <pugixml.hpp>
#include <algorithm>
#include <chrono>
#include <stdexcept>
#pragma package(smart_init)
#pragma resource "*.dfm"
TMainForm* MainForm;
namespace fs = std::filesystem;
namespace common = adecc::buildengine::common;
namespace process = adecc::process;

__fastcall TMainForm::TMainForm(TComponent* theOwner) : TForm(theOwner) {
   theBin = fs::path(Application->ExeName.c_str()).parent_path();
   theConfig = fs::absolute(ParamCount() ? fs::path(ParamStr(1).c_str()) : theBin / L"AIModels.xml");
   RefreshClick(nullptr);
   }
__fastcall TMainForm::~TMainForm() {
   Timer->Enabled = false;
   for(auto& a : vecJobs) a->theThread.request_stop();
   vecJobs.clear();
   }
void TMainForm::Append(std::wstring strLine) {
   std::scoped_lock const theLock { theMutex };
   if(vecOutput.size() < 2000) vecOutput.push_back(std::move(strLine));
   }
void __fastcall TMainForm::RefreshClick(TObject*) {
   try {
      auto const theConfiguration = adecc::models::AIConfiguration::Load(theConfig);
      theRoot = theConfiguration.theRoot;
      theCatalog = theConfiguration.theCatalog;
      if(theRoot.empty() || theCatalog.empty()) throw std::runtime_error("AI model paths not configured");
      pugi::xml_document theDoc;
      auto const a = theDoc.load_file(theCatalog.c_str());
      if(!a) throw std::runtime_error(theCatalog.string() + ": " + a.description());
      Models->Items->Clear();
      for(auto const theNode : theDoc.child("modelCatalog").children("model")) {
         auto* pItem = Models->Items->Add();
         std::string const strId = theNode.attribute("id").value();
         pItem->Caption = UnicodeString(pugi::as_wide(strId).c_str());
         pItem->SubItems->Add(UnicodeString(pugi::as_wide(theNode.attribute("download").value()).c_str()));
         pItem->SubItems->Add(UnicodeString(pugi::as_wide(theNode.attribute("runtime").value()).c_str()));
         auto const strRevision = theNode.child("source").attribute("revision").value();
         bool const bPresent = *strRevision && fs::is_directory(theRoot / strId / strRevision);
         pItem->SubItems->Add(bPresent ? L"Present (verify)" : L"Not installed");
         pItem->SubItems->Add(L"Stopped");
         }
      }
   catch(std::exception const& a) { Log->Lines->Add(UnicodeString(a.what())); }
   }
void TMainForm::Launch(std::wstring const& strId, fs::path const& theExe,
                       std::vector<std::wstring> vecArgs, bool bPersistent) {
   if(!fs::is_regular_file(theExe)) throw std::runtime_error("Executable missing: " + theExe.string());
   if(std::ranges::any_of(vecJobs, [&](auto const& a) { return a->strId == strId; }))
      throw std::runtime_error("A job is already active for this model");
   auto a = std::make_unique<Job>();
   a->strId = strId;
   auto* pJob = a.get();
   auto const theLog = theRoot / L"logs" / (strId + L".log");
   auto const theWorking = theConfig.parent_path();
   a->theThread = std::jthread([this,pJob,theExe,theLog,theWorking,vecArgs=std::move(vecArgs),bPersistent](std::stop_token theStop) {
      struct Evaluator {
         TMainForm* pForm;
         process::OutputEvaluation Evaluate(process::ProcessOutputLine const& a) {
            pForm->Append(a.strText);
            return {};
            }
         };
      try {
         process::ProcessRunner const theRunner;
         auto const a = theRunner.RunManaged(theExe,vecArgs,theWorking,theLog,Evaluator{this},theStop,bPersistent);
         Append(pJob->strId + L": exit " + std::to_wstring(a.uExitCode));
         }
      catch(std::exception const& a) { Append(pJob->strId + L": " + pugi::as_wide(a.what())); }
      pJob->bDone.store(true);
      });
   vecJobs.push_back(std::move(a));
   }
void TMainForm::RunComposer(std::wstring const& strCommand) {
   if(!Models->Selected) return;
   try {
      std::wstring const strId = Models->Selected->Caption.c_str();
      Launch(strId,theBin / L"AIModelComposer.exe",{strCommand,strId,theConfig.wstring()},false);
      }
   catch(std::exception const& a) { Log->Lines->Add(UnicodeString(a.what())); }
   }
void __fastcall TMainForm::InstallClick(TObject*) { RunComposer(L"install"); }
void __fastcall TMainForm::VerifyClick(TObject*) { RunComposer(L"verify"); }
void __fastcall TMainForm::StartClick(TObject*) {
   if(!Models->Selected) return;
   Log->Lines->Add(L"No qualified inference service registered for this model.");
   }
void __fastcall TMainForm::StopClick(TObject*) {
   if(!Models->Selected) return;
   std::wstring const strId = Models->Selected->Caption.c_str();
   for(auto& a : vecJobs) if(a->strId == strId) a->theThread.request_stop();
   }
void __fastcall TMainForm::TimerTick(TObject*) {
   std::vector<std::wstring> vecLines;
   { std::scoped_lock const theLock { theMutex }; vecLines.swap(vecOutput); }
   for(auto const& a : vecLines) Log->Lines->Add(UnicodeString(a.c_str()));
   while(Log->Lines->Count > 3000) Log->Lines->Delete(0);
   bool const bFinished = std::erase_if(vecJobs, [](auto const& a) { return a->bDone.load(); }) != 0;
   if(bFinished) RefreshClick(nullptr);
   for(int i=0; i<Models->Items->Count; ++i) {
      auto* pItem = Models->Items->Item[i];
      std::wstring const strId = pItem->Caption.c_str();
      pItem->SubItems->Strings[3] = std::ranges::any_of(vecJobs,[&](auto const& a){return a->strId==strId;}) ? L"Working" : L"Stopped";
      }
   }
