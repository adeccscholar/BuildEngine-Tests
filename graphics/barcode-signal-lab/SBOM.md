# Declared dependency inventory

| BuildEngine managed library | Purpose |
| --- | --- |
| ZXing-C++ 3.1.1 | Native writer, image creation and multi-symbology decoding |
| Zint 2.16.0 | External shared writer backend, direct native API capability check |
| libpng (active) | PNG-enabled Zint runtime dependency, included in exact PE import closure |
| zlib (active) | Compression dependency of the Zint/libpng runtime closure |
| Dear ImGui 1.93.0 | Live controls and actual barcode image visualization |
| SDL2 (active) | Native window and renderer |

The runtime imports must load **the separately installed Zint DLL**, not ZXing's previously bundled encoder sources. These are declarations, not a validated binary SBOM. **[not verified]** Native DLL closure and host execution are pending.

## Current architecture and staging contract (1 December 2026)

The current CMake resolves ZXing-C++ 3.1.1, Zint 2.16.0, libpng, zlib, Dear ImGui and SDL2. Zint is a **separately installed dynamic library**; this should be verified from the actual PE import closure, rather than inferred from the source dependency declaration.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
