# SBOM — OpenGL Earth

Each executable has a CycloneDX 1.6 *declared dependency* SBOM below. **Not yet verified as a complete binary/runtime SBOM**. The final package revision, transitive dependencies, DLLs, checksums and exact license conclusions must be resolved from BuildEngine lock files and an actual executable PE import/staging scan.

- [OpenGLSDL2EarthDemo](SBOM-OpenGLSDL2EarthDemo.cdx.json)

## Current architecture and staging contract (1 December 2026)

The current CMake resolves SDL2, GLEW, SOIL2 and **managed Mesa OpenGL 26.2.1**. The runtime package roots additionally contain vulkan-loader, directx-headers and dxil-validator for supported Mesa backend combinations. These packages must not be presented as native Direct3D rendering by the Earth application. Record requested Gallium driver and the actual GL renderer/device separately.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
