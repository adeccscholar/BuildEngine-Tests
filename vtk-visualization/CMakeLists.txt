# SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
# SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_SOURCE_DIR}/../bootstrap/PrepareToolchain.cmake")
project(BuildEngineVTKVisualization VERSION 1.0 LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/BuildEngineTests.cmake")
include(CTest)

foreach(_id IN ITEMS vtk onetbb llvm-openmp opengl)
   string(REPLACE "-" "_" _key "${_id}")
   string(TOUPPER "${_key}" _key)
   adecc_package_current_root("${_key}_PACKAGE" "${_id}")
endforeach()
option(VTK_ENABLE_MANAGED_MESA
   "Stage the active BuildEngine Mesa/D3D12/Zink runtime with VTK (desktop acceptance)" ON)
if(VTK_ENABLE_MANAGED_MESA)
   adecc_package_current_root(DIRECTX_HEADERS_PACKAGE directx-headers)
   adecc_package_current_root(DXIL_VALIDATOR_PACKAGE dxil-validator)
   adecc_package_current_root(VULKAN_LOADER_PACKAGE vulkan-loader)
endif()
adecc_package_dependency_roots(VTK_DEPENDENCY_ROOTS vtk)
set(VTK_DIR "${VTK_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/vtk-9.7")
set(JsonCpp_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/jsoncpp/1.9.6/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/jsoncpp")
set(Verdict_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/verdict/1.4.5/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/verdict")
set(scn_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/scn/4.0.1/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/scn")
set(kissfft_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/kissfft/131.1.0/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/kissfft")
set(fmt_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/fmt/12.1.0/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/fmt")
set(pegtl_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/pegtl/2.8.3/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/pegtl")
set(loguru_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/loguru/2.2.0/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/loguru")
set(FastFloat_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/fast_float/8.3.3/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/FastFloat")
set(TBB_DIR "${ONETBB_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/TBB")
set(OPENGL_gl_LIBRARY "${OPENGL_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/opengl32.lib")
if(VTK_ENABLE_MANAGED_MESA)
   # Same exact BuildEngine Mesa OpenGL CMake package as directx-prism.
   # Do not silently use the Windows SDK, an unrelated ICD or a stale DLL.
   set(OpenGL_DIR "${OPENGL_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/OpenGL")
   find_package(OpenGL CONFIG REQUIRED PATHS "${OpenGL_DIR}" NO_DEFAULT_PATH)
   foreach(_mesa_artifact IN ITEMS "${OpenGL_RUNTIME_DLL}" "${OpenGL_GALLIUM_DLL}")
      if(NOT EXISTS "${_mesa_artifact}")
         message(FATAL_ERROR
            "Managed Mesa WGL runtime artifact missing: ${_mesa_artifact}")
      endif()
   endforeach()
   if(NOT TARGET OpenGL::OpenGL)
      message(FATAL_ERROR "BuildEngine managed OpenGL target missing: OpenGL::OpenGL")
   endif()
endif()
set(OPENGL_INCLUDE_DIR "${OPENGL_PACKAGE}/include")
set(OpenGL_GL_PREFERENCE LEGACY)
set(OpenMP_CXX_FLAGS "-fopenmp")
set(OpenMP_CXX_LIB_NAMES omp)
set(OpenMP_omp_LIBRARY "${LLVM_OPENMP_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libomp.lib")
foreach(_required IN ITEMS
   "${OPENGL_gl_LIBRARY}" "${OpenMP_omp_LIBRARY}"
   "${TBB_DIR}/TBBConfig.cmake" "${VTK_DIR}/vtk-config.cmake")
   if(NOT EXISTS "${_required}")
      message(FATAL_ERROR "Missing managed BuildEngine dependency: ${_required}")
   endif()
endforeach()
list(PREPEND CMAKE_PREFIX_PATH "${VTK_PACKAGE}" ${VTK_DEPENDENCY_ROOTS})
foreach(_dependency_dir IN ITEMS
   "${JsonCpp_DIR}" "${Verdict_DIR}" "${scn_DIR}" "${kissfft_DIR}"
   "${fmt_DIR}" "${pegtl_DIR}" "${loguru_DIR}" "${FastFloat_DIR}")
   if(NOT IS_DIRECTORY "${_dependency_dir}")
      message(FATAL_ERROR "Missing version-pinned external VTK package config: ${_dependency_dir}")
   endif()
endforeach()
find_package(TBB CONFIG REQUIRED COMPONENTS tbb PATHS "${TBB_DIR}" NO_DEFAULT_PATH)
find_package(OpenMP REQUIRED COMPONENTS CXX)
# Resolve the exact VTK producer dependency versions, never the published SDK.
set(_vtk_variant "lib/Win64x/${BUILDENGINE_CONFIGURATION}")
if(BUILDENGINE_CONFIGURATION STREQUAL "Debug")
   set(_vtk_postfix d)
else()
   set(_vtk_postfix "")
endif()
set(_vtk_find_modules "${BUILDENGINE_ROOT}/admin/cmake/consumer/modules")
if(NOT EXISTS "${_vtk_find_modules}/Findnlohmann_json.cmake")
   message(FATAL_ERROR "Missing BuildEngine nlohmann-json adapter")
endif()
list(PREPEND CMAKE_MODULE_PATH "${_vtk_find_modules}")
set(nlohmann_json_INCLUDE_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/nlohmann-json/3.12.0/include" CACHE PATH "Managed JSON headers" FORCE)
find_package(nlohmann_json MODULE REQUIRED)
set(token_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/token/24.09.0/${_vtk_variant}/cmake/token" CACHE PATH "Managed token" FORCE)
set(lz4_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/lz4/1.11.0/${_vtk_variant}/cmake/lz4" CACHE PATH "Managed LZ4" FORCE)
set(liblzma_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/xz/5.8.4/${_vtk_variant}/cmake/liblzma" CACHE PATH "Managed LZMA" FORCE)
set(pugixml_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/pugixml/1.16/${_vtk_variant}/cmake/pugixml" CACHE PATH "Managed PugiXML" FORCE)
set(ZLIB_DIR "${BUILDENGINE_INSTALL_ROOT}/packages/zlib/1.4/${_vtk_variant}/cmake/zlib" CACHE PATH "Managed zlib" FORCE)
foreach(_spec IN ITEMS "token|${token_DIR}" "lz4|${lz4_DIR}" "liblzma|${liblzma_DIR}" "pugixml|${pugixml_DIR}" "ZLIB|${ZLIB_DIR}")
   string(REPLACE "|" ";" _parts "${_spec}")
   list(GET _parts 0 _package)
   list(GET _parts 1 _dir)
   if(NOT IS_DIRECTORY "${_dir}")
      message(FATAL_ERROR "Missing managed ${_package} config: ${_dir}")
   endif()
   if(_package STREQUAL "ZLIB")
      find_package(ZLIB CONFIG REQUIRED COMPONENTS shared PATHS "${_dir}" NO_DEFAULT_PATH)
   else()
      find_package(${_package} CONFIG REQUIRED PATHS "${_dir}" NO_DEFAULT_PATH)
   endif()
endforeach()
set(_ft "${BUILDENGINE_INSTALL_ROOT}/packages/freetype/2.15.0")
set(_jpeg "${BUILDENGINE_INSTALL_ROOT}/packages/libjpeg-turbo/3.2.1")
set(_png "${BUILDENGINE_INSTALL_ROOT}/packages/libpng/1.6.59")
set(_tiff "${BUILDENGINE_INSTALL_ROOT}/packages/libtiff/4.7.2")
set(FREETYPE_INCLUDE_DIR_freetype2 "${_ft}/include/freetype2" CACHE PATH "" FORCE)
set(FREETYPE_INCLUDE_DIR_ft2build "${_ft}/include/freetype2" CACHE PATH "" FORCE)
set(JPEG_INCLUDE_DIR "${_jpeg}/include" CACHE PATH "" FORCE)
set(PNG_PNG_INCLUDE_DIR "${_png}/include" CACHE PATH "" FORCE)
set(TIFF_INCLUDE_DIR "${_tiff}/include" CACHE PATH "" FORCE)
set(TIFF_DIR "${_tiff}/${_vtk_variant}/cmake/tiff" CACHE PATH "" FORCE)
foreach(_spec IN ITEMS "FREETYPE|${_ft}|libfreetype" "JPEG|${_jpeg}|libjpeg" "PNG|${_png}|libpng16" "TIFF|${_tiff}|libtiff")
   string(REPLACE "|" ";" _parts "${_spec}")
   list(GET _parts 0 _package)
   list(GET _parts 1 _root)
   list(GET _parts 2 _stem)
   set(_import "${_root}/${_vtk_variant}/${_stem}${_vtk_postfix}.lib")
   if(NOT EXISTS "${_import}")
      message(FATAL_ERROR "Missing managed ${_package} import: ${_import}")
   endif()
   set(${_package}_LIBRARY "${_import}" CACHE FILEPATH "" FORCE)
   set(${_package}_LIBRARY_RELEASE "${_import}" CACHE FILEPATH "" FORCE)
   set(${_package}_LIBRARY_DEBUG "${_import}" CACHE FILEPATH "" FORCE)
endforeach()
# VTK ships its own FindFreetype, which loads the complete upstream export.
# Load that export first; the stock FindFreetype would create only one target.
set(freetype_DIR "${_ft}/${_vtk_variant}/cmake/freetype" CACHE PATH "Managed FreeType" FORCE)
find_package(freetype CONFIG REQUIRED PATHS "${freetype_DIR}" NO_DEFAULT_PATH)
if(NOT TARGET freetype OR NOT TARGET Freetype::Freetype)
   message(FATAL_ERROR "Incomplete managed FreeType export: ${freetype_DIR}")
endif()
# Let VTK resolve its own image-library modules using the pinned hints above.
find_package(VTK 9.7.2 EXACT CONFIG REQUIRED COMPONENTS
   CommonCore CommonDataModel FiltersCore FiltersSources FiltersGeneral
   FiltersFlowPaths FiltersModeling
   IOImage ImagingCore RenderingCore RenderingOpenGL2 RenderingFreeType
   RenderingVolume RenderingVolumeOpenGL2 RenderingAnnotation InteractionStyle
   InteractionWidgets RenderingContext2D)
add_executable(vtk-visualization main.cpp VTKScenes.h VTKTheater.h VTKGraphicsSelection.h)
set_target_properties(vtk-visualization PROPERTIES
   CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
   CXX_SCAN_FOR_MODULES OFF)
target_compile_definitions(vtk-visualization PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
if(VTK_ENABLE_MANAGED_MESA)
   target_compile_definitions(vtk-visualization PRIVATE VTK_MANAGED_MESA_RUNTIME=1)
endif()
target_link_libraries(vtk-visualization PRIVATE
   VTK::CommonCore VTK::CommonDataModel VTK::FiltersCore VTK::FiltersSources
   VTK::FiltersGeneral VTK::FiltersFlowPaths VTK::FiltersModeling
   VTK::IOImage VTK::ImagingCore VTK::RenderingCore VTK::RenderingOpenGL2
   VTK::RenderingFreeType VTK::RenderingVolume
   VTK::RenderingVolumeOpenGL2 VTK::RenderingAnnotation VTK::InteractionStyle
   VTK::InteractionWidgets VTK::RenderingContext2D TBB::tbb OpenMP::OpenMP_CXX)
if(VTK_ENABLE_MANAGED_MESA)
   target_link_libraries(vtk-visualization PRIVATE OpenGL::OpenGL)
endif()
vtk_module_autoinit(TARGETS vtk-visualization MODULES
   VTK::RenderingCore VTK::RenderingOpenGL2 VTK::RenderingFreeType
   VTK::RenderingVolume VTK::RenderingVolumeOpenGL2 VTK::InteractionStyle
   VTK::InteractionWidgets VTK::RenderingContext2D)
# This VTK build already links against the managed Mesa OpenGL import library.
# The alternative install tests whether VTK's WGL renderer can use the exact
# managed Mesa/DXIL/Vulkan import closure. The validated system path remains
# the default until this opt-in desktop acceptance passes.
set(_vtk_retired_bundles
   libvtkjsoncpp-9.7.dll libvtkverdict-9.7.dll libvtkscn-9.7.dll
   libvtkkissfft-9.7.dll libvtkfmt-9.7.dll libvtkloguru-9.7.dll
   libvtkfreetype-9.7.dll libvtkjpeg-9.7.dll libvtklz4-9.7.dll
   libvtklzma-9.7.dll libvtkpng-9.7.dll libvtkpugixml-9.7.dll
   libvtkzlib-9.7.dll libvtktiff-9.7.dll libvtktoken-9.7.dll)
if(VTK_ENABLE_MANAGED_MESA)
   adecc_test_install(vtk-visualization RUNTIME_CLOSURE
      PACKAGE_ROOTS "${VTK_PACKAGE}" ${VTK_DEPENDENCY_ROOTS}
         "${DIRECTX_HEADERS_PACKAGE}" "${DXIL_VALIDATOR_PACKAGE}"
         "${VULKAN_LOADER_PACKAGE}"
      FORBIDDEN_DLLS ${_vtk_retired_bundles}
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll
      DYNAMIC_DLLS opengl32.dll libgallium_wgl.dll dxil.dll vulkan-1.dll)
else()
   # The system-OpenGL path links against the managed BuildEngine OpenGL
   # import library but deliberately loads Windows' own System32 opengl32.dll.
   # Stage ONLY the recursively resolved PE imports of this executable.
   # The former package-wide POST_BUILD copy conflicted with its own stale
   # VTK DLLs when the active 9.7.2 module set was rebuilt in place.
   # RUNTIME_CLOSURE isolates this target from that obsolete build output;
   # do not silently overwrite an unrelated/local DLL or stage the SDK.
   adecc_test_install(vtk-visualization RUNTIME_CLOSURE
      PACKAGE_ROOTS "${VTK_PACKAGE}" ${VTK_DEPENDENCY_ROOTS}
      FORBIDDEN_DLLS ${_vtk_retired_bundles}
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
   # Remove an optional retired Mesa copy from a prior installation.
   # The system mode must never ship its own replacement opengl32.dll.
   install(CODE "if(EXISTS \"\${CMAKE_INSTALL_PREFIX}/opengl32.dll\")
      file(REMOVE \"\${CMAKE_INSTALL_PREFIX}/opengl32.dll\")
   endif()")
endif()

if(BUILD_TESTING)
   add_test(NAME VTK972Scenes
      COMMAND "$<TARGET_FILE:vtk-visualization>" --verify-scenes
         --resolution 97 --backend TBB)
   set_tests_properties(VTK972Scenes PROPERTIES
      LABELS "vtk;scientific;flow;headless" TIMEOUT 180)
   add_test(NAME VTK972Geometry COMMAND "$<TARGET_FILE:vtk-visualization>" --verify --resolution 129 --backend Sequential)
   add_test(NAME VTK972TBB COMMAND "$<TARGET_FILE:vtk-visualization>" --verify --resolution 129 --backend TBB)
   add_test(NAME VTK972OpenMP COMMAND "$<TARGET_FILE:vtk-visualization>" --verify --resolution 129 --backend OpenMP)
   add_test(NAME VTK972Load COMMAND "$<TARGET_FILE:vtk-visualization>" --stress --resolution 193 --iterations 4 --backend TBB)
   set_tests_properties(VTK972Load PROPERTIES LABELS "load;vtk" TIMEOUT 240)
   option(VTK_ENABLE_GRAPHICS_CTEST "Run graphics CTest requiring an interactive Windows desktop" OFF)
   if(VTK_ENABLE_GRAPHICS_CTEST)
      add_test(NAME VTK972Screenshot COMMAND "$<TARGET_FILE:vtk-visualization>"
         --screenshot "${CMAKE_CURRENT_BINARY_DIR}/VTK972.png" --resolution 129 --backend TBB)
      set_tests_properties(VTK972Screenshot PROPERTIES LABELS "graphics;vtk" TIMEOUT 120)
   endif()
endif()
