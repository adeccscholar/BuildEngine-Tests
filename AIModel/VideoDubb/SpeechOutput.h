#pragma once
#include "SpeechPlan.h"
#include <windows.h>
#include <oleauto.h>

namespace videodubb {
namespace speech {
inline void Check(HRESULT aResult) {
   if(FAILED(aResult)) throw std::runtime_error("Speech COM operation failed: "+std::to_string(static_cast<long>(aResult)));
   }
struct Variant {
   VARIANT aValue;
   Variant() { VariantInit(&aValue); }
   ~Variant() { VariantClear(&aValue); }
   Variant(Variant const&) = delete;
   Variant& operator=(Variant const&) = delete;
   };
struct Release {
   void operator()(IDispatch* p) const noexcept { if(p) p->Release(); }
   };
using dispatch_ptr = std::unique_ptr<IDispatch,Release>;
inline dispatch_ptr Create(wchar_t const* szName) {
   CLSID aClass {};
   Check(CLSIDFromProgID(szName,&aClass));
   IDispatch* p = nullptr;
   Check(CoCreateInstance(aClass,nullptr,CLSCTX_INPROC_SERVER,IID_IDispatch,reinterpret_cast<void**>(&p)));
   return dispatch_ptr(p);
   }
inline void Invoke(IDispatch* p, wchar_t const* szName, WORD uFlags,
                   VARIANT* pArgs, UINT uCount, VARIANT* pResult = nullptr) {
   DISPID iId {};
   auto* szMutable = const_cast<wchar_t*>(szName);
   Check(p->GetIDsOfNames(IID_NULL,&szMutable,1,LOCALE_USER_DEFAULT,&iId));
   DISPID iPut = DISPID_PROPERTYPUT;
   DISPPARAMS aParams {pArgs,nullptr,uCount,0};
   if(uFlags == DISPATCH_PROPERTYPUT || uFlags == DISPATCH_PROPERTYPUTREF) {
      aParams.rgdispidNamedArgs = &iPut;
      aParams.cNamedArgs = 1;
      }
   Check(p->Invoke(iId,IID_NULL,LOCALE_USER_DEFAULT,uFlags,&aParams,pResult,nullptr,nullptr));
   }
inline void Text(Variant& a, wchar_t const* szText) {
   a.aValue.vt = VT_BSTR;
   a.aValue.bstrVal = SysAllocString(szText);
   if(!a.aValue.bstrVal) throw std::bad_alloc();
   }
inline void Reference(IDispatch* p, wchar_t const* szName, IDispatch* pValue) {
   Variant a;
   a.aValue.vt = VT_DISPATCH;
   a.aValue.pdispVal = pValue;
   if(pValue) pValue->AddRef();
   Invoke(p,szName,DISPATCH_PROPERTYPUTREF,&a.aValue,1);
   }
inline IDispatch* Dispatch(Variant const& a) {
   if(a.aValue.vt != VT_DISPATCH || !a.aValue.pdispVal)
      throw std::runtime_error("Expected speech automation object");
   return a.aValue.pdispVal;
   }
}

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
   auto pVoice = speech::Create(L"SAPI.SpVoice");
   speech::Variant aRequired, aVoices, aCount, aIndex, aToken;
   speech::Text(aRequired,L"Language=409");
   speech::Invoke(pVoice.get(),L"GetVoices",DISPATCH_METHOD,&aRequired.aValue,1,&aVoices.aValue);
   auto* pVoices = speech::Dispatch(aVoices);
   speech::Invoke(pVoices,L"Count",DISPATCH_PROPERTYGET,nullptr,0,&aCount.aValue);
   if(aCount.aValue.vt != VT_I4 || aCount.aValue.lVal <= 0)
      throw std::runtime_error("No installed en-US SAPI voice");
   aIndex.aValue.vt = VT_I4;
   aIndex.aValue.lVal = 0;
   speech::Invoke(pVoices,L"Item",DISPATCH_METHOD,&aIndex.aValue,1,&aToken.aValue);
   speech::Reference(pVoice.get(),L"Voice",speech::Dispatch(aToken));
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
         auto pStream = speech::Create(L"SAPI.SpFileStream");
         speech::Variant aFormat, aType;
         speech::Invoke(pStream.get(),L"Format",DISPATCH_PROPERTYGET,nullptr,0,&aFormat.aValue);
         aType.aValue.vt = VT_I4;
         aType.aValue.lVal = 22; // SAFT22kHz16BitMono
         speech::Invoke(speech::Dispatch(aFormat),L"Type",DISPATCH_PROPERTYPUT,&aType.aValue,1);
         speech::Variant aPath;
         speech::Text(aPath,aFile.c_str());
         VARIANT arrOpen[3] {};
         arrOpen[0].vt = VT_BOOL;
         arrOpen[0].boolVal = VARIANT_FALSE;
         arrOpen[1].vt = VT_I4;
         arrOpen[1].lVal = 3; // SSFMCreateForWrite
         arrOpen[2] = aPath.aValue;
         speech::Invoke(pStream.get(),L"Open",DISPATCH_METHOD,arrOpen,3);
         speech::Reference(pVoice.get(),L"AudioOutputStream",pStream.get());
         speech::Variant aText;
         speech::Text(aText,strWide.c_str());
         VARIANT arrSpeak[2] {};
         arrSpeak[0].vt = VT_I4;
         arrSpeak[0].lVal = 16; // SVSFIsNotXML
         arrSpeak[1] = aText.aValue;
         speech::Invoke(pVoice.get(),L"Speak",DISPATCH_METHOD,arrSpeak,2);
         speech::Invoke(pStream.get(),L"Close",DISPATCH_METHOD,nullptr,0);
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
