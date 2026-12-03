cmake_minimum_required(VERSION 3.31)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(neon_rift_arena LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
include(CTest)
adecc_package_current_root(DIRECTX_HEADERS_PACKAGE directx-headers)
adecc_package_current_root(DIRECTXMATH_PACKAGE directxmath)
adecc_package_current_root(DXC_PACKAGE dxc)
adecc_package_current_root(JOLT_PACKAGE jolt-physics)
adecc_package_current_root(MINIAUDIO_PACKAGE miniaudio)
adecc_package_current_root(DXIL_VALIDATOR_PACKAGE dxil-validator)
# Reuse DXC Shader Foundry's native IDxcCompiler3 API contract, rather
# than introducing a second patched dxc.exe command-line loader.
# A native tool is a normal BuildEngine executable with its own exact
# managed PE import closure.
adecc_package_dependency_roots(_dxc_dependency_roots dxc)
set(_dxc_tool_roots "${DXC_PACKAGE}" ${_dxc_dependency_roots})
list(REMOVE_DUPLICATES _dxc_tool_roots)
add_executable(neon-rift-shader-compiler shader_compiler.cpp)
set_target_properties(neon-rift-shader-compiler PROPERTIES
   CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
   CXX_SCAN_FOR_MODULES OFF)
target_include_directories(neon-rift-shader-compiler PRIVATE
   "${DXC_PACKAGE}/include")
adecc_test_install(neon-rift-shader-compiler RUNTIME_CLOSURE
   PACKAGE_ROOTS ${_dxc_tool_roots}
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll
   DYNAMIC_DLLS dxcompiler.dll)
set(_dxc_compiler_stage "buildengine-stage-neon-rift-shader-compiler")

set(_shaders "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${_shaders}")
set(_vertex_shader "${_shaders}/rift.vs.dxil")
set(_pixel_shader "${_shaders}/rift.ps.dxil")
add_custom_command(
   OUTPUT "${_vertex_shader}" "${_pixel_shader}"
   COMMAND "$<TARGET_FILE:neon-rift-shader-compiler>"
      "${CMAKE_CURRENT_SOURCE_DIR}/shaders/rift.hlsl"
      "${_vertex_shader}" "${_pixel_shader}"
   DEPENDS neon-rift-shader-compiler ${_dxc_compiler_stage}
      "${CMAKE_CURRENT_SOURCE_DIR}/shaders/rift.hlsl"
   COMMENT "BuildEngine DXC API: VSMain / PSMain Shader Model 6"
   VERBATIM)
add_custom_target(neon-rift-shaders DEPENDS
   "${_vertex_shader}" "${_pixel_shader}")
# Reuse the exact BCC64X/Jolt-5.7 DLL/import and ABI configuration
# already established by neon-physics-arena, never a static fallback.
if(BUILDENGINE_CONFIGURATION STREQUAL "Debug")
   set(_jolt_suffix "d")
else()
   set(_jolt_suffix "")
endif()
set(_jolt_lib
   "${JOLT_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libJolt${_jolt_suffix}.lib")
set(_jolt_dll
   "${JOLT_PACKAGE}/bin/Win64x/${BUILDENGINE_CONFIGURATION}/libJolt${_jolt_suffix}.dll")
foreach(_jolt_artifact IN ITEMS "${_jolt_lib}" "${_jolt_dll}")
   if(NOT EXISTS "${_jolt_artifact}")
      message(FATAL_ERROR
         "Missing native BuildEngine Jolt shared artifact: ${_jolt_artifact}")
   endif()
endforeach()

function(ConfigureNeonRift target)
   set_target_properties(${target} PROPERTIES CXX_STANDARD 23
      CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
   target_include_directories(${target} PRIVATE
      "${DIRECTX_HEADERS_PACKAGE}/include"
      "${DIRECTXMATH_PACKAGE}/include"
      "${JOLT_PACKAGE}/include"
      "${MINIAUDIO_PACKAGE}/include")
   target_compile_definitions(${target} PRIVATE
      MA_NO_DECODING MA_NO_ENCODING
      JPH_SHARED_LIBRARY JPH_OBJECT_LAYER_BITS=16 JPH_OBJECT_STREAM
      JPH_DEBUG_RENDERER JPH_PROFILE_ENABLED JPH_USE_SSE4_1 JPH_USE_SSE4_2
      JPH_USE_AVX JPH_USE_AVX2 JPH_USE_LZCNT JPH_USE_TZCNT JPH_USE_F16C
      JPH_USE_FMADD
      "$<$<CONFIG:Debug>:JPH_DEBUG>")
   # JPH_USE_* only enables the corresponding Jolt header code paths.
   # The Clang/BCC64X target must ALSO enable the ISA for inline SIMD
   # intrinsics (Vec3::ReduceSum uses SSE3 _mm_movehdup_ps). Keep the
   # consumer's target features in sync with the pinned Jolt 5.7 ABI.
   # These are Clang -m switches, not MSVC /arch flags.
   target_compile_options(${target} PRIVATE
      -msse4.2 -mavx2 -mf16c -mfma -mlzcnt -mbmi -mbmi2)
   target_link_libraries(${target} PRIVATE user32 gdi32 winmm ole32 comctl32 "${_jolt_lib}")
   add_dependencies(${target} neon-rift-shaders)
   add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${_shaders}/rift.vs.dxil" "$<TARGET_FILE_DIR:${target}>/rift.vs.dxil"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${_shaders}/rift.ps.dxil" "$<TARGET_FILE_DIR:${target}>/rift.ps.dxil"
      VERBATIM)
   adecc_test_install(${target} RUNTIME_CLOSURE
      PACKAGE_ROOTS "${DIRECTX_HEADERS_PACKAGE}" "${DIRECTXMATH_PACKAGE}"
         "${DXC_PACKAGE}" "${DXIL_VALIDATOR_PACKAGE}" "${JOLT_PACKAGE}"
         "${MINIAUDIO_PACKAGE}"
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll
         libwinpthread-1-370.dll)
endfunction()
add_executable(neon-rift-arena WIN32 main.cpp RiftPhysics.cpp RiftPhysics.h
   RiftAudio.cpp RiftAudio.h)
target_link_options(neon-rift-arena PRIVATE "-Wl,--subsystem,windows")
ConfigureNeonRift(neon-rift-arena)
add_executable(neon-rift-arena-cli main.cpp RiftPhysics.cpp RiftPhysics.h
   RiftAudio.cpp RiftAudio.h)
target_compile_definitions(neon-rift-arena-cli PRIVATE ADECC_NEON_RIFT_CLI=1)
ConfigureNeonRift(neon-rift-arena-cli)
install(FILES "${_shaders}/rift.vs.dxil" "${_shaders}/rift.ps.dxil"
   DESTINATION ".")
if(BUILD_TESTING)
   add_test(NAME NeonRiftAudio
      COMMAND "$<TARGET_FILE:neon-rift-arena-cli>" --verify-audio)
   set_tests_properties(NeonRiftAudio PROPERTIES
      LABELS "native;audio;miniaudio;headless;showcase" TIMEOUT 30)
   add_test(NAME NeonRiftPhysics
      COMMAND "$<TARGET_FILE:neon-rift-arena-cli>" --verify-physics)
   set_tests_properties(NeonRiftPhysics PROPERTIES
      LABELS "native;directx;jolt;physics;headless;showcase" TIMEOUT 30)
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
