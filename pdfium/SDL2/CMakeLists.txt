cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(BuildEnginePDFiumSDL2 LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
adecc_package_current_root(PDFIUM_PACKAGE pdfium)
adecc_package_current_root(SDL2_PACKAGE sdl2)
adecc_package_current_root(SKIA_PACKAGE skia)
adecc_package_dependency_roots(_pdfium_dependencies pdfium)
adecc_package_dependency_roots(_sdl2_dependencies sdl2)
list(PREPEND CMAKE_PREFIX_PATH "${PDFIUM_PACKAGE}" "${SDL2_PACKAGE}")
find_package(PDFium CONFIG REQUIRED)
find_package(SDL2 CONFIG REQUIRED)
add_executable(pdfium-sdl2-viewer WIN32 main.cpp)
set_property(TARGET pdfium-sdl2-viewer PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(pdfium-sdl2-viewer PRIVATE cxx_std_23)
target_compile_definitions(pdfium-sdl2-viewer PRIVATE SDL_MAIN_HANDLED WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(pdfium-sdl2-viewer PRIVATE PDFium::pdfium SDL2::SDL2 comdlg32)
# The catalog is the only dependency graph. Each executable stages only
# actual PE imports from its exact transitive package search roots.
set(ADECC_PDFIUM_API_RUNTIME_ROOTS "${PDFIUM_PACKAGE}" ${_pdfium_dependencies})
set(ADECC_PDFIUM_RUNTIME_ROOTS ${ADECC_PDFIUM_API_RUNTIME_ROOTS}
   "${SDL2_PACKAGE}" ${_sdl2_dependencies})
list(REMOVE_DUPLICATES ADECC_PDFIUM_API_RUNTIME_ROOTS)
list(REMOVE_DUPLICATES ADECC_PDFIUM_RUNTIME_ROOTS)
adecc_test_install(pdfium-sdl2-viewer RUNTIME_CLOSURE
   PACKAGE_ROOTS ${ADECC_PDFIUM_RUNTIME_ROOTS}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll libwinpthread-1-370.dll)

# Non-interactive PDFium C-API/render consumer, independent of SDL2 and VCL.
add_executable(pdfium-c-api-test PdfiumApiTest.cpp)
set_property(TARGET pdfium-c-api-test PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(pdfium-c-api-test PRIVATE cxx_std_23)
target_link_libraries(pdfium-c-api-test PRIVATE PDFium::pdfium)
adecc_test_install(pdfium-c-api-test RUNTIME_CLOSURE
   PACKAGE_ROOTS ${ADECC_PDFIUM_API_RUNTIME_ROOTS}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll libwinpthread-1-370.dll)

# Regression suite for viewer navigation without a GUI or PDFium input file.
add_executable(pdfium-page-scroll-test ../Common/PageScrollTest.cpp)
set_property(TARGET pdfium-page-scroll-test PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(pdfium-page-scroll-test PRIVATE cxx_std_23)
# This pure navigation test has no PDFium, Skia or SDL2 imports.
# Stage its actual BCC64X PE import closure without any package roots.
adecc_test_install(pdfium-page-scroll-test RUNTIME_CLOSURE
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll libwinpthread-1-370.dll)

# Skia 153 publishes its runtime ICU data beside the configuration DLLs.
# The generic DLL stager does not stage .dat files; refresh it on every build.
set(ADECC_PDFIUM_ICU_DATA "${SKIA_PACKAGE}/bin/Win64x/${BUILDENGINE_CONFIGURATION}/icudtl.dat")
if(NOT EXISTS "${ADECC_PDFIUM_ICU_DATA}")
   message(FATAL_ERROR "Required Skia 153 runtime data missing: ${ADECC_PDFIUM_ICU_DATA}")
endif()
foreach(_pdfium_target IN ITEMS pdfium-sdl2-viewer pdfium-c-api-test)
   add_custom_target("buildengine-stage-data-${_pdfium_target}" ALL
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${ADECC_PDFIUM_ICU_DATA}" "$<TARGET_FILE_DIR:${_pdfium_target}>/icudtl.dat"
      DEPENDS "buildengine-stage-${_pdfium_target}"
      COMMENT "Stage exact Skia ICU data for ${_pdfium_target}" VERBATIM)
endforeach()
install(FILES "${ADECC_PDFIUM_ICU_DATA}" DESTINATION ".")

enable_testing()
add_test(NAME pdfium-c-api-render COMMAND "$<TARGET_FILE:pdfium-c-api-test>")
add_test(NAME pdfium-page-scroll COMMAND "$<TARGET_FILE:pdfium-page-scroll-test>")
