#pragma once
#include "Transcription.h"
#include "../QwenVoice/VoiceProfile.h"
#include <numeric>
#include <sstream>

namespace videodubb {
/** \brief Compare recognized and expected text without ASCII punctuation or case.
\details Non-ASCII bytes are preserved; Unicode case folding is not performed.
\param strText Text to tokenize.
\returns Ordered words.
*/
inline std::vector<std::string> ReferenceWords(std::string strText) {
   for(auto& ch:strText) {
      auto const u=static_cast<unsigned char>(ch);
      if(u<128) ch=std::isalnum(u)?static_cast<char>(std::tolower(u)):' ';
      }
   std::istringstream aInput(strText);
   std::vector<std::string> vec;
   for(std::string strWord;aInput>>strWord;) vec.push_back(strWord);
   return vec;
   }

/** \brief Calculate word edit distance for reference evaluation.
\param strExpected Expected transcript.
\param strActual Recognized transcript.
\returns Word error rate and counts.
*/
inline json CompareReference(std::string const& strExpected,std::string const& strActual) {
   auto const vecExpected=ReferenceWords(strExpected);
   auto const vecActual=ReferenceWords(strActual);
   std::vector<std::size_t> vecRow(vecActual.size()+1);
   std::iota(vecRow.begin(),vecRow.end(),0);
   for(std::size_t u=0;u<vecExpected.size();++u) {
      auto uDiagonal=vecRow[0]++;
      for(std::size_t v=0;v<vecActual.size();++v) {
         auto const uOld=vecRow[v+1];
         vecRow[v+1]=std::min({uOld+1,vecRow[v]+1,uDiagonal+(vecExpected[u]!=vecActual[v])});
         uDiagonal=uOld;
         }
      }
   return {{"expected_words",vecExpected.size()},{"recognized_words",vecActual.size()},
      {"word_edits",vecRow.back()},{"wer",vecExpected.empty()?json(nullptr):json(double(vecRow.back())/vecExpected.size())},
      {"recognized_text",strActual},{"exact_normalized_match",vecRow.back()==0}};
   }

/** \brief Form a candidate consensus of model-specific speaker embeddings.
\details Selects the cosine medoid, excludes vectors below the supplied similarity threshold,
and averages accepted unit vectors. This is not a calibrated identity verifier.
\param vecReferences Extracted embeddings from the same model and speaker.
\param flThreshold Experimental cosine threshold.
\returns Candidate embedding and per-reference scores.
\throw std::runtime_error On invalid or insufficient vectors.
*/
inline json CombineReferenceEmbeddings(std::vector<std::vector<float>> vecReferences,double flThreshold=0.8) {
   if(vecReferences.size()<2 || vecReferences.front().empty()) throw std::runtime_error("Need multiple embeddings");
   auto Normalize=[](std::vector<float>& vec) {
      double flNorm=0;
      for(float fl:vec) {
         if(!std::isfinite(fl)) throw std::runtime_error("Invalid embedding");
         flNorm+=double(fl)*fl;
         }
      if(flNorm<=0) throw std::runtime_error("Zero embedding");
      for(auto& fl:vec) fl=static_cast<float>(fl/std::sqrt(flNorm));
      };
   for(auto& vec:vecReferences) {
      if(vec.size()!=vecReferences.front().size()) throw std::runtime_error("Embedding dimension mismatch");
      Normalize(vec);
      }
   auto Cosine=[](auto const& a,auto const& b) {
      return std::inner_product(a.begin(),a.end(),b.begin(),0.0);
      };
   std::size_t uMedoid=0;
   double flBest=-std::numeric_limits<double>::infinity();
   for(std::size_t u=0;u<vecReferences.size();++u) {
      double flScore=0;
      for(auto const& vec:vecReferences) flScore+=Cosine(vecReferences[u],vec);
      if(flScore>flBest) { flBest=flScore; uMedoid=u; }
      }
   std::vector<float> vecMean(vecReferences.front().size(),0);
   json aScores=json::array();
   std::size_t uAccepted=0;
   for(auto const& vec:vecReferences) {
      auto const flScore=Cosine(vecReferences[uMedoid],vec);
      bool const bAccept=flScore>=flThreshold;
      aScores.push_back({{"cosine_to_medoid",flScore},{"accepted",bAccept}});
      if(bAccept) {
         ++uAccepted;
         for(std::size_t u=0;u<vec.size();++u) vecMean[u]+=vec[u];
         }
      }
   if(uAccepted<2) throw std::runtime_error("Insufficient consistent embeddings");
   Normalize(vecMean);
   return {{"embedding",vecMean},{"medoid_index",uMedoid},{"accepted_count",uAccepted},
      {"threshold",flThreshold},{"scores",aScores},{"qualified",false}};
   }
}
