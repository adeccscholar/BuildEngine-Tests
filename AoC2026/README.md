# Advent of Code 2026

A graphical laboratory for modern C++23, type spaces, and managed BuildEngine libraries.
Each day has a GUI-independent computational core and a graphical application. The
standard-library reference is retained for correctness and performance comparisons.
All active BuildEngine packages are eligible across the series; each executable links
only the packages it actually uses. No alternate package manager or compiler.

Common contains reusable input, measurement, and presentation infrastructure.
Day1 is the inventory frequency laboratory. Real puzzle input is supplied locally,
not committed. The example is embedded in the verification test.

The graphical view must scale with screen resolution rather than input length:
show a bounded number of ranked categories, aggregate remaining categories,
and preserve the exact result in the solver. Timing excludes rendering.
For future XY puzzles use adecc/cpp_domain/grid_2d.h in the core submodule.

Initial implementation uses SDL2/ImGui/ImPlot; Skia is a further rendering option.
Build and install using the existing BuildEngine bootstrap and runtime closure.
