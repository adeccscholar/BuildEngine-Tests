// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

#include "BookLookup.h"
#include <chrono>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <utility>

/**
\brief Validates a GTIN-8, GTIN-12, GTIN-13 or GTIN-14.
\details Preserves leading zeroes and checks the GS1 modulo-10 check digit.
\param svCode Exact numeric barcode payload.
\returns True for a supported length and correct check digit.
\throw Nothing.
*/
[[nodiscard]] inline bool IsProductGTIN(std::string_view svCode) noexcept {
   if(svCode.size()!=8 && svCode.size()!=12 &&
      svCode.size()!=13 && svCode.size()!=14)return false;
   int iSum=0;
   int iWeight=1;
   bool boNonzero=false;
   for(auto it=svCode.rbegin();it!=svCode.rend();++it) {
      if(*it<'0' || *it>'9')return false;
      boNonzero=boNonzero || *it!='0';
      iSum+=(*it-'0')*iWeight;
      iWeight=4-iWeight;
   }
   return boNonzero && iSum%10==0 && !IsIsbn13(svCode);
}

/**
\brief Restrict automatic lookups to genuine retail barcode symbologies.
\details Numeric QR and arbitrary Code 128 payloads are not presumed GTINs.
\param svCode Decoded payload.
\param svType Decoder-reported symbology.
\returns True for an eligible retail code with a valid check digit.
\throw Nothing.
*/
[[nodiscard]] inline bool IsRetailProduct(std::string_view svCode,
   std::string_view svType) {
   std::string strType;
   for(unsigned char uChar:svType)
      if(std::isalnum(uChar))strType+=static_cast<char>(std::toupper(uChar));
   return IsProductGTIN(svCode) &&
      (strType=="EAN8" || strType=="EAN13" || strType=="UPCA" ||
       strType=="ITF14" || strType=="GTIN14");
}

/** \brief Provider-sourced food metadata; missing values remain empty. */
struct ProductMetadata {
   std::string strCode,strName,strBrands,strQuantity,strIngredients,
      strAllergens,strNutriScore,strNova,strCategories,strImageURL,strSourceURL,
      strStatus,strImageStatus;
   std::vector<std::pair<std::string,std::string>> vecNutrients;
   cv::Mat aImage;
   bool boFound{};
};

/**
\brief Exact GTIN lookup in Open Food Facts.
\details Reuses the bounded verified HTTPS transport. Cache and request
   spacing protect the provider; all operations run outside the GUI thread.
*/
class ProductLookup final {
   struct CacheEntry {
      ProductMetadata aProduct;
      std::chrono::steady_clock::time_point aExpiry;
   };
   static inline std::mutex aMutex;
   static inline std::unordered_map<std::string,CacheEntry> mpCache;
   static inline std::chrono::steady_clock::time_point aNextRequest{};

