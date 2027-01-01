#ifndef MainFormH
#define MainFormH
#include <System.Classes.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.ComCtrls.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <filesystem>
#include <memory>
#include <thread>
#include <mutex>
#include <atomic>
#include <vector>
#include <string>

class TMainForm : public TForm {
__published:
   TPageControl* Pages;
   TTabSheet* ModelPage;
   TTabSheet* KnowledgePage;
   TTabSheet* TrainingPage;
   TListView* Corpora;
   TButton* KnowledgeRefresh;
   TButton* KnowledgeImport;
   TButton* KnowledgeCancel;
   TButton* KnowledgeActivate;
   TButton* KnowledgeSearch;
   TEdit* KnowledgeQuery;
   TMemo* KnowledgeResults;
   void __fastcall KnowledgeActivateClick(TObject* Sender);
   void __fastcall KnowledgeSearchClick(TObject* Sender);
   void __fastcall KnowledgeImportClick(TObject* Sender);
   void __fastcall KnowledgeCancelClick(TObject* Sender);
   TButton* KnowledgeInitialize;
   TMemo* TrainingStatus;
   void __fastcall KnowledgeRefreshClick(TObject* Sender);
   void __fastcall KnowledgeInitializeClick(TObject* Sender);
   TListView* Models;
   TMemo* Log;
   TPanel* Toolbar;
   TButton* RefreshButton;
   TButton* InstallButton;
   TButton* VerifyButton;
   TButton* StartButton;
   TButton* StopButton;
   TTimer* Timer;
   void __fastcall RefreshClick(TObject *Sender);
   void __fastcall InstallClick(TObject *Sender);
   void __fastcall VerifyClick(TObject *Sender);
   void __fastcall StartClick(TObject *Sender);
   void __fastcall StopClick(TObject *Sender);
   void __fastcall TimerTick(TObject *Sender);
private:
   struct Job {
      std::wstring strId;
      std::atomic_bool bDone { false };
      std::jthread theThread;
      };
   std::filesystem::path theConfig, theRoot, theCatalog, theBin, theKnowledgeRoot;
   std::vector<std::unique_ptr<Job>> vecJobs;
   std::mutex theMutex;
   std::vector<std::wstring> vecOutput;
   void Launch(std::wstring const& strId, std::filesystem::path const& theExe,
               std::vector<std::wstring> vecArgs, bool bPersistent);
   void RunComposer(std::wstring const& strCommand);
   void Append(std::wstring strLine);
public:
   __fastcall TMainForm(TComponent* theOwner);
   __fastcall ~TMainForm();
   };
extern PACKAGE TMainForm* MainForm;
#endif
