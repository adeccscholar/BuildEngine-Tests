#include <vcl.h>
#pragma hdrstop
#include "MainForm.h"
#include <curl/curl.h>
#include <Windows.h>
#include <memory>
#include <stdexcept>
#include <cmath>
#pragma package(smart_init)
#pragma resource "*.dfm"
TMainForm* MainForm=nullptr;
using json=nlohmann::json;
namespace {
std::string ToUtf8(UnicodeString const& a) {
   if(a.IsEmpty()) return {};
   int iSize=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,a.c_str(),a.Length(),nullptr,0,nullptr,nullptr);
   if(iSize<=0) throw std::runtime_error("UTF-8 conversion failed");
   std::string str(iSize,'\0');
   if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,a.c_str(),a.Length(),str.data(),iSize,nullptr,nullptr)!=iSize)
      throw std::runtime_error("UTF-8 conversion failed");
   return str;
   }
UnicodeString ToUnicode(std::string const& str) {
   if(str.empty()) return {};
   int iSize=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,str.data(),static_cast<int>(str.size()),nullptr,0);
   if(iSize<=0) throw std::runtime_error("Invalid UTF-8");
   std::wstring strWide(iSize,L'\0');
   if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,str.data(),static_cast<int>(str.size()),strWide.data(),iSize)!=iSize)
      throw std::runtime_error("UTF-8 conversion failed");
   return UnicodeString(strWide.c_str());
   }
/** \brief Append text with Windows line endings to the display.
\details Preserve existing paragraphs and normalize CR, LF and CRLF without modifying the conversation history.
\param aMemo Destination memo.
\param strText Text to display.
*/
void AppendDisplay(TMemo* aMemo, UnicodeString const& strText) {
   UnicodeString strNormalized;
   for(int i=1;i<=strText.Length();++i) {
      if(strText[i]==L'\r') {
         if(i<strText.Length() && strText[i+1]==L'\n') ++i;
         strNormalized+=L"\r\n";
         }
      else if(strText[i]==L'\n') strNormalized+=L"\r\n";
      else strNormalized+=strText[i];
      }
   aMemo->SelStart=aMemo->GetTextLen();
   aMemo->SelLength=0;
   aMemo->SelText=strNormalized+L"\r\n";
   aMemo->Perform(EM_SCROLLCARET, static_cast<WPARAM>(0), static_cast<LPARAM>(0));
   }
json Send(std::string const& strUrl,json const& aRequest,std::stop_token aStop) {
   std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> p(curl_easy_init(),curl_easy_cleanup);
   if(!p) throw std::runtime_error("curl init failed");
   auto* pHeaders=curl_slist_append(nullptr,"Content-Type: application/json");
   if(!pHeaders) throw std::runtime_error("Header allocation failed");
   std::unique_ptr<curl_slist,decltype(&curl_slist_free_all)> pList(pHeaders,curl_slist_free_all);
   std::string strBody=aRequest.dump(),strResponse;
   auto Set=[&](CURLoption a,auto b) {
      if(curl_easy_setopt(p.get(),a,b)!=CURLE_OK) throw std::runtime_error("curl option failed");
      };
   Set(CURLOPT_URL,strUrl.c_str());
   Set(CURLOPT_PROTOCOLS_STR,"http");
   Set(CURLOPT_PROXY,"");
   Set(CURLOPT_HTTPHEADER,pList.get());
   Set(CURLOPT_POSTFIELDS,strBody.c_str());
   Set(CURLOPT_POSTFIELDSIZE_LARGE,static_cast<curl_off_t>(strBody.size()));
   Set(CURLOPT_CONNECTTIMEOUT,5L);
   Set(CURLOPT_TIMEOUT,300L);
   Set(CURLOPT_NOPROGRESS,0L);
   Set(CURLOPT_XFERINFODATA,&aStop);
   Set(CURLOPT_XFERINFOFUNCTION,+[](void* pData,curl_off_t,curl_off_t,curl_off_t,curl_off_t)->int {
      return static_cast<std::stop_token*>(pData)->stop_requested()?1:0;
      });
   Set(CURLOPT_WRITEDATA,&strResponse);
   Set(CURLOPT_WRITEFUNCTION,+[](char* pData,std::size_t uSize,std::size_t uCount,void* pUser)->std::size_t {
      auto& str=*static_cast<std::string*>(pUser);
      auto uBytes=uSize*uCount;
      if(uBytes>1048576-str.size()) return 0;
      try { str.append(pData,uBytes); } catch(...) { return 0; }
      return uBytes;
      });
   auto aCode=curl_easy_perform(p.get());
   if(aCode!=CURLE_OK) throw std::runtime_error(curl_easy_strerror(aCode));
   long iStatus{};
   curl_easy_getinfo(p.get(),CURLINFO_RESPONSE_CODE,&iStatus);
   auto aResult=json::parse(strResponse);
   if(iStatus!=200) throw std::runtime_error(aResult.value("error",std::string("HTTP error")));
   return aResult;
   }
}
__fastcall TMainForm::TMainForm(TComponent* aOwner):TForm(aOwner) {}
__fastcall TMainForm::~TMainForm() {
   Timer->Enabled=false;
   if(aWorker.joinable()) { aWorker.request_stop(); aWorker.join(); }
   }
