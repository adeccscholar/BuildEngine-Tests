cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_SOURCE_DIR}/../bootstrap/PrepareToolchain.cmake")
project(BuildEnginePdfImageExtraction LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/BuildEngineTests.cmake")
adecc_package_current_root(QPDF_PACKAGE qpdf)
adecc_package_dependency_roots(_qpdf_dependencies qpdf)
list(PREPEND CMAKE_PREFIX_PATH "${QPDF_PACKAGE}" ${_qpdf_dependencies})
find_package(qpdf CONFIG REQUIRED)
add_executable(pdf-image-extraction main.cpp)
set_property(TARGET pdf-image-extraction PROPERTY CXX_SCAN_FOR_MODULES OFF)
target_compile_features(pdf-image-extraction PRIVATE cxx_std_23)
target_link_libraries(pdf-image-extraction PRIVATE qpdf::libqpdf)
# Runtime search roots follow the exact active QPDF dependency contract.
set(ADECC_QPDF_RUNTIME_ROOTS "${QPDF_PACKAGE}" ${_qpdf_dependencies})
# BCC64X C++ executables depend on the selected Embarcadero runtime.
set(ADECC_QPDF_TOOLCHAIN_DLLS "libc++-370.dll;libunwind-370.dll"
   CACHE STRING "Exact BCC64X runtime DLLs required by the QPDF consumer")
adecc_test_install(pdf-image-extraction RUNTIME_CLOSURE
   PACKAGE_ROOTS ${ADECC_QPDF_RUNTIME_ROOTS}
   TOOLCHAIN_DLLS ${ADECC_QPDF_TOOLCHAIN_DLLS})

# Standalone integration regression: export a known one-pixel PDF image.
enable_testing()
add_test(NAME qpdf-image-extraction
  COMMAND "${CMAKE_COMMAND}"
    "-DTEST_EXE=$<TARGET_FILE:pdf-image-extraction>"
    "-DTEST_PDF=${CMAKE_CURRENT_SOURCE_DIR}/./fixtures/single-image.pdf"
    "-DTEST_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/qpdf-image-extraction-output"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/./CheckExtraction.cmake")

# Ship a ready-to-run example PDF with the installed demo application.
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/single-image.pdf"
   DESTINATION "examples")
