# BuildEngine Algorithm Laboratory — legal information and attribution

Independent educational and technical showcase of BuildEngine and adecc-core-lib. External puzzle references provide application cases for modern native C++, mathematics, library integration, performance and visualization. Routines from previous years are reused and generalized where appropriate.

Advent of Code is a registered trademark in the United States. Its original content, design elements, language, styles and concept are protected. This independent project only references and links to individual puzzles and does not reproduce original puzzle text, supplied examples, personal inputs or protected design elements. It is not affiliated with, sponsored by or endorsed by Advent of Code. Independent solution implementations retain their own applicable licenses.

Source and legal information: https://adventofcode.com/2026/about

Copyright (c) 2026 adecc Systemhaus GmbH. Showcase source: PolyForm Noncommercial 1.0.0 (repository LICENSE). Earlier MIT grants remain unaffected. The historical Grid2D design originates from the MIT-licensed Advent_of_Code_2024 repository. The core library has its own LICENSE.md, including the alternative Book License marked draft for legal review.

## Direct component register

| Component | Catalog version | Authors / maintainers | License | Upstream |
|---|---|---|---|---|
| adecc-core-lib | repository revision | adecc Systemhaus GmbH and contributors | PolyForm Noncommercial 1.0.0; alternative adecc Book License (draft) | https://github.com/adeccscholar/adecc-core-lib |
| Boost.Unordered | 1.92.0 | Boost community and contributors | BSL-1.0 | https://www.boost.org/libs/unordered/ |
| Intel oneTBB | 2023.2.0 | Intel and contributors / UXL Foundation | Apache-2.0 | https://github.com/uxlfoundation/oneTBB |
| SDL2 | 2.32.10 | Sam Lantinga and SDL contributors | Zlib | https://www.libsdl.org/ |
| Skia | 153 | Google and contributors | BSD-3-Clause; bundled notices also apply | https://skia.org/ |
| Dear ImGui | 1.93.0 | Omar Cornut and contributors | MIT | https://github.com/ocornut/imgui |
| ImPlot | 1.1 | Evan Pezent and contributors | MIT | https://github.com/epezent/implot |
| Google Benchmark | 1.10.0 | Google and contributors | Apache-2.0 | https://github.com/google/benchmark |
| JSON for Modern C++ | 3.12.0 | Niels Lohmann and contributors | MIT | https://github.com/nlohmann/json |

## Executable scope

| Target | Direct components |
|---|---|
| Day 1 analysis | core, Boost.Unordered, oneTBB, SDL2, Dear ImGui, ImPlot |
| Day 1 benchmark | core, Boost.Unordered, oneTBB, Google Benchmark |
| Day 1 showcase | core, Boost.Unordered, oneTBB, SDL2, Skia |
| Day 2 showcase | core, SDL2, Skia, nlohmann/json |
| Day 3 showcase | core, SDL2, Skia, oneTBB |

Versions describe the catalog at this revision, not runtime inspection. Direct credits are not a complete binary SBOM. Preserve exact upstream license files and all bundled/transitive notices (especially Skia); reconcile against installed package SBOM and PE import closure before redistribution. System/toolchain runtime terms remain separate. No font files are copied. Source: https://github.com/adeccscholar/BuildEngine-Admin/blob/main/admin/build-libraries.xml.
