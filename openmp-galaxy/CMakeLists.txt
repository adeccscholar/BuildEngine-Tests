cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_SOURCE_DIR}/../bootstrap/PrepareToolchain.cmake")
project(BuildEngineOpenMpGalaxy LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/BuildEngineTests.cmake")
include(CTest)
adecc_package_current_root(OPENMP_PACKAGE llvm-openmp)
adecc_package_current_root(TBB_PACKAGE onetbb)
adecc_package_current_root(IMGUI_PACKAGE imgui)
adecc_package_current_root(SDL2_PACKAGE sdl2)
adecc_package_current_root(GLEW_PACKAGE glew)
adecc_package_current_root(OPENGL_PACKAGE opengl)
adecc_package_current_root(VULKAN_LOADER_PACKAGE vulkan-loader)
adecc_package_current_root(DIRECTX_HEADERS_PACKAGE directx-headers)
adecc_package_current_root(DXIL_VALIDATOR_PACKAGE dxil-validator)
set(_omp_lib "${OPENMP_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libomp.lib")
foreach(_file IN ITEMS "${OPENMP_PACKAGE}/include/omp.h" "${_omp_lib}")
   if(NOT EXISTS "${_file}")
      message(FATAL_ERROR "Required native OpenMP artifact missing: ${_file}")
   endif()
endforeach()
add_library(BuildEngineGalaxyOpenMP SHARED IMPORTED)
set_target_properties(BuildEngineGalaxyOpenMP PROPERTIES
   IMPORTED_IMPLIB "${_omp_lib}"
   INTERFACE_INCLUDE_DIRECTORIES "${OPENMP_PACKAGE}/include")
add_library(galaxy_core OBJECT Galaxy.cpp)
set_property(TARGET galaxy_core PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(galaxy_core PUBLIC cxx_std_23)
target_compile_options(galaxy_core PRIVATE -fopenmp)
target_link_libraries(galaxy_core PUBLIC BuildEngineGalaxyOpenMP)
add_executable(galaxy_benchmark benchmark.cpp)
set_property(TARGET galaxy_benchmark PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_link_libraries(galaxy_benchmark PRIVATE galaxy_core)
list(PREPEND CMAKE_PREFIX_PATH "${SDL2_PACKAGE}" "${GLEW_PACKAGE}")
find_package(SDL2 CONFIG REQUIRED)
find_package(GLEW CONFIG REQUIRED)
set(OpenGL_DIR "${OPENGL_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/OpenGL")
find_package(OpenGL CONFIG REQUIRED PATHS "${OpenGL_DIR}" NO_DEFAULT_PATH)
set(TBB_DIR "${TBB_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/TBB")
find_package(TBB 2023.2 CONFIG REQUIRED PATHS "${TBB_DIR}" NO_DEFAULT_PATH)
if(BUILDENGINE_CONFIGURATION STREQUAL "Debug")
   set(_imgui_suffix d)
else()
   set(_imgui_suffix "")
endif()
set(_imgui_lib "${IMGUI_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libimgui${_imgui_suffix}.lib")
set(_imgui_backend "${IMGUI_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libimgui_sdl2_opengl3${_imgui_suffix}.lib")
foreach(_file IN ITEMS "${_imgui_lib}" "${_imgui_backend}")
   if(NOT EXISTS "${_file}")
      message(FATAL_ERROR "Missing managed Dear ImGui DLL import: ${_file}")
   endif()
endforeach()
# Validate the real asynchronous oneTBB snapshot producer without a desktop.
add_executable(galaxy_async_test async_test.cpp)
set_property(TARGET galaxy_async_test PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(galaxy_async_test PRIVATE cxx_std_23)
target_link_libraries(galaxy_async_test PRIVATE galaxy_core TBB::tbb)
# Keep each executable in its own exact PE runtime closure.
adecc_package_dependency_roots(_omp_dependencies llvm-openmp)
adecc_package_dependency_roots(_tbb_dependencies onetbb)
set(_benchmark_roots "${OPENMP_PACKAGE}" ${_omp_dependencies})
set(_async_roots ${_benchmark_roots} "${TBB_PACKAGE}" ${_tbb_dependencies})
list(REMOVE_DUPLICATES _benchmark_roots)
list(REMOVE_DUPLICATES _async_roots)
adecc_test_install(galaxy_async_test RUNTIME_CLOSURE
   PACKAGE_ROOTS ${_async_roots}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
add_executable(galaxy_viewer WIN32 viewer.cpp)
set_property(TARGET galaxy_viewer PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(galaxy_viewer PRIVATE cxx_std_23)
target_compile_definitions(galaxy_viewer PRIVATE SDL_MAIN_HANDLED WIN32_LEAN_AND_MEAN NOMINMAX ADECC_MESA_OPENGL_DLL="${OpenGL_RUNTIME_DLL}")
target_include_directories(galaxy_viewer PRIVATE
   "${IMGUI_PACKAGE}/include" "${SDL2_PACKAGE}/include/SDL2"
   "${GLEW_PACKAGE}/include" "${OPENGL_PACKAGE}/include")
target_link_libraries(galaxy_viewer PRIVATE galaxy_core SDL2::SDL2 GLEW::GLEW OpenGL::OpenGL TBB::tbb "${_imgui_lib}" "${_imgui_backend}")
target_link_options(galaxy_viewer PRIVATE "-Wl,--subsystem,windows")
adecc_test_install(galaxy_benchmark RUNTIME_CLOSURE
   PACKAGE_ROOTS ${_benchmark_roots}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
set(_viewer_roots ${_async_roots} "${IMGUI_PACKAGE}" "${SDL2_PACKAGE}"
   "${GLEW_PACKAGE}" "${OPENGL_PACKAGE}" "${VULKAN_LOADER_PACKAGE}"
   "${DIRECTX_HEADERS_PACKAGE}" "${DXIL_VALIDATOR_PACKAGE}")
foreach(_id IN ITEMS imgui sdl2 glew opengl vulkan-loader directx-headers dxil-validator)
   adecc_package_dependency_roots(_dependencies "${_id}")
   list(APPEND _viewer_roots ${_dependencies})
endforeach()
list(REMOVE_DUPLICATES _viewer_roots)
adecc_test_install(galaxy_viewer RUNTIME_CLOSURE
   PACKAGE_ROOTS ${_viewer_roots}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll
   DYNAMIC_DLLS opengl32.dll libgallium_wgl.dll dxil.dll vulkan-1.dll)
if(BUILD_TESTING)
   add_test(NAME GalaxyDeterministicOpenMP
      COMMAND galaxy_benchmark 2048 12 4)
   add_test(NAME GalaxySpiralSixArmsOpenMP
      COMMAND galaxy_benchmark 2048 12 4 6 1.35 0.32 0.45 0.09)
   add_test(NAME GalaxyBulgeOpenMP
      COMMAND galaxy_benchmark 2048 12 4 5 1.12 0.62 1.40 0.36)
   add_test(NAME GalaxyAsyncSnapshotOpenMP
      COMMAND galaxy_async_test)
   set_tests_properties(GalaxyDeterministicOpenMP
      GalaxySpiralSixArmsOpenMP GalaxyBulgeOpenMP
      GalaxyAsyncSnapshotOpenMP PROPERTIES
      LABELS "native;openmp;galaxy;reproducible" TIMEOUT 120)
endif()