   static std::string Field(nlohmann::json const& aObject,
      char const* szField) {
      if(!aObject.is_object() || !aObject.contains(szField))return {};
      auto const& aValue=aObject.at(szField);
      if(aValue.is_string())return aValue.get<std::string>();
      if(aValue.is_number())return aValue.dump();
      return {};
   }

public:
   /**
   \brief Parse provider metadata without network access.
   \details Reject mismatched GTIN records, preserving missing fields.
   \param aRoot REST response.
   \param strCode Requested GTIN.
   \returns Exact product record or an explicit not-found result.
   \throw std::runtime_error On an unexpected response identity.
   */
   [[nodiscard]] static ProductMetadata Parse(nlohmann::json const& aRoot,
      std::string const& strCode) {
      ProductMetadata aProduct;
      aProduct.strCode=strCode;
      aProduct.strSourceURL="https://world.openfoodfacts.org/product/"+strCode;
      aProduct.strStatus="No product record returned by Open Food Facts";
      if(!aRoot.is_object() || !aRoot.contains("product") ||
         !aRoot.at("product").is_object())return aProduct;
      auto const& aData=aRoot.at("product");
      std::string const strReturned=Field(aData,"code");
      auto const Normalize=[](std::string const& strValue) -> std::string_view {
         auto const uFirst=strValue.find_first_not_of('0');
         return uFirst==std::string::npos?std::string_view{}:
            std::string_view{strValue}.substr(uFirst);
         };
      if(strReturned.empty() || Normalize(strReturned)!=Normalize(strCode))
         throw std::runtime_error("Open Food Facts returned a different or missing GTIN");
      aProduct.boFound=true;
      aProduct.strStatus="Exact product record found";
      aProduct.strName=Field(aData,"product_name");
      aProduct.strBrands=Field(aData,"brands");
      aProduct.strQuantity=Field(aData,"quantity");
      aProduct.strIngredients=Field(aData,"ingredients_text");
      aProduct.strAllergens=Field(aData,"allergens");
      aProduct.strCategories=Field(aData,"categories");
      aProduct.strNutriScore=Field(aData,"nutriscore_grade");
      aProduct.strNova=Field(aData,"nova_group");
      aProduct.strImageURL=Field(aData,"image_front_url");
      if(aData.contains("nutriments") && aData.at("nutriments").is_object()) {
         auto const& aNutrients=aData.at("nutriments");
         for(auto const& [szKey,szLabel,szUnit]:
            std::array<std::array<char const*,3>,8>{{
               {{"energy-kcal_100g","Energy","kcal"}},
               {{"energy_100g","Energy","kJ"}},
               {{"fat_100g","Fat","g"}},
               {{"saturated-fat_100g","Saturated fat","g"}},
               {{"carbohydrates_100g","Carbohydrates","g"}},
               {{"sugars_100g","Sugars","g"}},
               {{"proteins_100g","Protein","g"}},
               {{"salt_100g","Salt","g"}}
            }}) {
            if(!aNutrients.contains(szKey) || !aNutrients.at(szKey).is_number())continue;
            aProduct.vecNutrients.emplace_back(szLabel,
               aNutrients.at(szKey).dump()+" "+szUnit);
         }
      }
      return aProduct;
   }

   /**
   \brief Fetch one product and its optional front image.
   \details A five-second minimum interval limits uncached product queries.
      Exact successful results and negative results use separate cache TTLs.
   \param strCode Valid normalized retail GTIN.
   \returns Provider result or explicit failure status.
   \throw std::runtime_error For invalid GTIN or transport failures.
   */
   [[nodiscard]] static ProductMetadata Lookup(std::string const& strCode) {
      if(!IsProductGTIN(strCode))throw std::runtime_error("Invalid product GTIN");
      {
         std::scoped_lock const aLock{aMutex};
         auto const it=mpCache.find(strCode);
         auto const aNow=std::chrono::steady_clock::now();
         if(it!=mpCache.end() && aNow<it->second.aExpiry) {
            ProductMetadata aResult=it->second.aProduct;
            aResult.strStatus+=" (cached)";
            return aResult;
         }
         if(aNow<aNextRequest)
            throw std::runtime_error("Open Food Facts request interval or provider backoff active; retry later");
         aNextRequest=aNow+std::chrono::seconds{5};
      }
      ProductMetadata aProduct;
      try {
         std::string const strPayload=BookHttp::Get(
            "https://world.openfoodfacts.org/api/v3/product/"+strCode+
            "?fields=code,product_name,brands,quantity,ingredients_text,allergens,categories,nutriscore_grade,nova_group,nutriments,image_front_url",
            2500L,6500L);
         aProduct=Parse(strPayload.empty()?nlohmann::json::object():
            nlohmann::json::parse(strPayload),strCode);
      }
      catch(RateLimited const& aError) {
         std::scoped_lock const aLock{aMutex};
         aNextRequest=std::chrono::steady_clock::now()+
            std::chrono::seconds{std::max(5L,aError.iRetrySeconds)};
         throw;
      }
      if(aProduct.boFound && !aProduct.strImageURL.empty()) {
         try {
            std::string const strBytes=BookHttp::Get(aProduct.strImageURL);
            if(!strBytes.empty()) {
               std::vector<unsigned char> const vecBytes(strBytes.begin(),strBytes.end());
               aProduct.aImage=cv::imdecode(vecBytes,cv::IMREAD_COLOR);
            }
            if(aProduct.aImage.empty())aProduct.strImageStatus="Product image unavailable";
         }
         catch(std::exception const& aError) {
            aProduct.strImageStatus=aError.what();
         }
      }
      {
         std::scoped_lock const aLock{aMutex};
         if(mpCache.size()>=64)mpCache.clear();
         mpCache[strCode]={aProduct,std::chrono::steady_clock::now()+
            (aProduct.boFound?std::chrono::minutes{60}:std::chrono::minutes{5})};
      }
      return aProduct;
   }
};
