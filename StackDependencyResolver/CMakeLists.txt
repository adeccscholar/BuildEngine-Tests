cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_SOURCE_DIR}/../bootstrap/PrepareToolchain.cmake")
project(BuildEngineStackDependencyResolverTests LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/BuildEngineTests.cmake")

adecc_package_root(_pugixml_root pugixml 1.16)
if(NOT EXISTS "${BUILDENGINE_ROOT}/BuildEngine-Common/src/StackDependencyResolver.h")
   message(FATAL_ERROR "Shared StackDependencyResolver header unavailable")
endif()

add_executable(stack_dependency_resolver_test ResolverTest.cpp)
target_compile_features(stack_dependency_resolver_test PRIVATE cxx_std_23)
set_target_properties(stack_dependency_resolver_test PROPERTIES
   CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
   CXX_SCAN_FOR_MODULES OFF)
target_compile_definitions(stack_dependency_resolver_test PRIVATE
   CHRONO_WORK_AROUND CHRONO_MISSED_ZONEDB)
target_include_directories(stack_dependency_resolver_test PRIVATE
   "${BUILDENGINE_ROOT}/BuildEngine-Common/src"
   "${_pugixml_root}/include")
adecc_test_install(stack_dependency_resolver_test RUNTIME_CLOSURE
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
enable_testing()
add_test(NAME StackDependencyResolverAcceptance
   COMMAND "$<TARGET_FILE:stack_dependency_resolver_test>")
set_tests_properties(StackDependencyResolverAcceptance PROPERTIES
   LABELS "stackbuilder;dependency;version-conflict;provenance")