void __fastcall TMainForm::SendClick(TObject*) {
   if(aWorker.joinable()) return;
   try {
      auto strUrl=ToUtf8(Endpoint->Text);
      if(!strUrl.starts_with("http://127.0.0.1:") || strUrl.find_first_not_of("0123456789",17)!=std::string::npos)
         throw std::runtime_error("Use http://127.0.0.1:PORT");
      auto str=ToUtf8(Request->Text);
      if(str.empty()) return;
      auto aMessages=json::array();
      auto strSystem=ToUtf8(SystemPrompt->Text);
      if(!strSystem.empty()) aMessages.push_back({{"role","system"},{"content",strSystem}});
      for(auto const& a:aHistory) aMessages.push_back(a);
      auto strPrompt=str+(Thinking->Checked?"\n/think":"\n/no_think");
      aMessages.push_back({{"role","user"},{"content",strPrompt}});
      auto fl=std::stod(ToUtf8(Temperature->Text));
      auto iMax=std::stoi(ToUtf8(MaxTokens->Text));
      if(!std::isfinite(fl)||fl<0||fl>2||iMax<1||iMax>1024) throw std::runtime_error("Invalid sampling parameters");
      json aRequest={{"messages",aMessages},{"temperature",fl},{"max_tokens",iMax}};
      strPending=str;
      AppendDisplay(Conversation,L"User:\r\n"+Request->Text+L"\r\n");
      SendButton->Enabled=false;
      NewConversationButton->Enabled=false;
      aWorker=std::jthread([this,strUrl,aRequest](std::stop_token aStop) {
         json a;
         try { a=Send(strUrl+"/v1/chat",aRequest,aStop); }
         catch(std::exception const& e) { a={{"error",e.what()}}; }
         std::scoped_lock aLock(aMutex);
         aResult=std::move(a);
         });
      Request->Clear();
      }
   catch(std::exception const& e) { Conversation->Lines->Add(UnicodeString(e.what())); SendButton->Enabled=true; NewConversationButton->Enabled=true; }
   }
void __fastcall TMainForm::ClearClick(TObject*) {
   Conversation->Clear();
   }
void __fastcall TMainForm::NewConversationClick(TObject*) {
   if(aWorker.joinable()) return;
   aHistory=json::array();
   Conversation->Clear();
   }
void __fastcall TMainForm::TimerTick(TObject*) {
   std::optional<json> a;
   { std::scoped_lock aLock(aMutex); a.swap(aResult); }
   if(!a) return;
   if(aWorker.joinable()) aWorker.join();
   SendButton->Enabled=true;
   NewConversationButton->Enabled=true;
   try {
      if(a->contains("error")) Conversation->Lines->Add(L"Error: "+ToUnicode(a->at("error").get<std::string>()));
      else {
         auto str=a->at("content").get<std::string>();
         AppendDisplay(Conversation,L"Assistant:\r\n"+ToUnicode(str)+L"\r\n");
         aHistory.push_back({{"role","user"},{"content",strPending}});
         aHistory.push_back({{"role","assistant"},{"content",str}});
         if(a->contains("metrics")) AppendDisplay(Conversation,L"Metrics:\r\n"+ToUnicode(a->at("metrics").dump(2))+L"\r\n");
         }
      }
   catch(std::exception const& e) { Conversation->Lines->Add(UnicodeString(e.what())); }
   }
