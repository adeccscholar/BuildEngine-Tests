#include "../AIConfiguration.h"
#include "NativeTransfer.h"
#include "GGUFInspector.h"

#include <pugixml.hpp>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <tchar.h>

namespace adecc::models {
namespace fs = std::filesystem;


struct Artifact {
   std::string strPath;
   std::string strUrl;
   std::string strSha256;
   std::optional<std::uint64_t> uBytes;
   };

struct Model {
   std::string strId;
   std::string strProject;
   std::string strLicense;
   std::string strRevision;
   std::string strRepository;
   std::string strRuntime;
   bool bEligible {};
   std::vector<Artifact> vecArtifacts;
   };

[[nodiscard]] bool IsHex(std::string_view svValue, std::size_t uLength) {
   return svValue.size() == uLength && std::ranges::all_of(svValue, [](char c) {
      return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
      });
   }

[[nodiscard]] std::string LowerAscii(std::string strValue) {
   std::ranges::transform(strValue, strValue.begin(), [](char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
      });
   return strValue;
   }

/** \brief Validate a portable Windows path component.
    \details Rejects separators, traversal, reserved device names, and ambiguous suffixes.
    \param svValue Component to validate.
    \returns True for a safe component.
    \throw std::bad_alloc If normalization fails.
*/
[[nodiscard]] bool SafeComponent(std::string_view svValue) {
   if(svValue.empty() || svValue.front() == '.' || svValue.back() == '.'
      || !std::ranges::all_of(svValue, [](char c) {
         return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
             || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
         }))
      return false;
   auto const strBase = LowerAscii(std::string { svValue.substr(0, svValue.find('.')) });
   if(strBase == "con" || strBase == "prn" || strBase == "aux" || strBase == "nul")
      return false;
   return !(strBase.size() == 4 && (strBase.starts_with("com") || strBase.starts_with("lpt"))
      && strBase.back() >= '0' && strBase.back() <= '9');
   }

[[nodiscard]] bool SafePath(std::string_view svPath) {
   for(;;) {
      auto const uSlash = svPath.find('/');
      if(!SafeComponent(svPath.substr(0, uSlash))) return false;
      if(uSlash == std::string_view::npos) return true;
      svPath.remove_prefix(uSlash + 1);
      }
   }

[[nodiscard]] std::string Required(pugi::xml_node const theNode, char const* szName) {
   std::string strValue { theNode.attribute(szName).value() };
   if(strValue.empty()) throw std::runtime_error { std::string("missing attribute: ") + szName };
   return strValue;
   }

[[nodiscard]] std::optional<std::uint64_t> ParseBytes(pugi::xml_attribute const theAttr) {
   if(!theAttr) return std::nullopt;
   std::string_view const svValue { theAttr.value() };
   std::uint64_t uValue {};
   auto const [pEnd, theError] = std::from_chars(svValue.data(), svValue.data() + svValue.size(), uValue);
   if(theError != std::errc {} || pEnd != svValue.data() + svValue.size() || uValue == 0)
      throw std::runtime_error { "invalid artifact byte count" };
   return uValue;
   }

/** \brief Read and validate installation-relevant catalog constraints.
    \details The XSD defines the exchange format; conditional eligibility and Windows path
    checks are enforced at runtime before any download. No library FSM is invoked.
    \param theFile Explicit catalog file.
    \returns Models declared by the catalog.
    \throw std::exception On invalid XML or unsafe acquisition metadata.
*/
[[nodiscard]] std::vector<Model> LoadCatalog(fs::path const& theFile) {
   pugi::xml_document theDocument;
   auto const theResult = theDocument.load_file(theFile.c_str());
   if(!theResult) throw std::runtime_error { theResult.description() };
   auto const theRoot = theDocument.document_element();
   if(std::string_view { theRoot.name() } != "modelCatalog"
      || Required(theRoot, "schemaVersion") != "1" || Required(theRoot, "status") != "proposal")
      throw std::runtime_error { "unsupported model catalog" };
   std::set<std::string> theIds;
   std::vector<Model> vecModels;
   for(auto const theNode : theRoot.children("model")) {
      Model theModel;
      theModel.strId = Required(theNode, "id");
      theModel.strProject = Required(theNode, "project");
      theModel.strLicense = Required(theNode, "license");
      theModel.strRuntime = Required(theNode, "runtime");
      auto const strDownload = Required(theNode, "download");
      if(strDownload != "eligible" && strDownload != "blocked")
         throw std::runtime_error { "invalid download state" };
      if(theModel.strRuntime != "pending" && theModel.strRuntime != "blocked")
         throw std::runtime_error { "invalid runtime state" };
      theModel.bEligible = strDownload == "eligible";
      if(!SafeComponent(theModel.strId) || !theIds.insert(LowerAscii(theModel.strId)).second)
         throw std::runtime_error { "unsafe or duplicate model ID" };
      auto const theSource = theNode.child("source");
      theModel.strRepository = theSource.attribute("repository").value();
      theModel.strRevision = theSource.attribute("revision").value();
      std::set<std::string> thePaths;
      for(auto const theArtifact : theNode.children("artifact")) {
         Artifact a {
            Required(theArtifact, "path"),
            theArtifact.attribute("url").value(),
            theArtifact.attribute("sha256").value(),
            ParseBytes(theArtifact.attribute("bytes"))
            };
         if(!SafePath(a.strPath) || !thePaths.insert(LowerAscii(a.strPath)).second)
            throw std::runtime_error { "unsafe or duplicate artifact path" };
         if(theModel.bEligible) {
            // Schema 1 currently admits immutable Hugging Face resolve URLs only.
            auto const strExpected = "https://huggingface.co/" + theModel.strRepository
               + "/resolve/" + theModel.strRevision + "/" + a.strPath;
            if(!IsHex(a.strSha256, 64) || a.strUrl != strExpected)
               throw std::runtime_error { "artifact requires pinned HTTPS URL and SHA-256" };
            }
         theModel.vecArtifacts.push_back(std::move(a));
         }
      if(theModel.bEligible && (!IsHex(theModel.strRevision, 40)
         || !SafePath(theModel.strRepository) || theModel.strRepository.find('/') == std::string::npos
         || theModel.vecArtifacts.empty()))
         throw std::runtime_error { "eligible model requires source revision and artifacts" };
      vecModels.push_back(std::move(theModel));
      }
   if(vecModels.empty()) throw std::runtime_error { "empty model catalog" };
   return vecModels;
   }

[[nodiscard]] fs::path ModelPath(fs::path const& theRoot, Model const& theModel) {
   return theRoot / theModel.strId / theModel.strRevision;
   }

/** \brief Check every declared artifact against the expected bytes.
    \details Streams SHA-256 through the existing Common implementation.
    \param theDirectory Model directory.
    \param theModel Catalog entry.
    \returns True only if all artifacts are regular files with matching integrity.
    \throw std::exception On filesystem or hashing failure.
*/
[[nodiscard]] bool Verify(fs::path const& theDirectory, Model const& theModel) {
   return std::ranges::all_of(theModel.vecArtifacts, [&](Artifact const& a) {
      auto const theFile = theDirectory / a.strPath;
      return fs::is_regular_file(fs::symlink_status(theFile))
          && (!a.uBytes || fs::file_size(theFile) == *a.uBytes)
          && Sha256File(theFile) == a.strSha256;
      });
   }

/** \brief Own a newly created staging directory until atomic publication.
    \details A pre-existing staging directory is never overwritten or removed.
*/
class StagingDirectory {
   fs::path thePath;
   bool bPublished = false;

public:
   explicit StagingDirectory(fs::path theNewPath) : thePath { std::move(theNewPath) } {
      if(!fs::create_directory(thePath))
         throw std::runtime_error { "staging directory exists; inspect before retrying" };
      }
   StagingDirectory(StagingDirectory const&) = delete;
   StagingDirectory& operator=(StagingDirectory const&) = delete;
   ~StagingDirectory() {
      if(!bPublished) {
         std::error_code theError;
         fs::remove_all(thePath, theError);
         }
      }
   [[nodiscard]] fs::path const& Path() const noexcept { return thePath; }
   void Publish(fs::path const& theDestination) {
      fs::rename(thePath, theDestination);
      bPublished = true;
      }
   };

/** \brief Install a single explicitly selected model without replacing an existing revision.
    \details Verified installations are reused. Partial downloads remain invisible to consumers.
    \param theRoot Explicit local model storage root, controlled by the operator.
    \param theModel Eligible model declaration.
    \throw std::exception On blocked acquisition, integrity failure, or I/O error.
*/
void Install(fs::path const& theRoot, fs::path const& theCacheRoot, Model const& theModel) {
   auto const theDestination = ModelPath(theRoot, theModel);
   if(fs::exists(theDestination)) {
      if(!Verify(theDestination, theModel))
         throw std::runtime_error { "installed revision is invalid; preserved for maintenance" };
      return;
      }
   fs::create_directories(theDestination.parent_path());
   StagingDirectory theStaging { theDestination.parent_path() / (theModel.strRevision + ".partial") };
   for(auto const& a : theModel.vecArtifacts) {
      auto const theCached = theCacheRoot / a.strSha256;
      fs::create_directories(theCacheRoot);
      if(!fs::exists(theCached)) {
         StagingDirectory theDownload { theCacheRoot / (a.strSha256 + ".partial") };
         auto const theFile = theDownload.Path() / "artifact";
         std::cout << "Downloading " << a.strPath << '\n';
         auto const iStatus = Download(a.strUrl, theFile);
         if(iStatus != 200 || (a.uBytes && fs::file_size(theFile) != *a.uBytes)
            || Sha256File(theFile) != a.strSha256)
            throw std::runtime_error { "download failed integrity verification" };
         fs::rename(theFile, theCached);
         }
      if(!fs::is_regular_file(fs::symlink_status(theCached))
         || (a.uBytes && fs::file_size(theCached) != *a.uBytes)
         || Sha256File(theCached) != a.strSha256)
         throw std::runtime_error { "invalid cache artifact; preserved for maintenance" };
      auto const theTarget = theStaging.Path() / a.strPath;
      fs::create_directories(theTarget.parent_path());
      fs::copy_file(theCached, theTarget);
      }
   if(!Verify(theStaging.Path(), theModel))
      throw std::runtime_error { "downloaded model failed integrity verification" };
   theStaging.Publish(theDestination);
   }
} // namespace adecc::models

