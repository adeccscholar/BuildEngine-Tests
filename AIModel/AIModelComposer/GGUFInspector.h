#pragma once
#include <gguf.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <cstdio>
#include <memory>
#include <map>
#include <set>
#include <string>
#include <stdexcept>
#include <algorithm>

namespace adecc::models {
/** \brief Inspect GGUF metadata without allocating tensor payloads.
\details Uses the managed GGML parser with no tensor context. Reports names
before creating ggml_tensor objects, including names exceeding the ABI limit.
\param aPath Local GGUF artifact.
\returns Structural metadata and tensor inventory.
\throw std::runtime_error On invalid or inaccessible GGUF.
\note This is not a runtime or graph qualification.
*/
inline nlohmann::json InspectGGUF(std::filesystem::path const& aPath) {
   using json=nlohmann::json;
   if(!std::filesystem::is_regular_file(aPath)) throw std::runtime_error("GGUF file missing");
   std::unique_ptr<FILE,decltype(&std::fclose)> pFile(_wfopen(aPath.c_str(),L"rb"),std::fclose);
   if(!pFile) throw std::runtime_error("Cannot open GGUF");
   std::unique_ptr<gguf_context,decltype(&gguf_free)> pContext(
      gguf_init_from_file_ptr(pFile.get(),gguf_init_params{true,nullptr}),gguf_free);
   if(!pContext) throw std::runtime_error("GGUF metadata parser rejected file");
   auto const uBytes=std::filesystem::file_size(aPath);
   auto const uOffset=gguf_get_data_offset(pContext.get());
   if(uOffset>uBytes) throw std::runtime_error("GGUF data offset outside file");
   json aReport={{"schemaVersion",1},{"version",gguf_get_version(pContext.get())},
      {"bytes",uBytes},{"alignment",gguf_get_alignment(pContext.get())},{"data_offset",uOffset},
      {"ggml_name_capacity",GGML_MAX_NAME},{"metadata",json::object()},
      {"tensors",json::array()},{"long_names",json::array()},{"truncation_collisions",json::array()}};
   for(int64_t i=0;i<gguf_get_n_kv(pContext.get());++i) {
      auto const aType=gguf_get_kv_type(pContext.get(),i);
      json aValue;
      switch(aType) {
         case GGUF_TYPE_UINT8: aValue=gguf_get_val_u8(pContext.get(),i); break;
         case GGUF_TYPE_INT8: aValue=gguf_get_val_i8(pContext.get(),i); break;
         case GGUF_TYPE_UINT16: aValue=gguf_get_val_u16(pContext.get(),i); break;
         case GGUF_TYPE_INT16: aValue=gguf_get_val_i16(pContext.get(),i); break;
         case GGUF_TYPE_UINT32: aValue=gguf_get_val_u32(pContext.get(),i); break;
         case GGUF_TYPE_INT32: aValue=gguf_get_val_i32(pContext.get(),i); break;
         case GGUF_TYPE_UINT64: aValue=gguf_get_val_u64(pContext.get(),i); break;
         case GGUF_TYPE_INT64: aValue=gguf_get_val_i64(pContext.get(),i); break;
         case GGUF_TYPE_FLOAT32: aValue=gguf_get_val_f32(pContext.get(),i); break;
         case GGUF_TYPE_FLOAT64: aValue=gguf_get_val_f64(pContext.get(),i); break;
         case GGUF_TYPE_BOOL: aValue=gguf_get_val_bool(pContext.get(),i); break;
         case GGUF_TYPE_STRING: aValue=gguf_get_val_str(pContext.get(),i); break;
         case GGUF_TYPE_ARRAY: aValue={{"element_type",gguf_type_name(gguf_get_arr_type(pContext.get(),i))},
            {"count",gguf_get_arr_n(pContext.get(),i)}}; break;
         default: throw std::runtime_error("Unsupported GGUF metadata type");
         }
      aReport["metadata"][gguf_get_key(pContext.get(),i)]=std::move(aValue);
      }
   std::map<std::string,std::string> mpNames;
   std::map<std::string,std::size_t> mpTypes;
   std::size_t uMax=0;
   for(int64_t i=0;i<gguf_get_n_tensors(pContext.get());++i) {
      std::string const strName=gguf_get_tensor_name(pContext.get(),i);
      auto const uSize=gguf_get_tensor_size(pContext.get(),i);
      auto const uPosition=gguf_get_tensor_offset(pContext.get(),i);
      if(uPosition>uBytes-uOffset || uSize>uBytes-uOffset-uPosition)
         throw std::runtime_error("Tensor outside GGUF file: "+strName);
      uMax=std::max(uMax,strName.size());
      if(strName.size()>=GGML_MAX_NAME) aReport["long_names"].push_back(strName);
      auto const [aIt,bNew]=mpNames.emplace(strName.substr(0,GGML_MAX_NAME-1),strName);
      if(!bNew) aReport["truncation_collisions"].push_back({aIt->second,strName});
      auto const* pShape=gguf_get_tensor_ne(pContext.get(),i);
      json aShape=json::array();
      for(int j=0;j<GGML_MAX_DIMS;++j) aShape.push_back(pShape[j]);
      std::string const strType=ggml_type_name(gguf_get_tensor_type(pContext.get(),i));
      ++mpTypes[strType];
      aReport["tensors"].push_back({{"name",strName},{"shape",aShape},{"type",strType},
         {"offset",uPosition},{"bytes",uSize}});
      }
   aReport["tensor_count"]=gguf_get_n_tensors(pContext.get());
   aReport["maximum_name_bytes"]=uMax;
   aReport["tensor_types"]=mpTypes;
   aReport["names_fit_ggml"]=aReport["long_names"].empty() && aReport["truncation_collisions"].empty();
   return aReport;
   }
}
