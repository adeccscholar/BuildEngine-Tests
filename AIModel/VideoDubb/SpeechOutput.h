#pragma once
#include "SpeechPlan.h"
#include <windows.h>
#include <sapi.h>
#include <sphelper.h>
#include <wrl/client.h>

namespace videodubb {
/** \brief Export continuous review texts and synthesize English WAV files using Windows SAPI.
\details Uses an installed English voice; does not perform duration adaptation or voice cloning.
\param aInput Completed translation directory.
\param aOutput New output directory.
\throw std::exception On invalid records or synthesis failure.
*/
inline void Speak(fs::path const& aInput, fs::path const& aOutput) {
   auto const aManifest = ReadRecord(aInput / "manifest.json");
   if(aManifest.at("complete") != true) throw std::runtime_error("Incomplete translation");
   auto const uCount = aManifest.at("segment_count").get<std::size_t>();
   if(!fs::create_directory(aOutput)) throw std::runtime_error("Output directory must be new");
   std::ofstream aGerman(aOutput/"transcript-de.txt"), aEnglish(aOutput/"transcript-en.txt");
   if(!aGerman || !aEnglish) throw std::runtime_error("Cannot create transcripts");
   struct Com {
      Com() { if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) throw std::runtime_error("COM initialization failed"); }
      ~Com() { CoUninitialize(); }
      } aCom;
   auto Check = [](HRESULT aResult) {
      if(FAILED(aResult)) throw std::runtime_error("SAPI operation failed: "+std::to_string(static_cast<long>(aResult)));
      };
   Microsoft::WRL::ComPtr<ISpVoice> pVoice;
   Check(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_ISpVoice,reinterpret_cast<void**>(pVoice.GetAddressOf())));
   Microsoft::WRL::ComPtr<ISpObjectToken> pToken;
   Check(SpFindBestToken(SPCAT_VOICES,L"Language=409",nullptr,pToken.GetAddressOf()));
   Check(pVoice->SetVoice(pToken.Get()));
   std::size_t uSpoken = 0, uBlocked = 0;
   for(std::size_t uId = 0; uId < uCount; ++uId) {
      auto const aRecord = ReadRecord(aInput/("segment-"+std::to_string(uId)+".json"));
      if(aRecord.at("id") != uId) throw std::runtime_error("Segment ID mismatch");
      auto const strGerman = aRecord.at("source_text").get<std::string>();
      auto strEnglish = aRecord.at("target_text").get<std::string>();
      auto strStatus = aRecord.at("status").get<std::string>();
      if(strStatus == "rejected") {
         try { strEnglish = correction::TranslationText(aRecord.at("response")); strStatus = "review"; }
         catch(std::exception const&) {}
         }
      if(!strGerman.empty()) aGerman << strGerman << "\n\n";
      if(strStatus == "review") aEnglish << strEnglish << "\n\n";
      else if(strStatus != "empty") aEnglish << "[Untranslated segment " << uId << "]\n\n";
      json aResult = {{"id",uId},{"start_sample",aRecord.at("start_sample")},
         {"end_sample",aRecord.at("end_sample")},{"status",strStatus}};
      if(strStatus == "review" && !strEnglish.empty()) {
         auto const iSize = MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,strEnglish.data(),static_cast<int>(strEnglish.size()),nullptr,0);
         if(iSize <= 0) throw std::runtime_error("Invalid UTF-8 translation");
         std::wstring strWide(static_cast<std::size_t>(iSize),L'\0');
         if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,strEnglish.data(),static_cast<int>(strEnglish.size()),strWide.data(),iSize) != iSize)
            throw std::runtime_error("UTF-8 conversion failed");
         auto const strFile = "segment-"+std::to_string(uId)+".wav";
         auto const aFile = aOutput/strFile;
         Microsoft::WRL::ComPtr<ISpStream> pStream;
         CSpStreamFormat aFormat;
         Check(aFormat.AssignFormat(SPSF_22kHz16BitMono));
         Check(SPBindToFile(aFile.c_str(),SPFM_CREATE_ALWAYS,pStream.GetAddressOf(),&aFormat.FormatId(),aFormat.WaveFormatExPtr()));
         Check(pVoice->SetOutput(pStream.Get(),TRUE));
         Check(pVoice->Speak(strWide.c_str(),SPF_IS_NOT_XML,nullptr));
         Check(pVoice->SetOutput(nullptr,TRUE));
         Check(pStream->Close());
         aResult["file"] = strFile;
         ++uSpoken;
         }
      else if(strStatus != "empty") ++uBlocked;
      Publish(aOutput/("segment-"+std::to_string(uId)+".json"),aResult);
      }
   aGerman.close(); aEnglish.close();
   if(!aGerman || !aEnglish) throw std::runtime_error("Transcript write failed");
   Publish(aOutput/"manifest.json",{{"schemaVersion",1},{"complete",true},{"segment_count",uCount},
      {"spoken_segments",uSpoken},{"blocked_segments",uBlocked},{"synchronized",false},{"engine","Windows SAPI"}});
   std::cerr << "Speech: " << uSpoken << " generated; " << uBlocked << " blocked\n";
   }
}
