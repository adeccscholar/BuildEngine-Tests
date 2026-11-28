cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_SOURCE_DIR}/../bootstrap/PrepareToolchain.cmake")
project(GeoSpatialSkia LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/BuildEngineTests.cmake")
adecc_package_current_root(SKIA_PACKAGE skia)
adecc_package_current_root(TBB_PACKAGE onetbb)
adecc_package_current_root(OPENMP_PACKAGE llvm-openmp)
adecc_package_current_root(FASTFLOAT_PACKAGE fast_float)
adecc_package_current_root(SDL2_PACKAGE sdl2)
adecc_package_current_root(IMGUI_PACKAGE imgui)
adecc_package_current_root(GLEW_PACKAGE glew)
adecc_package_current_root(OPENGL_PACKAGE opengl)
adecc_package_current_root(VULKAN_LOADER_PACKAGE vulkan-loader)
adecc_package_current_root(DIRECTX_HEADERS_PACKAGE directx-headers)
adecc_package_current_root(DXIL_VALIDATOR_PACKAGE dxil-validator)
list(PREPEND CMAKE_PREFIX_PATH "${SKIA_PACKAGE}")
find_package(Skia CONFIG REQUIRED)
list(PREPEND CMAKE_PREFIX_PATH "${SDL2_PACKAGE}" "${GLEW_PACKAGE}")
find_package(SDL2 CONFIG REQUIRED)
find_package(GLEW CONFIG REQUIRED)
set(OpenGL_DIR "${OPENGL_PACKAGE}/lib/win64/${BUILDENGINE_CONFIGURATION}/cmake/OpenGL")
find_package(OpenGL CONFIG REQUIRED PATHS "${OpenGL_DIR}" NO_DEFAULT_PATH)
if(BUILDENGINE_CONFIGURATION STREQUAL "Debug")
   set(_imgui_suffix d)
else()
   set(_imgui_suffix "")
endif()
set(_imgui_core "${IMGUI_PACKAGE}/lib/win64/${BUILDENGINE_CONFIGURATION}/libimgui${_imgui_suffix}.lib")
set(_imgui_backend "${IMGUI_PACKAGE}/lib/win64/${BUILDENGINE_CONFIGURATION}/libimgui_sdl2_opengl3${_imgui_suffix}.lib")
foreach(_imgui_lib IN ITEMS "${_imgui_core}" "${_imgui_backend}")
   if(NOT EXISTS "${_imgui_lib}")
      message(FATAL_ERROR "Required managed ImGui DLL import missing: ${_imgui_lib}")
   endif()
endforeach()
# CMake may retain TBB_DIR from an older project configuration.
# Bind the imported target to the sole active BuildEngine package instead.
set(TBB_DIR "${TBB_PACKAGE}/lib/win64/${BUILDENGINE_CONFIGURATION}/cmake/TBB")
find_package(TBB 2023.2 CONFIG REQUIRED COMPONENTS tbb
   PATHS "${TBB_DIR}" NO_DEFAULT_PATH)
set(_omp "${OPENMP_PACKAGE}/lib/win64/${BUILDENGINE_CONFIGURATION}/libomp.lib")
if(NOT EXISTS "${_omp}" OR NOT EXISTS "${OPENMP_PACKAGE}/include/omp.h")
   message(FATAL_ERROR "Missing installed LLVM OpenMP shared runtime")
endif()
add_library(geo_openmp SHARED IMPORTED)
set_target_properties(geo_openmp PROPERTIES
   IMPORTED_IMPLIB "${_omp}" INTERFACE_INCLUDE_DIRECTORIES "${OPENMP_PACKAGE}/include")
add_library(geospatial_core OBJECT GeoData.cpp)
set_property(TARGET geospatial_core PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(geospatial_core PUBLIC cxx_std_23)
target_compile_options(geospatial_core PRIVATE -fopenmp)
target_include_directories(geospatial_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${FASTFLOAT_PACKAGE}/include")
target_link_libraries(geospatial_core PUBLIC TBB::tbb geo_openmp)
target_compile_definitions(geospatial_core PRIVATE __TBB_NO_IMPLICIT_LINKAGE=1)
add_executable(geospatial_benchmark benchmark.cpp)
set_property(TARGET geospatial_benchmark PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_link_libraries(geospatial_benchmark PRIVATE geospatial_core)
# Native headless regression for deterministic asynchronous density smoothing.
include(CTest)
add_executable(geospatial_async_test geo_async_test.cpp)
set_property(TARGET geospatial_async_test PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(geospatial_async_test PRIVATE cxx_std_23)
target_link_libraries(geospatial_async_test PRIVATE geospatial_core TBB::tbb)
if(BUILD_TESTING)
   add_test(NAME GeoSpatialAsyncDensity
      COMMAND "$<TARGET_FILE:geospatial_async_test>")
   set_tests_properties(GeoSpatialAsyncDensity PROPERTIES
      LABELS "native;geospatial;onetbb;openmp;headless" TIMEOUT 180)
endif()
add_executable(geospatial_viewer WIN32 viewer.cpp)
set_property(TARGET geospatial_viewer PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(geospatial_viewer PRIVATE cxx_std_23)
target_compile_definitions(geospatial_viewer PRIVATE
   UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(geospatial_viewer PRIVATE geospatial_core Skia::skia
   user32 gdi32 comdlg32 shell32)
target_link_options(geospatial_viewer PRIVATE "-Wl,--subsystem,windows")
add_executable(geospatial_terrain WIN32 terrain_viewer.cpp)
set_property(TARGET geospatial_terrain PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(geospatial_terrain PRIVATE cxx_std_23)
target_compile_definitions(geospatial_terrain PRIVATE SDL_MAIN_HANDLED WIN32_LEAN_AND_MEAN NOMINMAX ADECC_MESA_OPENGL_DLL="${OpenGL_RUNTIME_DLL}")
target_include_directories(geospatial_terrain PRIVATE
   "${IMGUI_PACKAGE}/include" "${SDL2_PACKAGE}/include/SDL2"
   "${OPENGL_PACKAGE}/include" "${GLEW_PACKAGE}/include")
target_link_libraries(geospatial_terrain PRIVATE geospatial_core SDL2::SDL2 GLEW::GLEW OpenGL::OpenGL TBB::tbb "${_imgui_core}" "${_imgui_backend}" shell32 user32 comdlg32 ole32)
target_link_options(geospatial_terrain PRIVATE "-Wl,--subsystem,windows")
# Every executable has an isolated PE-import closure and its own runtime
# output directory. In particular, numerical tools must not import Skia's
# zlib and graphics package runtime DLLs merely because they share a project.
# The file conflict diagnostics in StageRuntimeClosure.cmake stay enabled.
set(_skia_dependency_roots)
foreach(_id IN ITEMS zlib bzip2 brotli libjpeg-turbo libpng harfbuzz freetype)
   adecc_package_current_root(_root "${_id}")
   list(APPEND _skia_dependency_roots "${_root}")
endforeach()

# Benchmark: CPU parsing, TBB and LLVM OpenMP only.
adecc_test_install(geospatial_benchmark RUNTIME_CLOSURE
   PACKAGE_ROOTS "${TBB_PACKAGE}" "${OPENMP_PACKAGE}"
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)

# Headless worker regression: exactly the same numerical package roots.
adecc_test_install(geospatial_async_test RUNTIME_CLOSURE
   PACKAGE_ROOTS "${TBB_PACKAGE}" "${OPENMP_PACKAGE}"
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)

# The original native Skia viewer requires its own explicit imaging stack.
adecc_test_install(geospatial_viewer RUNTIME_CLOSURE
   PACKAGE_ROOTS "${SKIA_PACKAGE}" ${_skia_dependency_roots}
      "${TBB_PACKAGE}" "${OPENMP_PACKAGE}"
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)

# The 3D application is an SDL2/ImGui/Mesa consumer and has no Skia imports.
adecc_test_install(geospatial_terrain RUNTIME_CLOSURE
   PACKAGE_ROOTS "${TBB_PACKAGE}" "${OPENMP_PACKAGE}"
      "${IMGUI_PACKAGE}" "${SDL2_PACKAGE}" "${GLEW_PACKAGE}"
      "${OPENGL_PACKAGE}" "${VULKAN_LOADER_PACKAGE}"
      "${DIRECTX_HEADERS_PACKAGE}" "${DXIL_VALIDATOR_PACKAGE}"
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll
   DYNAMIC_DLLS opengl32.dll libgallium_wgl.dll dxil.dll vulkan-1.dll)
