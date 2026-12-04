/**
\file ResolverTest.cpp
\brief BCC64X regression tests for exact-version StackBuilder dependency closure.
\details Tests same-version add-on merging, explicit precedence, parent provenance
   and hard errors on direct/transitive or transitive/transitive conflicts.
*/

#include "StackDependencyResolver.h"

#include <cstdio>
#include <functional>
#include <map>
#include <print>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using adecc::buildengine::common::LibraryCatalogEntry;
using adecc::buildengine::common::LibraryCatalogDependency;
using adecc::buildengine::common::ResolveStackDependencies;
using adecc::buildengine::common::StackDependencyResolution;
using adecc::buildengine::common::StackRequiredBy;
using adecc::buildengine::common::stack_coordinate_ty;

namespace {

using catalog_ty=std::map<stack_coordinate_ty,LibraryCatalogEntry>;

void Require(bool const bCondition,std::string const& strMessage) {
   if(!bCondition) throw std::runtime_error{strMessage};
}

void Add(catalog_ty& mpCatalog,std::string const& strName,
   std::string const& strVersion,
   std::vector<stack_coordinate_ty> const& vecDependencies={}) {
   LibraryCatalogEntry theEntry;
   theEntry.strLibrary=strName;
   theEntry.strName=strName;
   theEntry.strVersion=strVersion;
   for(stack_coordinate_ty const& theDependency:vecDependencies)
      theEntry.vecDependencies.push_back(
         LibraryCatalogDependency{theDependency.first,theDependency.second});
   mpCatalog.emplace(stack_coordinate_ty{strName,strVersion},
      std::move(theEntry));
}

void ExpectVersionConflict(std::function<void()> const& fnRun,
   std::string const& strCase) {
   try {
      fnRun();
   }
   catch(std::runtime_error const& theError) {
      Require(std::string{theError.what()}.find("VERSION CONFLICT")!=
         std::string::npos,"Wrong failure for "+strCase+": "+theError.what());
      return;
   }
   throw std::runtime_error{"Expected version conflict for "+strCase};
}

void VerifySharedTransitiveVersion() {
   catalog_ty mpCatalog;
   Add(mpCatalog,"alpha","1",{{"shared","2"}});
   Add(mpCatalog,"beta","1",{{"shared","2"}});
   Add(mpCatalog,"shared","2");
   StackDependencyResolution const theResult=ResolveStackDependencies(
      {{"alpha","1"},{"beta","1"}},mpCatalog);
   Require(theResult.vecPackages.size()==3U,"Duplicate shared add-on");
   Require(!theResult.setExplicit.contains({"shared","2"}),
      "Transitive add-on incorrectly marked explicit");
   Require(StackRequiredBy(theResult,{"shared","2"})==
      "alpha@1, beta@1","Required-by parents were not merged");
}

void VerifyExplicitPriority() {
   catalog_ty mpCatalog;
   Add(mpCatalog,"alpha","1",{{"shared","2"}});
   Add(mpCatalog,"shared","2");
   StackDependencyResolution const theResult=ResolveStackDependencies(
      {{"alpha","1"},{"shared","2"}},mpCatalog);
   Require(theResult.vecPackages.size()==2U,
      "Explicit dependency was duplicated as an add-on");
   Require(theResult.setExplicit.contains({"shared","2"}),
      "Already selected library lost explicit identity");
   Require(StackRequiredBy(theResult,{"shared","2"})=="alpha@1",
      "Provenance was not tracked for the explicit library");
}

void VerifyConflictingExplicitAndTransitive() {
   catalog_ty mpCatalog;
   Add(mpCatalog,"alpha","1",{{"shared","2"}});
   Add(mpCatalog,"shared","2");
   Add(mpCatalog,"shared","3");
   ExpectVersionConflict([&]{
      (void)ResolveStackDependencies(
         {{"alpha","1"},{"shared","3"}},mpCatalog);
   },"explicit versus transitive");
}

void VerifyTwoConflictingTransitives() {
   catalog_ty mpCatalog;
   Add(mpCatalog,"alpha","1",{{"shared","2"}});
   Add(mpCatalog,"beta","1",{{"shared","3"}});
   Add(mpCatalog,"shared","2");
   Add(mpCatalog,"shared","3");
   ExpectVersionConflict([&]{
      (void)ResolveStackDependencies(
         {{"alpha","1"},{"beta","1"}},mpCatalog);
   },"two transitive versions");
}

void VerifyNestedOrigins() {
   catalog_ty mpCatalog;
   Add(mpCatalog,"alpha","1",{{"bridge","1"}});
   Add(mpCatalog,"bridge","1",{{"shared","2"}});
   Add(mpCatalog,"beta","1",{{"shared","2"}});
   Add(mpCatalog,"shared","2");
   StackDependencyResolution const theResult=ResolveStackDependencies(
      {{"alpha","1"},{"beta","1"}},mpCatalog);
   Require(theResult.vecPackages.size()==4U,"Nested add-on duplicated");
   Require(StackRequiredBy(theResult,{"shared","2"})==
      "beta@1, bridge@1","Incorrect immediate parent origins");
}

} // namespace

int main() {
   try {
      VerifySharedTransitiveVersion();
      VerifyExplicitPriority();
      VerifyConflictingExplicitAndTransitive();
      VerifyTwoConflictingTransitives();
      VerifyNestedOrigins();
      std::println("StackDependencyResolver: 5 tests PASS");
      return 0;
   }
   catch(std::exception const& theError) {
      std::println(stderr,"StackDependencyResolver: FAIL {}",theError.what());
      return 1;
   }
}
