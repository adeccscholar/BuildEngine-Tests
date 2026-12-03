# BuildEngine Algorithm Laboratory

This series demonstrates modern C++23, type spaces, high-performance algorithms,
and the managed BuildEngine library ecosystem. External programming puzzles
provide inspiration, not a competition or a product identity.

## Publication policy

Advent of Code is an independent third-party project and a registered trademark.
References are solely for attribution and identification. This laboratory is not
affiliated with or endorsed by Advent of Code.

- Link to the original puzzle; do not reproduce its text, examples, illustrations,
  personal inputs, or other supplied materials.
- Use independently constructed synthetic fixtures and generated benchmark data.
- Keep all local test and working data in the ignored `Data/Test` and `Data/Work`
  directories. Never stage, publish, log, or embed original puzzle inputs.
  Ignore rules are a convenience, not a guarantee.
- Use original application names, artwork and layouts; do not imitate the source site.
- Publish independent implementations and original mathematical explanations.
- The internal AoC2026 directory is a source-reference identifier, not a brand.
- Review staged changes before every commit.

Source policy: https://adventofcode.com/2026/about#faq_copying

## Architecture

Each day has a GUI-independent computational core and a graphical application.
Keep a standard-library reference for correctness and performance comparisons.
All active BuildEngine packages are eligible; link only the actual dependencies.
No alternate package manager or compiler. Common contains reusable input and
measurement infrastructure. Scale rendering with screen resolution, preserve exact
results in the solver, and exclude rendering from computational timings.

Day1: [Frequency Lab](Day1/build.md), inspired by
[the external puzzle for December 1, 2026](https://adventofcode.com/2026/day/1).
The built-in fixture is independently constructed. For future XY problems use
adecc/cpp_domain/grid_2d.h in the core submodule.

## Local data

Use `Data/Test/Day1.dat` for local test data and `Data/Work/Day1.dat` for working input. Day 2 uses `Data/Test/Day2.json` and `Data/Work/Day2.json` with `waypoints` and `program` strings. Only the empty-directory placeholders and the ignore policy are tracked. All data files in both directories remain local; they are not installed or published.

Day2: [Winter Field Runner](Day2/build.md), inspired by [the external puzzle for December 2, 2026](https://adventofcode.com/2026/day/2). Single showcase executable; no separate analysis or benchmark target.

Day3: [Mistwood Square Explorer](Day3/build.md), a typed Grid2D and oneTBB packed-bit square counter inspired by https://adventofcode.com/2026/day/3.

## Legal information and attribution

This independent BuildEngine Algorithm Laboratory showcase references individual Advent of Code puzzles only. See [legal information and component attribution](ATTRIBUTION.md) and https://adventofcode.com/2026/about. F1 opens the common scrollable library annotations in the graphical applications. The console benchmark has no graphical dialog.
