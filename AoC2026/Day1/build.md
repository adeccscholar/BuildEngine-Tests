# Build and run: Frequency Lab

Run from the BuildEngine-Tests checkout root in the configured BCC64X environment.

```bat
git pull --ff-only
git submodule update --init --recursive
cmake -P bootstrap/Bootstrap.cmake
cmake -S AoC2026/Day1 -B ../build/Test/AoC2026/Day1/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AoC2026/Day1/Release
cmake --build ../build/Test/AoC2026/Day1/Release/cmake --parallel 4
ctest --test-dir ../build/Test/AoC2026/Day1/Release/cmake --output-on-failure
cmake --install ../build/Test/AoC2026/Day1/Release/cmake
..\build\Test\AoC2026\Day1\Release\aoc2026-day1.exe
```

An independently constructed synthetic fixture is embedded. Use `AoC2026/Data/Test/Day1.dat` and `AoC2026/Data/Work/Day1.dat` for local test and working data. Both directories are ignored; never commit their data files. Enter a local input path in the GUI or supply it as the first command-line argument. F1 opens About; F11 toggles fullscreen.

Timings are individual observations, not statistical benchmarks. Both solvers receive the same stable line views. Input and rendering are excluded. The initial implementation ranks all distinct IDs; the visual snapshot contains at most 64 categories and a remainder total. Skia, repeated benchmark runs, alternate parsers and large-data stress tests remain future work.

Native BCC64X build and graphical execution not yet verified.

From the Tests checkout root, select the local dataset explicitly:

```bat
..\build\Test\AoC2026\Day1\Release\aoc2026-day1.exe AoC2026\Data\Test\Day1.dat
..\build\Test\AoC2026\Day1\Release\aoc2026-day1.exe AoC2026\Data\Work\Day1.dat
```

## Block-based frequency processing and stress benchmarks

The file owner now exposes the immutable buffer without eagerly building a line
index. Three independent paths receive the same bytes: standard unordered_map
with line index, Boost flat map and oneTBB with line index, and direct line-aligned
1 MiB blocks with Boost flat maps and oneTBB reduction. Index construction or
block partitioning, parsing, counting and exact ranking are all timed. File
loading, generation, warm-up, reference comparison and rendering are excluded.
The typed text boundary uses adecc::defined_type_list<ContainerId> and its row
concept. No external conversion is substituted for strict from_chars parsing.
The GUI reports medians of configurable repetitions (default five), rotating
solver order. Synthetic stress data (default one million records, up to ten
million) is generated deterministically in memory and never written to disk.
The headless --verify test includes independent expected results, forced small
blocks, CRLF and missing terminal newline, and a 500,000-record stress case.
Native BCC64X execution remains pending. Skia and alternative parsers are not
part of this change; no original puzzle materials are included.
