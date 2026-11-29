cmake_minimum_required(VERSION 3.31)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(winrt_observatory LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
include(CTest)
adecc_package_current_root(CPPWINRT_PACKAGE cppwinrt)
adecc_package_current_root(WINMD_PACKAGE winmd)
# WinRT ABI entry points are resolved exclusively from the OS combase.dll.
# The managed cppwinrt/winmd installations are validated to preserve
# tooling provenance, never replaced by Windows Kits projections.
function(ConfigureWinRT target)
   set_target_properties(${target} PROPERTIES CXX_STANDARD 23
      CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
   target_link_libraries(${target} PRIVATE user32 gdi32 ole32 comctl32)
   adecc_test_install(${target} RUNTIME_CLOSURE
      PACKAGE_ROOTS "${CPPWINRT_PACKAGE}" "${WINMD_PACKAGE}"
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
endfunction()
add_executable(winrt-observatory WIN32 main.cpp)
target_link_options(winrt-observatory PRIVATE "-Wl,--subsystem,windows")
ConfigureWinRT(winrt-observatory)
add_executable(winrt-observatory-cli main.cpp)
target_compile_definitions(winrt-observatory-cli PRIVATE ADECC_WINRT_CLI=1)
ConfigureWinRT(winrt-observatory-cli)
if(BUILD_TESTING)
   add_test(NAME WinRTActivationABI COMMAND "$<TARGET_FILE:winrt-observatory-cli>" --verify)
   set_tests_properties(WinRTActivationABI PROPERTIES
      LABELS "native;winrt;abi;headless;showcase" TIMEOUT 30)
endif()
