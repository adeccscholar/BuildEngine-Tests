cmake_minimum_required(VERSION 3.31)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(directx_prism LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
include(CTest)

adecc_package_current_root(DIRECTXMATH_PACKAGE directxmath)
adecc_package_current_root(TBB_PACKAGE onetbb)
adecc_package_current_root(IMGUI_PACKAGE imgui)
adecc_package_current_root(SDL2_PACKAGE sdl2)
adecc_package_current_root(OPENGL_PACKAGE opengl)
adecc_package_current_root(VULKAN_LOADER_PACKAGE vulkan-loader)
adecc_package_current_root(VULKAN_HEADERS_PACKAGE vulkan-headers)
adecc_package_current_root(GOOGLE_BENCHMARK_PACKAGE google-benchmark)
# Mesa Gallium D3D12 imports DirectX-Guids.dll from its declared dependency.
adecc_package_current_root(DIRECTX_HEADERS_PACKAGE directx-headers)
adecc_package_current_root(DXIL_VALIDATOR_PACKAGE dxil-validator)
adecc_package_current_root(GLEW_PACKAGE glew)

set(directxmath_DIR "${DIRECTXMATH_PACKAGE}/share/directxmath")
find_package(directxmath CONFIG REQUIRED PATHS "${directxmath_DIR}" NO_DEFAULT_PATH)
set(OpenGL_DIR "${OPENGL_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/OpenGL")
set(GLEW_DIR "${GLEW_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/GLEW")
find_package(OpenGL CONFIG REQUIRED PATHS "${OpenGL_DIR}" NO_DEFAULT_PATH)
find_package(GLEW CONFIG REQUIRED PATHS "${GLEW_DIR}" NO_DEFAULT_PATH)
find_package(SDL2 CONFIG REQUIRED PATHS "${SDL2_PACKAGE}" NO_DEFAULT_PATH)
set(TBB_DIR "${TBB_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/TBB")
find_package(TBB 2023.2 CONFIG REQUIRED PATHS "${TBB_DIR}" NO_DEFAULT_PATH)
set(benchmark_DIR "${GOOGLE_BENCHMARK_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/benchmark")
find_package(benchmark CONFIG REQUIRED PATHS "${benchmark_DIR}" NO_DEFAULT_PATH)
if(NOT EXISTS "${OpenGL_RUNTIME_DLL}" OR NOT EXISTS "${OpenGL_GALLIUM_DLL}")
   message(FATAL_ERROR "Managed Mesa WGL runtimes required")
endif()
if(BUILDENGINE_CONFIGURATION STREQUAL "Debug")
   set(_suffix d)
else()
   set(_suffix "")
endif()
set(_imgui "${IMGUI_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libimgui${_suffix}.lib")
set(_backend "${IMGUI_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libimgui_sdl2_opengl3${_suffix}.lib")
foreach(_import IN ITEMS "${_imgui}" "${_backend}")
   if(NOT EXISTS "${_import}")
      message(FATAL_ERROR "Missing exact managed ImGui import: ${_import}")
   endif()
endforeach()

# The GUI showcase retains the Windows subsystem. The console executable
# uses the same native C++ source and linked DLL packages but blocks cmd.exe
# until completion, reporting all benchmark checks to stdout and stderr.
function(_adecc_configure_directx_prism target)
   set_target_properties(${target} PROPERTIES
      CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
      CXX_SCAN_FOR_MODULES OFF)
   target_compile_definitions(${target} PRIVATE
      SDL_MAIN_HANDLED WIN32_LEAN_AND_MEAN NOMINMAX
      ADECC_MESA_OPENGL_DLL="${OpenGL_RUNTIME_DLL}")
   target_include_directories(${target} PRIVATE
      "${VULKAN_HEADERS_PACKAGE}/include"
      "${IMGUI_PACKAGE}/include"
      "${GLEW_PACKAGE}/include"
      "${OPENGL_PACKAGE}/include"
      "${SDL2_PACKAGE}/include/SDL2")
   target_link_libraries(${target} PRIVATE
      Microsoft::DirectXMath "${_imgui}" "${_backend}"
      SDL2::SDL2 OpenGL::OpenGL GLEW::GLEW TBB::tbb)
   set(_package_roots
      "${DIRECTXMATH_PACKAGE}" "${IMGUI_PACKAGE}"
      "${SDL2_PACKAGE}" "${OPENGL_PACKAGE}" "${TBB_PACKAGE}"
      "${VULKAN_LOADER_PACKAGE}" "${VULKAN_HEADERS_PACKAGE}"
      "${DIRECTX_HEADERS_PACKAGE}" "${DXIL_VALIDATOR_PACKAGE}"
      "${GLEW_PACKAGE}")
   set(_runtime_dlls opengl32.dll libgallium_wgl.dll dxil.dll vulkan-1.dll)
   if("${target}" STREQUAL "directx-prism-cli")
      list(APPEND _package_roots "${GOOGLE_BENCHMARK_PACKAGE}")
      list(APPEND _runtime_dlls libbenchmark.dll)
   endif()
   adecc_test_install(${target} RUNTIME_CLOSURE
      PACKAGE_ROOTS ${_package_roots}
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll
      DYNAMIC_DLLS ${_runtime_dlls})
endfunction()

add_executable(directx-prism WIN32 main.cpp)
target_link_options(directx-prism PRIVATE "-Wl,--subsystem,windows")
_adecc_configure_directx_prism(directx-prism)

add_executable(directx-prism-cli main.cpp)
target_compile_definitions(directx-prism-cli PRIVATE ADECC_PRISM_CLI=1)
target_link_libraries(directx-prism-cli PRIVATE benchmark::benchmark)
_adecc_configure_directx_prism(directx-prism-cli)

# Refuse an incomplete installed benchmark runtime.
install(CODE [[
   foreach(_required IN ITEMS
      directx-prism.exe
      directx-prism-cli.exe
      vulkan-1.dll
      libbenchmark.dll
      opengl32.dll
      libgallium_wgl.dll
      dxil.dll)
      if(NOT EXISTS "${CMAKE_INSTALL_PREFIX}/${_required}")
         message(FATAL_ERROR
            "DirectX Prism installed runtime incomplete: ${CMAKE_INSTALL_PREFIX}/${_required}")
      endif()
   endforeach()
]])
if(BUILD_TESTING)
   add_test(NAME DirectXPrismMath COMMAND "$<TARGET_FILE:directx-prism-cli>" --verify)
   set_tests_properties(DirectXPrismMath PROPERTIES LABELS "native;directxmath;headless;showcase" TIMEOUT 30)
   option(DIRECTX_PRISM_ENABLE_GL_CTEST "Enable interactive-desktop OpenGL checks" OFF)
   if(DIRECTX_PRISM_ENABLE_GL_CTEST)
      add_test(NAME DirectXPrismGL COMMAND "$<TARGET_FILE:directx-prism-cli>" --verify-gl)
      set_tests_properties(DirectXPrismGL PROPERTIES LABELS "native;mesa;opengl;gpu;showcase" TIMEOUT 60)
   endif()
   option(DIRECTX_PRISM_ENABLE_VULKAN_CTEST "Enable native Vulkan ICD inventory on GPU desktop hosts" OFF)
   if(DIRECTX_PRISM_ENABLE_VULKAN_CTEST)
      add_test(NAME DirectXPrismVulkanDevices COMMAND "$<TARGET_FILE:directx-prism-cli>" --probe-vulkan)
      set_tests_properties(DirectXPrismVulkanDevices PROPERTIES LABELS "native;vulkan;icd;gpu;showcase" TIMEOUT 30)
   endif()
endif()
