# SBOM — Geospatial and Skia

Each executable has a CycloneDX 1.6 *declared dependency* SBOM below. **Not yet verified as a complete binary/runtime SBOM**. The final package revision, transitive dependencies, DLLs, checksums and exact license conclusions must be resolved from BuildEngine lock files and an actual executable PE import/staging scan.

- [geospatial_benchmark](SBOM-geospatial_benchmark.cdx.json)
- [geospatial_viewer](SBOM-geospatial_viewer.cdx.json)
- [geospatial_terrain](SBOM-geospatial_terrain.cdx.json)

## Current architecture and staging contract (1 December 2026)

The current CMake contains separate executables. Its shared computation path uses Skia plus oneTBB 2023.2.0, LLVM OpenMP 20.1.7 and fast_float. The terrain showcase additionally uses SDL2, Dear ImGui, GLEW and **managed Mesa OpenGL**, with optional Gallium backend/runtime dependencies vulkan-loader, directx-headers and dxil-validator. This does not imply that every executable uses the same graphical backend. Collect PE closures **per executable**, not once for the project.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
