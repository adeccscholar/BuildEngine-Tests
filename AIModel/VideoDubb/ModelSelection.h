#pragma once
#include "../AIConfiguration.h"
#include <ggml-backend.h>
#include <algorithm>
#include <iostream>
#include <string_view>

namespace videodubb {
/** \brief Resolve a local file or a catalog model identifier.
\details Uses the shared configuration and immutable catalog revision.
\param aModel File path or model ID.
\param aConfig Shared configuration file.
\returns Installed Whisper artifact path.
\throw std::exception On invalid or missing model.
\note Integrity verification remains the responsibility of AIModelComposer.
*/
inline std::filesystem::path ResolveModel(std::filesystem::path const& aModel,
                                          std::filesystem::path const& aConfig, std::string_view svFormat = "whisper-ggml") {
   namespace fs = std::filesystem;
   if(fs::is_regular_file(aModel)) return fs::absolute(aModel);
   if(aModel.has_parent_path() || aModel.has_root_path())
      throw std::runtime_error("Model file not found");
   auto const aSettings = adecc::models::AIConfiguration::Load(aConfig);
   pugi::xml_document aDoc;
   if(!aDoc.load_file(aSettings.theCatalog.c_str()))
      throw std::runtime_error("Cannot read model catalog");
   auto const aRoot = aDoc.child("modelCatalog");
   if(std::string_view(aRoot.attribute("schemaVersion").value()) != "1")
      throw std::runtime_error("Unsupported model catalog");
   auto const strId = aModel.string();
   auto const aEntry = aRoot.find_child_by_attribute("model", "id", strId.c_str());
   if(!aEntry || std::string_view(aEntry.attribute("format").value()) != svFormat ||
      std::string_view(aEntry.attribute("download").value()) != "eligible")
      throw std::runtime_error("Unknown, blocked or incompatible model: " + strId);
   std::string const strRevision = aEntry.child("source").attribute("revision").value();
   auto const aArtifact = aEntry.child("artifact");
   std::string const strArtifact = aArtifact.attribute("path").value();
   auto Safe = [](std::string_view sv) {
      return !sv.empty() && sv != "." && sv != ".." &&
         std::ranges::all_of(sv, [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
               (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
            });
      };
   if(!Safe(strId) || !Safe(strArtifact) || strRevision.size() != 40 ||
      !std::ranges::all_of(strRevision, [](char c) {
         return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
         }) || aArtifact.next_sibling("artifact"))
      throw std::runtime_error("Invalid model artifact declaration");
   auto const aPath = aSettings.theRoot / strId / strRevision / strArtifact;
   if(!fs::is_regular_file(aPath))
      throw std::runtime_error("Model not installed; use AIModelComposer install " + strId);
   return aPath;
   }

/** \brief Resolve a named GGML GPU to the Whisper GPU ordinal.
\param svDevice Exact GGML device name, or cpu.
\returns GPU ordinal or -1 for CPU.
\throw std::exception If the requested GPU is unavailable.
*/
inline int ResolveDevice(std::string_view svDevice) {
   if(svDevice == "cpu") return -1;
   int iOrdinal = 0;
   for(std::size_t u = 0; u < ggml_backend_dev_count(); ++u) {
      auto aDevice = ggml_backend_dev_get(u);
      auto const aType = ggml_backend_dev_type(aDevice);
      if(aType != GGML_BACKEND_DEVICE_TYPE_GPU && aType != GGML_BACKEND_DEVICE_TYPE_IGPU) continue;
      if(svDevice == ggml_backend_dev_name(aDevice)) {
         auto aBackend = ggml_backend_dev_init(aDevice, nullptr);
         if(!aBackend) throw std::runtime_error("Requested GPU initialization failed");
         ggml_backend_free(aBackend);
         std::cerr << "Selected GPU: " << ggml_backend_dev_name(aDevice)
                   << " (" << ggml_backend_dev_description(aDevice) << "), Whisper ordinal "
                   << iOrdinal << '\n';
         return iOrdinal;
         }
      ++iOrdinal;
      }
   throw std::runtime_error("GPU not found; specify an exact GGML device name, e.g. Vulkan1");
   }

inline void ListDevices() {
   for(std::size_t u = 0; u < ggml_backend_dev_count(); ++u) {
      auto aDevice = ggml_backend_dev_get(u);
      std::cout << ggml_backend_dev_name(aDevice) << " | "
                << ggml_backend_dev_description(aDevice) << '\n';
      }
   }
}
