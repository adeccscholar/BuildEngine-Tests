#pragma once
#include <pugixml.hpp>
#include <filesystem>
#include <stdexcept>
#include <string>
namespace adecc::models {
namespace fs = std::filesystem;
struct AIConfiguration {
   fs::path theRoot, theCache, theCatalog;
   static AIConfiguration Load(fs::path const& theFile) {
      pugi::xml_document theDoc;
      auto const aResult = theDoc.load_file(theFile.c_str());
      if(!aResult) throw std::runtime_error(theFile.string() + ": " + aResult.description());
      auto const aNode = theDoc.child("AIModels");
      auto Resolve = [&](char const* szName) {
         auto const a = aNode.attribute(szName);
         if(!a || !*a.value()) throw std::runtime_error(std::string("Missing attribute: ") + szName);
         fs::path thePath(pugi::as_wide(a.value()));
         return (thePath.is_absolute() ? thePath : fs::absolute(theFile).parent_path() / thePath).lexically_normal();
         };
      AIConfiguration a { Resolve("aiModelsRoot"), Resolve("aiModelsCacheRoot"), Resolve("aiModelsFile") };
      if(a.theRoot == a.theCache) throw std::runtime_error("Model and cache roots must differ");
      return a;
      }
   };
}
