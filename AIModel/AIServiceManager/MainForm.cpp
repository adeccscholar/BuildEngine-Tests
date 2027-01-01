#include <vcl.h>
#pragma hdrstop
#include "MainForm.h"
#include "../AIConfiguration.h"
#include "NativeProcess.h"
#include "NativeCorpus.h"
#include "../knowledge/FileKnowledge.h"
#include <pugixml.hpp>
#include <algorithm>
#include <chrono>
#include <stdexcept>
#pragma package(smart_init)
#pragma resource "*.dfm"
TMainForm* MainForm;
namespace fs = std::filesystem;


__fastcall TMainForm::TMainForm(TComponent* theOwner) : TForm(theOwner) {
   theBin = fs::path(Application->ExeName.c_str()).parent_path();
   theConfig = fs::absolute(ParamCount() ? fs::path(ParamStr(1).c_str()) : theBin / L"AIModels.xml");
   RefreshClick(nullptr);
   try {
      pugi::xml_document theDoc;
      auto const aResult = theDoc.load_file((theBin / L"AIKnowledge.xml").c_str());
      if(!aResult) throw std::runtime_error(aResult.description());
      auto const aNode = theDoc.child("AIKnowledge");
      if(aNode.attribute("schemaVersion").as_int() != 1)
         throw std::runtime_error("Unsupported knowledge configuration");
      theKnowledgeRoot = fs::path(pugi::as_wide(aNode.attribute("root").value()));
      if(theKnowledgeRoot.empty() || !theKnowledgeRoot.is_absolute())
         throw std::runtime_error("Knowledge root must be absolute");
      KnowledgeRefreshClick(nullptr);
      }
   catch(std::exception const& aError) {
      Log->Lines->Add(UnicodeString(pugi::as_wide(aError.what()).c_str()));
      KnowledgeInitialize->Enabled = false;
      KnowledgeRefresh->Enabled = false;
      KnowledgeImport->Enabled = false;
      }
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
      try {
         auto const uExit = adecc::models::RunProcess(theExe, vecArgs, theWorking, theLog, theStop,
            [this](std::wstring const& strLine) { Append(strLine); });
         Append(pJob->strId + L": exit " + std::to_wstring(uExit));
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
   if(bFinished) { RefreshClick(nullptr); KnowledgeRefreshClick(nullptr); }
   for(int i=0; i<Models->Items->Count; ++i) {
      auto* pItem = Models->Items->Item[i];
      std::wstring const strId = pItem->Caption.c_str();
      pItem->SubItems->Strings[3] = std::ranges::any_of(vecJobs,[&](auto const& a){return a->strId==strId;}) ? L"Working" : L"Stopped";
      }
   }

/** \brief Initialize the configured local knowledge directory structure.
\details Existing files are preserved. No corpus is imported or activated.
\param Sender VCL event sender.
\returns Nothing.
\throw None; errors are reported in the log.
*/
void __fastcall TMainForm::KnowledgeInitializeClick(TObject*) {
   try {
      if(theKnowledgeRoot.empty()) throw std::runtime_error("Knowledge root not configured");
      for(auto const* szName : {L"corpus",L"sources",L"adapters",L"evaluation",L"cache",L"logs"})
         fs::create_directories(theKnowledgeRoot / szName);
      Log->Lines->Add(L"Knowledge directories initialized.");
      KnowledgeRefreshClick(nullptr);
      }
   catch(std::exception const& aError) {
      Log->Lines->Add(UnicodeString(pugi::as_wide(aError.what()).c_str()));
      }
   }

/** \brief Enumerate local corpus archives and extracted candidates.
\details Presence is not verification, import or activation.
\param Sender VCL event sender.
\returns Nothing.
\throw None; errors are reported in the log.
*/
void __fastcall TMainForm::KnowledgeRefreshClick(TObject*) {
   try {
      Corpora->Items->Clear();
      if(theKnowledgeRoot.empty()) return;
      auto const aDirectory = theKnowledgeRoot / L"corpus";
      if(!fs::is_directory(aDirectory)) return;
      for(auto const& aEntry : fs::directory_iterator(aDirectory)) {
         bool const bArchive = aEntry.is_regular_file() && aEntry.path().extension() == L".zip";
         bool const bExtracted = aEntry.is_directory() && fs::is_regular_file(aEntry.path() / L"manifest.json");
         if(!bArchive && !bExtracted) continue;
         auto* pItem = Corpora->Items->Add();
         pItem->Caption = UnicodeString(aEntry.path().filename().c_str());
         pItem->SubItems->Add(bArchive ? L"ZIP" : L"Directory");
         pItem->SubItems->Add(L"Discovered; not verified");
         pItem->SubItems->Add(UnicodeString(aEntry.path().c_str()));
         }
      }
   catch(std::exception const& aError) {
      Log->Lines->Add(UnicodeString(pugi::as_wide(aError.what()).c_str()));
      }
   }

void __fastcall TMainForm::KnowledgeImportClick(TObject*) {
   if(!Corpora->Selected) return;
   try {
      if(std::ranges::any_of(vecJobs,[](auto const& a){return a->strId==L"knowledge-import";}))
         throw std::runtime_error("Corpus import already active");
      auto const aArchive=fs::path(Corpora->Selected->SubItems->Strings[2].c_str());
      if(aArchive.extension()!=L".zip" || !fs::is_regular_file(aArchive))
         throw std::runtime_error("Select a corpus ZIP archive");
      auto a=std::make_unique<Job>();
      a->strId=L"knowledge-import";
      auto* pJob=a.get();
      a->theThread=std::jthread([this,pJob,aArchive](std::stop_token aStop) {
         try {
            Append(L"Validating corpus archive...");
            auto const uRecords=adecc::knowledge::ImportCorpus(aArchive,aStop);
            Append(L"Corpus imported; validated records: "+std::to_wstring(uRecords));
            }
         catch(std::exception const& aError) { Append(pugi::as_wide(aError.what())); }
         pJob->bDone.store(true);
         });
      vecJobs.push_back(std::move(a));
      }
   catch(std::exception const& aError) { Log->Lines->Add(UnicodeString(pugi::as_wide(aError.what()).c_str())); }
   }
void __fastcall TMainForm::KnowledgeCancelClick(TObject*) {
   for(auto& a:vecJobs) if(a->strId==L"knowledge-import") a->theThread.request_stop();
   }

void __fastcall TMainForm::KnowledgeActivateClick(TObject*) {
   if(!Corpora->Selected) return;
   try {
      auto const aPath=fs::path(Corpora->Selected->SubItems->Strings[2].c_str());
      if(!fs::is_regular_file(aPath/"manifest.json") || !fs::is_regular_file(aPath/"import-verified.json"))
         throw std::runtime_error("Select a successfully imported corpus directory");
      if(theKnowledgeRoot!=adecc::knowledge::KnowledgeRoot())
         throw std::runtime_error("Shared consumers currently require the default knowledge root");
      auto const aName=aPath.filename().u8string();
      std::ofstream aOut(theKnowledgeRoot/"active-corpus.txt",std::ios::trunc);
      aOut.write(reinterpret_cast<char const*>(aName.data()),aName.size());
      aOut.close();
      if(!aOut) throw std::runtime_error("Activation write failed");
      Log->Lines->Add(L"Corpus activated. Restart inference processes to load it.");
      }
   catch(std::exception const& aError) { Log->Lines->Add(UnicodeString(pugi::as_wide(aError.what()).c_str())); }
   }
void __fastcall TMainForm::KnowledgeSearchClick(TObject*) {
   if(!Corpora->Selected) return;
   try {
      auto const aPath=fs::path(Corpora->Selected->SubItems->Strings[2].c_str());
      if(!fs::is_directory(aPath)) throw std::runtime_error("Select an imported corpus directory");
      adecc::knowledge::FileKnowledge const aKnowledge(aPath);
      auto const strQuery=pugi::as_utf8(KnowledgeQuery->Text.c_str());
      KnowledgeResults->Text=UnicodeString(pugi::as_wide(aKnowledge.Search(strQuery,16000)).c_str());
      }
   catch(std::exception const& aError) { Log->Lines->Add(UnicodeString(pugi::as_wide(aError.what()).c_str())); }
   }
