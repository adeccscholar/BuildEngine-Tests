# Declared dependency inventory

| BuildEngine package | Role |
| --- | --- |
| Recast Navigation 1.6.0 | Recast slope classification, rasterization, polygon navmesh generation and Detour route queries (separately linked Recast and Detour DLLs) |
| Dear ImGui 1.93.0 | UI core and separately built official SDL2/OpenGL3 backend DLL |
| SDL2 2.32.10 (active) | Window and OpenGL context, platform events via official ImGui backend |
| Mesa OpenGL 26.2.1 | Managed OpenGL/WGL and Gallium runtime, depth-tested terrain rendering |
| GLEW 2.3.1 | Managed OpenGL function resolution used by the terrain and ImGui backend |

The installed package SBOMs remain authoritative for licenses and binaries. **[not verified]** New showcase binary closure has not yet been audited on the Windows host.

## Current architecture and staging contract (1 December 2026)

The current CMake build includes **oneTBB 2023.2.0** for its CPU work. The managed graphics runtime additionally resolves **vulkan-loader**, **directx-headers** and **dxil-validator** as backend/staging dependencies; these are not evidence of native Direct3D execution. OpenGL context creation selects a managed Mesa/WGL route, with actual Gallium backend and adapter determined by runtime evidence. Recast and Detour remain separate managed dynamic libraries.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
