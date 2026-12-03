# Mistwood Square Explorer

Independent implementation inspired by https://adventofcode.com/2026/day/3.
No original maps or supplied examples are committed. Local input remains
Data/Test/Day3.dat and Data/Work/Day3.dat.

Grid2D<EForest> uses the historical char-backed enum approach from 2024 Day 15
and the contiguous storage approach from Day 4/6/12. New Grid2D::FromText
validates rectangular dimensions and decodes directly from the borrowed
whole-file buffer, supporting LF, CRLF and an unterminated last row.
Grid2D::Row returns contiguous spans. No compacted duplicate string.

For each positive side d, intersect the occupancy bits of rows y and y+d;
AND the resulting mask with its right shift by d. Popcount counts each
top-left corner exactly once. Cross-word shifts use a zero sentinel.
oneTBB independently processes side lengths; no shared counter in hot loops.
The packed index costs approximately one bit per cell plus row padding.
The worst-case word work is O(W*H*min(W,H)/64), with ceil rounding;
the original typed grid is one byte per cell. This is not a measured
claim of optimality for every density. Sparse row-pair enumeration may
be worthwhile for extremely sparse input; not implemented here.

The exact count and per-side histogram are separate from visualization.
The overview aggregates all cells to at most 800x480 density tiles.
Zoom switches to exact visible cells, pan moves the camera, bounded
sample outlines illustrate squares without allocating all matches.
The histogram uses maximum count per side bin, not a sum.
The scene is rendered only on events or calculation completion. Solver
timing includes bit packing/counting/samples, excludes input and overview.
Skia Segoe UI uses the established DirectWrite path with bitmap fallback.
Part Two is reserved until the actual specification arrives.

From the Tests checkout root:

```bat
git pull --ff-only
git submodule update --init --recursive
cmake -S AoC2026/Day3 -B ../build/Test/AoC2026/Day3/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AoC2026/Day3/Release
cmake --build ../build/Test/AoC2026/Day3/Release/cmake --parallel 4
ctest --test-dir ../build/Test/AoC2026/Day3/Release/cmake --output-on-failure
cmake --install ../build/Test/AoC2026/Day3/Release/cmake
..\build\Test\AoC2026\Day3\Release\aoc2026-day3-showcase.exe AoC2026\Data\Work\Day3.dat
```

Without a path, uses an original synthetic map. T/W/S load test/work/demo,
wheel zooms, drag pans, H fits, F toggles samples, arrows select a sample,
C copies exact count, F1 About, F11 fullscreen, Esc exits. File drop supported.

Verification compares independent scalar enumeration on widths around 64-bit
boundaries, checks sample corners, a dense 17x17 grid, malformed text and
rectangular CRLF input. Native build, test execution and performance pending.

## Reload and source identity

R reloads the last requested file (or demo). T/W resolve local files from the
working directory or executable ancestors, including the Tests checkout.
Every request receives a generation number. If computation is already running,
the latest pending request is retained; obsolete results are never displayed.
The map is cleared on request, failures are visible, and the window title
shows the absolute source path on successful load. Density tiles use the same
integer cell boundaries for aggregation and rendering. Native reload behavior
still requires Windows verification.
