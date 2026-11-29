cmake_minimum_required(VERSION 3.31)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(neon_rift_arena LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
include(CTest)
adecc_package_current_root(DIRECTX_HEADERS_PACKAGE directx-headers)
adecc_package_current_root(DIRECTXMATH_PACKAGE directxmath)
adecc_package_current_root(DXC_PACKAGE dxc)
adecc_package_current_root(DXIL_VALIDATOR_PACKAGE dxil-validator)
# DXC is mandatory. Never compile HLSL using an SDK, Visual Studio, PATH
# executable, bundled bytecode or a second shader compiler.
set(_dxc_candidates
   "${DXC_PACKAGE}/bin/win64/${BUILDENGINE_CONFIGURATION}/dxc.exe"
   "${DXC_PACKAGE}/bin/dxc.exe"
   "${DXC_PACKAGE}/bin/win64/dxc.exe")
set(_dxc "")
foreach(_candidate IN LISTS _dxc_candidates)
   if(EXISTS "${_candidate}")
      set(_dxc "${_candidate}")
      break()
   endif()
endforeach()
if(_dxc STREQUAL "")
   message(FATAL_ERROR
      "BuildEngine DXC package does not publish dxc.exe. "
      "Publish the BCC64X DXC compiler tool before configuring this showcase; "
      "no external SDK fallback is permitted.")
endif()
# The installed DXC compiler is itself a PE consumer. Stage its exact
# runtime import closure BEFORE either HLSL compilation. Do not execute the
# installed dxc.exe directly: its package bin directory need not contain
# runtime dependencies from the BCC64X toolchain or other managed packages.
adecc_package_dependency_roots(_dxc_dependency_roots dxc)
set(_dxc_runtime "${CMAKE_CURRENT_BINARY_DIR}/tools/dxc")
set(_dxc_staged "${_dxc_runtime}/dxc.exe")
set(_dxc_stamp "${_dxc_runtime}/.ready")
set(_dxc_roots_file "${CMAKE_CURRENT_BINARY_DIR}/dxc-tool.runtime-roots.txt")
set(_dxc_toolchain_file "${CMAKE_CURRENT_BINARY_DIR}/dxc-tool.runtime-toolchain.txt")
set(_dxc_dynamic_file "${CMAKE_CURRENT_BINARY_DIR}/dxc-tool.runtime-dynamic.txt")
set(_dxc_roots "${DXC_PACKAGE}" ${_dxc_dependency_roots})
list(REMOVE_DUPLICATES _dxc_roots)
string(REPLACE ";" "\n" _dxc_root_lines "${_dxc_roots}")
file(WRITE "${_dxc_roots_file}" "${_dxc_root_lines}\n")
file(WRITE "${_dxc_toolchain_file}" "libc++-370.dll\nlibunwind-370.dll\n")
# The patched dxc.exe explicitly loads dxcompiler.dll from its own
# directory; declare that one runtime module as a dynamic seed. The distinct
# DXIL validator is NOT an unconditional loader dependency of dxc.exe.
# StageRuntimeClosure scans PE imports and will require dxil.dll if this
# particular native binary actually imports it. Do not turn an optional
# validator module into a mandatory runtime copy.
file(WRITE "${_dxc_dynamic_file}" "dxcompiler.dll\n")
if(NOT DEFINED ENV{CB_BDS} OR "$ENV{CB_BDS}" STREQUAL "")
   message(FATAL_ERROR "BCC64X DXC tool runtime requires CB_BDS")
endif()
set(_dxc_toolchain_bin "$ENV{CB_BDS}/bin64")
file(MAKE_DIRECTORY "${_dxc_runtime}")
add_custom_command(
   OUTPUT "${_dxc_stamp}"
   COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "${_dxc}" "${_dxc_staged}"
   COMMAND "${CMAKE_COMMAND}"
      "-DADECC_RUNTIME_EXECUTABLE:FILEPATH=${_dxc_staged}"
      "-DADECC_RUNTIME_OUTPUT_DIR:PATH=${_dxc_runtime}"
      "-DADECC_RUNTIME_ROOTS_FILE:FILEPATH=${_dxc_roots_file}"
      "-DADECC_RUNTIME_TOOLCHAIN_DLLS_FILE:FILEPATH=${_dxc_toolchain_file}"
      "-DADECC_RUNTIME_DYNAMIC_DLLS_FILE:FILEPATH=${_dxc_dynamic_file}"
      "-DADECC_RUNTIME_TOOLCHAIN_BIN:PATH=${_dxc_toolchain_bin}"
      "-DADECC_RUNTIME_CONFIGURATION=${BUILDENGINE_CONFIGURATION}"
      -P "${BUILDENGINE_TESTS_ROOT}/cmake/StageRuntimeClosure.cmake"
   COMMAND "${CMAKE_COMMAND}" -E touch "${_dxc_stamp}"
   DEPENDS "${_dxc}" "${_dxc_roots_file}" "${_dxc_toolchain_file}"
      "${_dxc_dynamic_file}"
      "${BUILDENGINE_TESTS_ROOT}/cmake/StageRuntimeClosure.cmake"
   COMMENT "Stage isolated managed PE import closure for BuildEngine DXC"
   VERBATIM)
add_custom_target(neon-rift-dxc-runtime DEPENDS "${_dxc_stamp}")
set(_shaders "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${_shaders}")
foreach(_entry IN ITEMS VSMain PSMain)
   if(_entry STREQUAL "VSMain")
      set(_target vs_6_0)
      set(_output rift.vs.dxil)
   else()
      set(_target ps_6_0)
      set(_output rift.ps.dxil)
   endif()
   add_custom_command(OUTPUT "${_shaders}/${_output}"
      COMMAND "${_dxc_staged}" -T "${_target}" -E "${_entry}"
         -Fo "${_shaders}/${_output}"
         "${CMAKE_CURRENT_SOURCE_DIR}/shaders/rift.hlsl"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/rift.hlsl" "${_dxc_stamp}"
      COMMENT "BuildEngine DXC: ${_entry} / ${_target}" VERBATIM)
endforeach()
add_custom_target(neon-rift-shaders DEPENDS
   "${_shaders}/rift.vs.dxil" "${_shaders}/rift.ps.dxil")
add_dependencies(neon-rift-shaders neon-rift-dxc-runtime)
function(ConfigureNeonRift target)
   set_target_properties(${target} PROPERTIES CXX_STANDARD 23
      CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
   target_include_directories(${target} PRIVATE
      "${DIRECTX_HEADERS_PACKAGE}/include")
   target_link_libraries(${target} PRIVATE user32 gdi32)
   add_dependencies(${target} neon-rift-shaders)
   add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${_shaders}/rift.vs.dxil" "$<TARGET_FILE_DIR:${target}>/rift.vs.dxil"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${_shaders}/rift.ps.dxil" "$<TARGET_FILE_DIR:${target}>/rift.ps.dxil"
      VERBATIM)
   adecc_test_install(${target} RUNTIME_CLOSURE
      PACKAGE_ROOTS "${DIRECTX_HEADERS_PACKAGE}" "${DIRECTXMATH_PACKAGE}"
         "${DXC_PACKAGE}" "${DXIL_VALIDATOR_PACKAGE}"
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
endfunction()
add_executable(neon-rift-arena WIN32 main.cpp)
target_link_options(neon-rift-arena PRIVATE "-Wl,--subsystem,windows")
ConfigureNeonRift(neon-rift-arena)
add_executable(neon-rift-arena-cli main.cpp)
ConfigureNeonRift(neon-rift-arena-cli)
install(FILES "${_shaders}/rift.vs.dxil" "${_shaders}/rift.ps.dxil"
   DESTINATION ".")
if(BUILD_TESTING)
   add_test(NAME NeonRiftDXILArtifacts
      COMMAND "$<TARGET_FILE:neon-rift-arena-cli>" --verify)
   set_tests_properties(NeonRiftDXILArtifacts PROPERTIES
      LABELS "native;directx;dxc;headless;showcase" TIMEOUT 30)
   option(NEON_RIFT_ENABLE_D3D12_CTEST
      "Enable actual D3D12 device, pipeline and present on GPU hosts" OFF)
   if(NEON_RIFT_ENABLE_D3D12_CTEST)
      add_test(NAME NeonRiftD3D12Present
         COMMAND "$<TARGET_FILE:neon-rift-arena-cli>" --verify-gpu)
      set_tests_properties(NeonRiftD3D12Present PROPERTIES
         LABELS "native;directx;d3d12;gpu;showcase" TIMEOUT 60)
   endif()
endif()
