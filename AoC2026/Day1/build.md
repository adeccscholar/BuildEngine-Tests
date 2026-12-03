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

## Independent Google Benchmark laboratory

The separate console executable links managed Google Benchmark 1.10.0 and
oneTBB, uses Boost headers and the same solver dispatch as the GUI, and imports
no graphical libraries. The GUI retains its existing three-strategy display.
Both targets use the same build configuration. The benchmark includes eight
strategies, each with Compute (top four selection, three-result product) and
Full (complete ranked counts) cases. The dense histogram grows up to 1,048,576
counters and falls back to a flat map for wider domains without re-parsing.
The sorted path includes parsing, materialization, sorting and run counting.
All output allocations and destruction occur inside the timed loop. Fixture
generation, task arena construction, validation and reporting are outside it.
The wall clock includes task arena entry and scheduling. There is no per-record
benchmark instrumentation. Only the result and compiler memory barrier are
observed per iteration. No speedup is claimed until native measurement.

Synthetic profiles: distribution 0 = near uniform with strictly distinguished
top three, 1 = concentrated, 2 = sparse IDs with near-uniform frequencies.
The number of distinct IDs is exact; all inputs are generated independently.
The default grid varies one dimension at a time: records (10k, 100k, 1M, 10M),
unique IDs (16, 256, 4096, 65536), distributions (0, 1, 2), file block size
(16, 64, 256, 1024, 4096 KiB), and arena concurrency (1, 2, 4, 8, 16, 32
subject to available slots). Sequential strategies have one slot. Parallel
defaults are at most 16 slots. These are arena limits, not guaranteed active
thread counts. Block sizes affect only the block and worker-local paths.
The verify test checks complete results and compute-only results for all
strategies, line boundaries, malformed inputs, ties, zero and overflow.
It also covers sparse fallback and independently known expected products.

Run a focused comparison first, then wider sweeps as needed. Output JSON stays
in the ignored local Data/Work directory. The benchmark never accepts original
puzzle files and never records their contents.

```bat
..\build\Test\AoC2026\Day1\Release\aoc2026-day1-benchmark.exe --benchmark_list_tests
..\build\Test\AoC2026\Day1\Release\aoc2026-day1-benchmark.exe --benchmark_filter="^Compute/.*records:1000000/unique:256/distribution:1/block_kib:1024/" --benchmark_repetitions=5 --benchmark_min_time=0.1s --benchmark_out=AoC2026\Data\Work\Day1-benchmark.json --benchmark_out_format=json
..\build\Test\AoC2026\Day1\Release\aoc2026-day1-benchmark.exe --benchmark_filter="^Full/" --benchmark_repetitions=5 --benchmark_min_time=0.1s
```

Native BCC64X build, verification and timings pending.

## C++23 path and ImPlot DLL diagnostics

The GUI constructs filesystem paths from std::u8string rather than deprecated
std::filesystem::u8path. The existing UTF-8 interpretation of both GUI and
command-line bytes remains unchanged. The ImPlot inline dllimport warnings are
corrected in the BuildEngine-Admin ImPlot 1.1 package adapter, not suppressed in
this consumer. Refresh the managed ImPlot package before rebuilding the GUI.
Native warning-free verification is pending.

## Final interactive result presentation

All eight existing strategies are now available in the GUI using the same
solver dispatch as the console benchmark. Each run validates complete rankings
and top-three results and measures both modes independently. The performance
view switches between Compute and Full medians, shows relative runtime bars,
speedup against StandardIndexed and throughput. The frequency tab retains
ImPlot and the virtualized exact table. The GUI uses the same deterministic
synthetic generator as Google Benchmark. Default stress parameters are one
million records, 256 unique IDs, concentrated distribution, 16 KiB blocks,
up to 16 arena slots and five repetitions. File inputs stay local. GUI timings
are separate interactive wall-clock measurements, not imported Google Benchmark
results; rendering can influence them. No solver changes or additional parser
optimizations are made. Native GUI build and visual verification pending.

## Part-specific answers

Part One is the first result tab and explicitly displays the three ranked IDs,
their frequencies, the checked multiplication of the IDs and a clipboard
button for the exact decimal answer. Part Two is a reserved tab with no assumed
rule or generated answer. The existing input, validated full ranking and
strategy comparison remain available for the eventual second part. No solver
or benchmark behavior has changed. Native GUI verification is pending.

## Both answers

Part Two selects the three least frequent IDs from the already validated full
ranking. It uses checked multiplication and rejects ties across the third/fourth
boundary, without invalidating a valid Part One. Synthetic stress profiles may
have tied rare frequencies and thus deliberately have no unique Part Two.
The default independent six-category fixture has products 9361 and 171749.
The GUI verification checks both endpoints against all eight full solvers.
Existing Compute/Full benchmark definitions retain their original scope.

## Legal information and attribution

This independent BuildEngine Algorithm Laboratory showcase references individual Advent of Code puzzles only. See [legal information and component attribution](../ATTRIBUTION.md) and https://adventofcode.com/2026/about. F1 opens the common scrollable library annotations in the graphical applications. The console benchmark has no graphical dialog.
