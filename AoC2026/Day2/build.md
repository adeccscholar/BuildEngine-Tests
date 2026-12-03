# Winter Field Runner

An independent SDL2 / Skia winter farm visualization of a periodic six-state
forward route. Source inspiration: https://adventofcode.com/2026/day/2.
No source puzzle examples, supplied artwork or personal input are included.

For color indices a and b, one transition is b-a+6*(b<=a). Summing telescopes
to final_index+6*wrap_count. A constexpr byte-to-color lookup and one
allocation-free sequential pass compute the exact uint64_t distance, including
same-color full laps. No modulo, sorting, heap allocation or per-instruction
timing in the solver. This is a deliberately selected simple fast algorithm,
not a measured claim of universal superiority. The GUI asynchronously runs
the solver once; only the solver duration is displayed. The surrounding ASCII
whitespace is trimmed; invalid interior characters are rejected.

The first 96 moves form a bounded exact animation preview. Longer programs
then jump explicitly to the exact final position, and the full result is
available throughout. Snow, farm buildings, trees, colored markers, the robot
and its watering animation are drawn procedurally. The displayed route is
not an allocation of the entire traversed distance. The graphics helpers
are independent of Day 1. Part Two is not assumed or implemented.

From the BuildEngine-Tests checkout root:

```bat
git pull --ff-only
git submodule update --init --recursive
cmake -P bootstrap/Bootstrap.cmake
cmake -S AoC2026/Day2 -B ../build/Test/AoC2026/Day2/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AoC2026/Day2/Release
cmake --build ../build/Test/AoC2026/Day2/Release/cmake --parallel 4
ctest --test-dir ../build/Test/AoC2026/Day2/Release/cmake --output-on-failure
cmake --install ../build/Test/AoC2026/Day2/Release/cmake
..\build\Test\AoC2026\Day2\Release\aoc2026-day2-showcase.exe AoC2026\Data\Work\Day2.json
```

Without a path, the application uses its independent synthetic route. T loads
local test data, W working data, S the demo, R replays, Space pauses, C copies
the exact distance, F1 opens About, F11 toggles fullscreen, Esc exits.
Local files can also be dropped onto the window. All data files stay ignored.

The headless verification checks all 36 transitions and all 1296 four-letter
programs against an independent step-by-step simulation, plus malformed input,
empty input and trimming. Native BCC64X build, DLL staging and visual
acceptance remain pending.

## Manual program entry

Click the program field or press E, type the lowercase color sequence, and
press Enter or click Run. Ctrl+V pastes a sequence (outer ASCII whitespace is
trimmed); Ctrl+A selects all. Backspace/Delete and arrow/Home/End keys edit
at the cursor. Escape leaves edit mode. Invalid characters are rejected with
an on-screen diagnostic, without silently changing the sequence. The initial
editor contains the independent demo program; file loading remains separate.
The exact program length is displayed and only the visible editor segment is
rendered. Manual input is copied into the worker job and never persisted.
The solver and its measured interval remain unchanged. Native editor and
clipboard behavior still require Windows verification.

## JSON route input

Both local files now contain a JSON object with required string fields `waypoints`
and `program`. For example, an independently constructed route is:

```json
{"waypoints":"roygbv","program":"yrovggoryvrb"}
```

A complete repeated pattern is normalized to its shortest exact period. The
first red waypoint is the origin. Repeated colors in a period are supported;
requests for absent colors fail explicitly. The standard six-color fast path
is unchanged; other periods use a precomputed next-occurrence table. Both
sequences are editable in the GUI and loaded from JSON together. No literal
ellipsis is accepted. JSON parsing and track preparation are excluded from
solver timing. The managed nlohmann-json package is header-only. Tests cover
JSON and nonuniform routes; native execution is pending.

## Part Two and calculate-only mode

Part Two counts the instruction multiset and greedily chooses the largest
strictly forward distance. On a period containing each color exactly once,
all remaining instructions of the selected color can be emitted as one run;
there are at most six such runs. Repeated-color tracks use exact per-step
lookup. The original and rearranged sequences preserve identical counts.
Both exact distances and separate solver times are shown together. Tab selects
the route to animate; 1 and 2 copy the answers, P copies the full rearranged
program. M or the Calculate only button reruns with no preview construction
or animation, and the renderer redraws only when needed. Command-line usage:

```bat
..\\build\\Test\\AoC2026\\Day2\\Release\\aoc2026-day2-showcase.exe --calculate-only AoC2026\\Data\\Work\\Day2.json
```

Skia uses antialiased Segoe UI via its managed DirectWrite font manager when
available, with the original lettering fallback. No font files are copied.
Greedy verification compares 3888 generated cases on three periods with an
independent literal simulator. Native build and visual acceptance pending.

## Legal information and attribution

This independent BuildEngine Algorithm Laboratory showcase references individual Advent of Code puzzles only. See [legal information and component attribution](../ATTRIBUTION.md) and https://adventofcode.com/2026/about. F1 opens the common scrollable library annotations in the graphical applications. The console benchmark has no graphical dialog.
