# Holiday Cargo Showcase

A separate SDL2 + Skia application beside Frequency Lab. The shared ThreadLocal
solver runs once using 16 KiB blocks, chosen from the measured one-million-record
profile (6.88 ms mean). FlatBlocks won the measured ten-million-record profile;
the chosen configuration is not claimed to be universally optimal. Both answers
use the same full frequency ranking and checked integer products. Ties at the
least-common boundary are reported rather than silently resolved. The original
Part One ambiguity rules remain unchanged.

Skia draws an original animated winter scene (snow, candles, decorated tree and
six cargo crates). SDL2 presents a raster surface through a streaming texture.
No external assets, ImGui, ImPlot or Google Benchmark dependency is introduced
into this executable. The worker computes an immutable snapshot; the render
thread does not run solvers. Timing covers full ThreadLocal aggregation and
ranking, not file loading, second-part selection or rendering.

Build using the existing Day1 CMake configure, build, CTest and install commands.
From the BuildEngine-Tests checkout root:

```bat
..\build\Test\AoC2026\Day1\Release\aoc2026-day1-showcase.exe
..\build\Test\AoC2026\Day1\Release\aoc2026-day1-showcase.exe AoC2026\Data\Work\Day1.dat
```

T: local test file; W: local work file; S: independent synthetic fixture;
R: restart snow animation; F1: about; F11: fullscreen; Esc: exit.
Drop a local file on the window, or pass its path on the command line.
1 and 2 copy the respective exact decimal answer. The independent fixture
expects 9361 and 171749. Native compilation and visual acceptance pending.

## Legal information and attribution

This independent BuildEngine Algorithm Laboratory showcase references individual Advent of Code puzzles only. See [legal information and component attribution](../ATTRIBUTION.md) and https://adventofcode.com/2026/about. F1 opens the common scrollable library annotations in the graphical applications. The console benchmark has no graphical dialog.