int _tmain(int argc, _TCHAR* argv[]) {
   using namespace adecc::models;
   try {
      if(argc < 2) {
         std::cout << "AIModelComposer list [AIModels.xml]\n"
                      "AIModelComposer install|verify|inspect <model-id> [AIModels.xml]\n";
         return 1;
         }
      std::wstring_view const svCommand { argv[1] };
      bool const bList = svCommand == L"list";
      if(svCommand == L"inspect-file" && argc == 3) {
         std::cout << InspectGGUF(fs::path(argv[2])).dump(2) << '\n';
         return 0;
         }
      if((bList && argc > 3) || (!bList && (argc < 3 || argc > 4
         || (svCommand != L"install" && svCommand != L"verify" && svCommand != L"inspect"))))
         throw std::runtime_error { "invalid command or argument count" };
      int const iConfig = bList ? 2 : 3;
      auto const theConfig = AIConfiguration::Load(
         argc > iConfig ? fs::path { argv[iConfig] } : fs::absolute(fs::path { argv[0] }).parent_path() / L"AIModels.xml");
      if(theConfig.theCatalog.empty())
         throw std::runtime_error { "aiModelsFile is required" };
      auto const vecModels = LoadCatalog(theConfig.theCatalog);
      if(bList) {
         for(auto const& a : vecModels)
            std::cout << a.strId << " | " << a.strProject << " | "
               << (a.bEligible ? "eligible" : "blocked") << " | runtime: " << a.strRuntime
               << " | " << a.strLicense << '\n';
         return 0;
         }
      auto const theId = fs::path { argv[2] }.string();
      auto const itModel = std::ranges::find(vecModels, theId, &Model::strId);
      if(itModel == vecModels.end() || !itModel->bEligible)
         throw std::runtime_error { "unknown or blocked model" };
      auto const& theRoot = theConfig.theRoot;
      auto const& theCache = theConfig.theCache;
      if(theRoot.empty() || theCache.empty() || theRoot == theCache)
         throw std::runtime_error { "distinct aiModelsRoot and aiModelsCacheRoot are required" };
      if(svCommand == L"install") Install(theRoot, theCache, *itModel);
      if(!Verify(ModelPath(theRoot, *itModel), *itModel))
         throw std::runtime_error { "model integrity check failed" };
      if(svCommand == L"inspect") {
         nlohmann::json aReport={{"model",itModel->strId},{"revision",itModel->strRevision},
            {"integrity","PASS"},{"artifacts",nlohmann::json::array()}};
         for(auto const& a:itModel->vecArtifacts) {
            auto const aPath=ModelPath(theRoot,*itModel)/a.strPath;
            if(aPath.extension()==".gguf") {
               auto aInfo=InspectGGUF(aPath);
               aInfo["artifact"]=a.strPath;
               aInfo["sha256"]=a.strSha256;
               aReport["artifacts"].push_back(std::move(aInfo));
               }
            }
         if(aReport.at("artifacts").empty()) throw std::runtime_error("No GGUF artifact");
         std::cout << aReport.dump(2) << '\n';
         return 0;
         }
      std::cout << "Integrity: PASS | runtime: " << itModel->strRuntime << '\n';
      return 0;
      }
   catch(std::exception const& theError) {
      std::cerr << "AIModelComposer: " << theError.what() << '\n';
      return 2;
      }
   }
