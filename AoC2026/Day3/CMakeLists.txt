# SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# 
# BuildEngine Algorithm Laboratory / adecc Scholar / Day 3
# Independent educational and technical showcase of BuildEngine and adecc-core-lib.
# External Advent of Code puzzle references demonstrate the managed native C++ stack,
# mathematical algorithms, performance, reusable architecture and visualization.
# Routines from previous years are reused and generalized where appropriate.
# Advent of Code is a registered trademark in the United States. Its original content,
# design elements, language, styles and concept are protected. This independent project
# only references individual puzzles; no original descriptions, supplied examples,
# personal inputs or protected design elements are reproduced or redistributed.
# Not affiliated with, sponsored by or endorsed by Advent of Code.
# Source: https://adventofcode.com/2026/day/3
# Legal: https://adventofcode.com/2026/about
# 
# Direct showcase component credits (not a complete binary dependency closure):
# adecc-core-lib | adecc Systemhaus GmbH and contributors | see core LICENSE.md (PolyForm Noncommercial 1.0.0; alternative Book License, draft)
# SDL2 2.32.10 | Sam Lantinga and contributors | Zlib
# Skia 153 | Google and contributors | BSD-3-Clause; bundled notices apply
# oneTBB 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0
# Third-party licenses and notices remain applicable. See AoC2026/ATTRIBUTION.md.

cmake_minimum_required(VERSION 3.31)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../bootstrap/PrepareToolchain.cmake")
project(aoc2026_day3 LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/BuildEngineTests.cmake")
include(CTest)
adecc_package_current_root(SDL2_PACKAGE sdl2)
adecc_package_current_root(SKIA_PACKAGE skia)
adecc_package_current_root(TBB_PACKAGE onetbb)
set(TBB_DIR "${TBB_PACKAGE}/lib/Win64x/${BUILDENGINE_CONFIGURATION}/cmake/TBB")
find_package(TBB CONFIG REQUIRED PATHS "${TBB_DIR}" NO_DEFAULT_PATH)
adecc_package_dependency_roots(_skia_dependencies skia)
find_package(SDL2 CONFIG REQUIRED PATHS "${SDL2_PACKAGE}" NO_DEFAULT_PATH)
find_package(Skia CONFIG REQUIRED PATHS "${SKIA_PACKAGE}" NO_DEFAULT_PATH)
add_executable(aoc2026-day3-showcase WIN32 main.cpp)
set_target_properties(aoc2026-day3-showcase PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
target_compile_definitions(aoc2026-day3-showcase PRIVATE SDL_MAIN_HANDLED NOMINMAX WIN32_LEAN_AND_MEAN CHRONO_WORK_AROUND CHRONO_MISSED_ZONEDB)
target_include_directories(aoc2026-day3-showcase PRIVATE "${SDL2_PACKAGE}/include/SDL2")
adecc_test_use_core(aoc2026-day3-showcase domain)
target_link_libraries(aoc2026-day3-showcase PRIVATE Skia::skia SDL2::SDL2 TBB::tbb)
target_link_options(aoc2026-day3-showcase PRIVATE "-Wl,--subsystem,windows")
adecc_test_install(aoc2026-day3-showcase RUNTIME_CLOSURE
   PACKAGE_ROOTS "${SKIA_PACKAGE}" ${_skia_dependencies} "${SDL2_PACKAGE}" "${TBB_PACKAGE}"
   TOOLCHAIN_DLLS libc++-370.dll libunwind-370.dll)
if(BUILD_TESTING)
   add_test(NAME AoC2026Day3Verify COMMAND "$<TARGET_FILE:aoc2026-day3-showcase>" --verify)
endif()
