#ifndef MainFormH
#define MainFormH
#include <System.Classes.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <Vcl.Edge.hpp>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <thread>
#include <mutex>
#include <optional>
#include <string>
class TMainForm : public TForm {
__published:
   TPanel* Settings;
   TLabel* EndpointLabel;
   TLabel* SystemPromptLabel;
   TLabel* TemperatureLabel;
   TLabel* MaxTokensLabel;
   TLabel* RequestLabel;
   TLabel* ConversationLabel;
   TEdit* Endpoint;
   TEdit* SystemPrompt;
   TEdit* Temperature;
   TEdit* MaxTokens;
   TCheckBox* Thinking;
   TMemo* Conversation;
   TEdgeBrowser* RenderedConversation;
   TCheckBox* MarkdownView;
   void __fastcall MarkdownViewClick(TObject* Sender);
   TPanel* InputPanel;
   TMemo* Request;
   TButton* SendButton;
   TButton* ClearButton;
   TButton* NewConversationButton;
   TTimer* Timer;
   void __fastcall SendClick(TObject *Sender);
   void __fastcall ClearClick(TObject *Sender);
   void __fastcall NewConversationClick(TObject *Sender);
   void __fastcall TimerTick(TObject *Sender);
private:
   nlohmann::json aHistory=nlohmann::json::array();
   std::jthread aWorker;
   std::mutex aMutex;
   std::optional<nlohmann::json> aResult;
   std::string strPending;
   std::filesystem::path aPageDirectory;
   void RefreshMarkdown();
public:
   __fastcall TMainForm(TComponent* aOwner);
   __fastcall ~TMainForm();
   };
extern PACKAGE TMainForm* MainForm;
#endif
