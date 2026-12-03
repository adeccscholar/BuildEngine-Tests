# SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# 
# BuildEngine Algorithm Laboratory / adecc Scholar / Day 1
# Independent educational and technical showcase of BuildEngine and adecc-core-lib.
# External Advent of Code puzzle references demonstrate the managed native C++ stack,
# mathematical algorithms, performance, reusable architecture and visualization.
# Routines from previous years are reused and generalized where appropriate.
# Advent of Code is a registered trademark in the United States. Its original content,
# design elements, language, styles and concept are protected. This independent project
# only references individual puzzles; no original descriptions, supplied examples,
# personal inputs or protected design elements are reproduced or redistributed.
# Not affiliated with, sponsored by or endorsed by Advent of Code.
# Source: https://adventofcode.com/2026/day/1
# Legal: https://adventofcode.com/2026/about
# 
# Direct showcase component credits (not a complete binary dependency closure):
# adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
# Boost.Unordered 1.92.0 | Boost community | BSL-1.0
# oneTBB 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0
# SDL2 2.32.10 | Sam Lantinga and contributors | Zlib
# Skia 153 | Google and contributors | BSD-3-Clause; bundled notices apply
# Dear ImGui 1.93.0 | Omar Cornut and contributors | MIT
# ImPlot 1.1 | Evan Pezent and contributors | MIT
# Google Benchmark 1.10.0 | Google and contributors | Apache-2.0
# Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

