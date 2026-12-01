# Tesseract OCR Studio — SBOM dependency declaration

Direct managed libraries: Tesseract 5.5.4, Leptonica 1.87.0, OpenCV 5.1.0, Dear ImGui 1.93.0 and SDL2 2.32.10. The pinned English traineddata comes from the managed Tesseract package. Runtime closure additionally includes the declared image codecs, oneTBB, LLVM OpenMP and zlib. SBOM is not a generated or validated CycloneDX document. **[not verified]** pending native build.

## Current architecture and staging contract (1 December 2026)

The current CMake resolves Tesseract 5.5.4, Leptonica 1.87.0, OpenCV 5.1.0, Dear ImGui and SDL2, with oneTBB, LLVM OpenMP, zlib, libpng, libjpeg-turbo and libtiff in runtime staging roots. The managed `tessdata` path supplies the requested language model; data assets are part of the deployable inventory even though they are not PE DLL imports.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
