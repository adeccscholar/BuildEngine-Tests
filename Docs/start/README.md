# BuildEngine Tests — Documentation

[TOC]

This documentation belongs exclusively to the **BuildEngine-Tests** repository.
It describes independent C++23 / BCC64X consumer tests for libraries built by
BuildEngine, not BuildEngine's own internal administration or production services.

## Test areas

| Area | Libraries and purpose |
| --- | --- |
| [Graphics / ImGui Neon Constellation](/docs/graphics/imgui-neon-lab/Description.md) | Native ImGui vector particle scene with offline presentation SVG |
| [Graphics / ImPlot Signal Theater](/docs/graphics/implot-signal-theater/Description.md) | Native ImPlot signal plots, offline SVG and CTest |
| [Graphics / Matplot++ Chaos Atlas](/docs/graphics/matplot-chaos-atlas/Description.md) | Mathematical attractor geometry, Matplot++ sampling and CTest |
| [WeatherClient](/docs/WeatherClient/Description.md) | SDL2 + Skia analog gauges, Boost.Statechart FSM, Open-Meteo and forecast |
| [PolicyTest](/docs/PolicyTest/Description.md) | adecc-core-lib policies, IBAN, SEPA, date, amount and negative acceptance tests |
| [adecc-core-lib](/docs/Docs/start/adecc-core-lib.md) | Generator and range tests, native database adapters and CompareTest |
| [Financial](/docs/financial/Description.md) | Boost, pugixml and OpenSSL finance examples |
| [VTK Visualization](/docs/vtk-visualization/Description.md) | VTK 9.7.2 native OpenGL2, GPU volume raycast, analytical geometry, TBB/OpenMP and CTest load |
| [Neon Physics Arena](/docs/neon-physics-arena/Description.md) | SDL3 3.4.20 and Box2D 3.2.0 interactive game-physics scene, repeatability and headless CTest stress |\n| [Geospatial Skia](/docs/geospatial-skia/Description.md) | Skia, OpenMP, oneTBB, SDL2 and OpenGL |
| [OpenGL Earth](/docs/opengl-sdl2-earth/Description.md) | SDL2, GLEW, SOIL2 and OpenGL |
| [OpenMP Galaxy](/docs/openmp-galaxy/Description.md) | native OpenMP and SDL2 visualization |
| [OpenMP Mandelbrot](/docs/openmp-mandelbrot/Description.md) | native OpenMP and SDL2 visualization |
| [PDF Image Extraction](/docs/pdf-image-extraction/Description.md) | qpdf, zlib and JPEG |
| [PDFium SDL2](/docs/pdfium/SDL2/Description.md) | PDFium 2025.11.19, SDL2 2.32.10, Skia 153; [viewer build and launch](/docs/pdfium/SDL2/build.md), headless CTest regressions |
| [PDFium VCL](/docs/pdfium/VCL/Description.md) | RAD Studio VCL PDF viewer |
| [PDFium Common](/docs/pdfium/Common/Description.md) | page scrolling regression |
| [Skia Showcase](/docs/skia-direct-showcase/Description.md) | native Skia rendering |
| [Third-party Showcase](/docs/thirdparty-showcase/Description.md) | Boost, curl, OpenSSL and ZIP |
| [PDF Image Extraction](/docs/pdf-image-extraction/Description.md) | Standalone qpdf consumer at repository root |

Each test directory contains `Description.md`, `build.md`, `LICENSE.md`,
`SBOM.md` and one CycloneDX `SBOM-*.cdx.json` per executable.
The SBOM files currently describe declared dependencies; a complete verified
binary SBOM requires actual build outputs, complete installed package locks
and PE/DLL dependency analysis.

## Common workflow

1. Bootstrap tools: `cmake -P bootstrap/Bootstrap.cmake`
2. Prepare browser assets: `cmake -P docu-server/PrepareDocumentationAssets.cmake`
3. Build the standalone [documentation server](/docs/Docs/start/BUILD.md)
4. Select a test, read its [Description](/docs/CompareTest/Description.md),
   follow its `build.md`, and inspect its package license/SBOM evidence.

[Project license](/docs/LICENSE.md) and [adecc-core-lib license notice](/docs/ADECC_CORE_LIB_NOTICE.md).
The examples are educational and supplied AS IS.

## License and SBOM navigation

The documentation server index offers a license and CycloneDX SBOM index per project. License files reproduce the complete PolyForm Noncommercial 1.0.0 text, with a source-declared third-party license register. SBOMs are explicitly declared-only and require installed package and PE/DLL verification before distribution.

## adecc-core-lib and Excel consumer tests

**[adecc-core-lib test overview](/docs/Docs/start/adecc-core-lib.md)** · **[Database overview: MSSQL, PostgreSQL, shared C++23 code and Test.zip](/docs/database/README.md)** · [Shared implementations](/docs/database/common/README.md) · [Original test source](/docs/database/common/original/README.md).


| Test | Source | Server required |
| --- | --- | --- |
| [SQL Server ODBC](/docs/database/mssql/Description.md) | [Windows-Einrichtung](/docs/database/mssql/Configure.md), [Build](/docs/database/mssql/build.md), [License](/docs/database/mssql/LICENSE.md), [SBOM](/docs/database/mssql/SBOM.md) | Microsoft SQL Server + ODBC Driver 18 |
| [PostgreSQL libpqxx](/docs/database/postgre/Description.md) | [SSPI-Einrichtung](/docs/database/postgre/Configure.md), [Build](/docs/database/postgre/build.md), [License](/docs/database/postgre/LICENSE.md), [SBOM](/docs/database/postgre/SBOM.md) | PostgreSQL server + configured SSPI/GSSAPI or password authentication |
| [MariaDB](/docs/database/mariadb/Description.md) | [Build](/docs/database/mariadb/build.md) | MariaDB server for live tests |
| [OpenXLSX Grid](/docs/OpenXlsxGrid/Description.md) | [CMake and build](/docs/OpenXlsxGrid/build.md), [License](/docs/OpenXlsxGrid/LICENSE.md), [SBOM](/docs/OpenXlsxGrid/SBOM.md) | No database server; Excel optional for manual inspection |

All database integration examples use the disposable **BuildEngineTest** database and must never operate on a production database. Their C++ query and persistence interfaces use the separately maintained **adecc-core-lib CMake INTERFACE targets**. Integration tests should not run automatically unless a matching server has been provisioned; source tests may be built without a running server.
