cmake_minimum_required(VERSION 3.25)
include("../../bootstrap/PrepareToolchain.cmake")
project(QwenVoice LANGUAGES CXX)
include("../../cmake/BuildEngineTests.cmake")

set(QWEN_SOURCE_DIR "" CACHE PATH "Pinned qwentts.cpp checkout")
set(_revision f7e9ad57e01b2fb6a3f55785d683e09a19cc0153)
if(NOT EXISTS "${QWEN_SOURCE_DIR}/src/qwen.cpp")
   message(FATAL_ERROR "Specify QWEN_SOURCE_DIR with the pinned upstream checkout")
endif()
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${QWEN_SOURCE_DIR}" rev-parse HEAD
   OUTPUT_VARIABLE _head OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(NOT _head STREQUAL _revision)
   message(FATAL_ERROR "Qwen source revision mismatch: ${_head}")
endif()
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${QWEN_SOURCE_DIR}" diff HEAD --exit-code -- src tests/abi-c.c
   COMMAND_ERROR_IS_FATAL ANY)
adecc_package_root(GGML_PACKAGE ggml 1.3.0)
adecc_package_dependency_roots(_ggml_deps ggml 1.3.0)
find_package(Threads REQUIRED)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/version.h" "#pragma once\n#define QWEN_VERSION \"${_revision}\"\n")
add_library(qwen SHARED
   "${QWEN_SOURCE_DIR}/src/qwen.cpp"
   "${QWEN_SOURCE_DIR}/src/pipeline-tts.cpp"
   "${QWEN_SOURCE_DIR}/src/pipeline-codec.cpp")
target_compile_definitions(qwen PRIVATE QWEN_BUILD)
target_include_directories(qwen PUBLIC "${QWEN_SOURCE_DIR}/src"
   PRIVATE "${QWEN_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}" "${GGML_PACKAGE}/include")
foreach(_lib ggml ggml-base ggml-cpu ggml-vulkan)
   target_link_libraries(qwen PRIVATE "${GGML_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/lib${_lib}.lib")
endforeach()
target_link_libraries(qwen PRIVATE Threads::Threads)
set_target_properties(qwen PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
adecc_test_install(qwen RUNTIME_CLOSURE PACKAGE_ROOTS "${GGML_PACKAGE}" ${_ggml_deps}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
# Compile the upstream ABI probe as C++ with the selected BCC64X compiler.
set_source_files_properties("${QWEN_SOURCE_DIR}/tests/abi-c.c" PROPERTIES LANGUAGE CXX)
add_executable(QwenVoiceAbi "${QWEN_SOURCE_DIR}/tests/abi-c.c")
target_link_libraries(QwenVoiceAbi PRIVATE qwen)
set_target_properties(QwenVoiceAbi PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF
   RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/runtime/qwen")
add_dependencies(QwenVoiceAbi buildengine-stage-qwen)
enable_testing()
add_test(NAME QwenVoiceAbi COMMAND QwenVoiceAbi)
install(TARGETS QwenVoiceAbi RUNTIME DESTINATION ".")
install(FILES "${QWEN_SOURCE_DIR}/src/qwen.h" DESTINATION "include/qwen")
install(FILES "${QWEN_SOURCE_DIR}/LICENSE" DESTINATION "licenses/qwen")

add_executable(AIVoiceService Main.cpp)
target_link_libraries(AIVoiceService PRIVATE qwen)
set_target_properties(AIVoiceService PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF
   RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/runtime/qwen")
add_dependencies(AIVoiceService buildengine-stage-qwen)
install(TARGETS AIVoiceService RUNTIME DESTINATION ".")
