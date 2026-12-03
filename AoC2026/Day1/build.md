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