cmake_minimum_required(VERSION 3.31)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(aoc2026_day1 LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
include(CTest)
adecc_package_current_root(IMGUI_PACKAGE imgui)
adecc_package_current_root(IMPLOT_PACKAGE implot)
adecc_package_current_root(SDL2_PACKAGE sdl2)
adecc_package_current_root(BOOST_PACKAGE boost)
adecc_package_current_root(TBB_PACKAGE onetbb)
find_package(SDL2 CONFIG REQUIRED PATHS "${SDL2_PACKAGE}" NO_DEFAULT_PATH)
set(TBB_DIR "${TBB_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/TBB")
find_package(TBB CONFIG REQUIRED PATHS "${TBB_DIR}" NO_DEFAULT_PATH)
if(BUILDENGINE_CONFIGURATION STREQUAL "Debug")
   set(_debug d)
else()
   set(_debug "")
endif()
add_executable(aoc2026-day1 WIN32 main.cpp)
set_target_properties(aoc2026-day1 PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
target_compile_definitions(aoc2026-day1 PRIVATE SDL_MAIN_HANDLED WIN32_LEAN_AND_MEAN NOMINMAX CHRONO_WORK_AROUND CHRONO_MISSED_ZONEDB)
target_include_directories(aoc2026-day1 PRIVATE "${IMGUI_PACKAGE}/include" "${IMPLOT_PACKAGE}/include" "${SDL2_PACKAGE}/include/SDL2")
adecc_test_use_core(aoc2026-day1 domain)
adecc_test_use_boost(aoc2026-day1 "${BOOST_PACKAGE}")
target_link_libraries(aoc2026-day1 PRIVATE
   "${IMPLOT_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libimplot${_debug}.lib"
   "${IMGUI_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/libimgui${_debug}.lib"
   SDL2::SDL2 TBB::tbb)
target_link_options(aoc2026-day1 PRIVATE "-Wl,--subsystem,windows")
adecc_test_install(aoc2026-day1 RUNTIME_CLOSURE
   PACKAGE_ROOTS "${IMGUI_PACKAGE}" "${IMPLOT_PACKAGE}" "${SDL2_PACKAGE}" "${BOOST_PACKAGE}" "${TBB_PACKAGE}"
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
if(BUILD_TESTING)
   add_test(NAME AoC2026Day1Verify COMMAND "$<TARGET_FILE:aoc2026-day1>" --verify)
endif()

option(AOC_BUILD_BENCHMARK "Build the independent Google Benchmark consumer" ON)
if(AOC_BUILD_BENCHMARK)
   adecc_package_current_root(GOOGLE_BENCHMARK_PACKAGE google-benchmark)
   adecc_package_dependency_roots(_benchmark_dependencies google-benchmark)
   adecc_package_dependency_roots(_tbb_dependencies onetbb)
   set(benchmark_DIR "${GOOGLE_BENCHMARK_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/benchmark")
   find_package(benchmark 1.10.0 CONFIG REQUIRED PATHS "${benchmark_DIR}" NO_DEFAULT_PATH)
   get_target_property(_benchmark_type benchmark::benchmark TYPE)
   if(NOT _benchmark_type STREQUAL "SHARED_LIBRARY")
      message(FATAL_ERROR "Managed benchmark::benchmark must be a shared library")
   endif()
   add_executable(aoc2026-day1-benchmark benchmark.cpp)
   set_target_properties(aoc2026-day1-benchmark PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
   target_compile_definitions(aoc2026-day1-benchmark PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN CHRONO_WORK_AROUND CHRONO_MISSED_ZONEDB __TBB_NO_IMPLICIT_LINKAGE=1)
   adecc_test_use_core(aoc2026-day1-benchmark domain)
   adecc_test_use_boost(aoc2026-day1-benchmark "${BOOST_PACKAGE}")
   target_link_libraries(aoc2026-day1-benchmark PRIVATE benchmark::benchmark TBB::tbb)
   adecc_test_install(aoc2026-day1-benchmark RUNTIME_CLOSURE
      PACKAGE_ROOTS "${GOOGLE_BENCHMARK_PACKAGE}" "${BOOST_PACKAGE}" "${TBB_PACKAGE}" ${_benchmark_dependencies} ${_tbb_dependencies}
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
   if(BUILD_TESTING)
      add_test(NAME AoC2026Day1BenchmarkVerify COMMAND "$<TARGET_FILE:aoc2026-day1-benchmark>" --verify)
   endif()
endif()

option(AOC_BUILD_SHOWCASE "Build the SDL2 and Skia holiday cargo showcase" ON)
if(AOC_BUILD_SHOWCASE)
   adecc_package_current_root(SKIA_PACKAGE skia)
   adecc_package_dependency_roots(_skia_dependencies skia)
   find_package(Skia CONFIG REQUIRED PATHS "${SKIA_PACKAGE}" NO_DEFAULT_PATH)
   add_executable(aoc2026-day1-showcase WIN32 ../Day1Showcase/main.cpp)
   set_target_properties(aoc2026-day1-showcase PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
   target_compile_definitions(aoc2026-day1-showcase PRIVATE SDL_MAIN_HANDLED NOMINMAX WIN32_LEAN_AND_MEAN CHRONO_WORK_AROUND CHRONO_MISSED_ZONEDB)
   target_include_directories(aoc2026-day1-showcase PRIVATE "${SDL2_PACKAGE}/include/SDL2")
   adecc_test_use_core(aoc2026-day1-showcase domain)
   adecc_test_use_boost(aoc2026-day1-showcase "${BOOST_PACKAGE}")
   target_link_libraries(aoc2026-day1-showcase PRIVATE Skia::skia SDL2::SDL2 TBB::tbb)
   target_link_options(aoc2026-day1-showcase PRIVATE "-Wl,--subsystem,windows")
   adecc_test_install(aoc2026-day1-showcase RUNTIME_CLOSURE
      PACKAGE_ROOTS "${SKIA_PACKAGE}" ${_skia_dependencies} "${SDL2_PACKAGE}" "${BOOST_PACKAGE}" "${TBB_PACKAGE}"
      TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
   if(BUILD_TESTING)
      add_test(NAME AoC2026HolidayShowcaseVerify COMMAND "$<TARGET_FILE:aoc2026-day1-showcase>" --verify)
   endif()
endif()
