# OpenCV Barcode Vision — SBOM dependency declaration

Direct managed libraries: OpenCV 5.1.0, ZXing-C++ 3.1.1, Zint 2.16.0, Dear ImGui 1.93.0, SDL2 2.32.10, libcurl 8.23.0 and nlohmann-json 3.12.0. Runtime closure additionally resolves installed native dependencies, including oneTBB, LLVM OpenMP, OpenSSL 3.5.9, zlib and libpng. SBOM is not a generated or validated CycloneDX document. **[not verified]** until native build and metadata generation.

## Current architecture and staging contract (1 December 2026)

The current CMake resolves OpenCV 5.1.0, ZXing-C++ 3.1.1, Zint 2.16.0, libcurl, nlohmann-json, Dear ImGui and SDL2; its exact runtime-staging dependency roots also include OpenSSL, Brotli, zstd, oneTBB, LLVM OpenMP, zlib and libpng. Runtime closure and metadata must be verified from the installed executable, not inferred from this declaration.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
