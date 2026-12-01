# Declared software bill of materials

The [CycloneDX 1.6 declaration](SBOM-imgui-neon-lab.cdx.json) records the native GUI application's declared managed library dependencies: **imgui, sdl2**. SDL2 is the rendering/window layer, ImGui provides textured native text and UI widgets, and the package under test performs its native mathematical/plotting operation.

This is a declared source dependency inventory, not a verified binary SBOM. The exact SDL2 version selected via `adecc_package_current_root`, recursively imported DLLs and hashes must be verified on the Windows BCC64X host.

## Current architecture and staging contract (1 December 2026)

The current CMake direct dependencies remain ImGui and SDL2. ImGui is linked as a managed DLL; the application uses SDL2 for its GUI/runtime layer. Do **not** infer a managed Mesa, Vulkan or D3D12 backend solely from a general graphics architecture document: this showcase CMake does not declare them. Verify exact installed revisions using active package roots.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
