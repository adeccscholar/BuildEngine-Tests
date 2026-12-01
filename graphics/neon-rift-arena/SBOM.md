# Neon Rift Arena — dependency evidence

| Package | Active version | Role |
| --- | --- | --- |
| directx-headers | 1.619.1 | D3D12 and DXGI API headers |
| directxmath | 3.21 | Managed math package prerequisite |
| dxc | 1.9.2609 | HLSL source to DXIL build tool |
| dxil-validator | 1.9.2609 | Managed DXIL validation ecosystem |

Windows-provided d3d12.dll and dxgi.dll are loaded at runtime;
the application does not ship these OS components. The exact
transitive/runtime SBOM requires PE scanning and native confirmation.

**[not verified]** DLL closure, compiler availability and GPU binary acceptance.

## Managed physical simulation extension

| Package | Active version | Role |
| --- | --- | --- |
| jolt-physics | 5.7.0 | Native dynamically linked rigid-body physics, contacts and impulses |

The native consumer uses the same BuildEngine-managed Jolt 5.7
Release/Debug import library, matching DLL and ABI flags as
`neon-physics-arena`. The Jolt DLL is added to the exact runtime
package roots, not installed manually from a separate SDK.
`directxmath` remains an available managed math package but the
current Jolt vectors and D3D12 shader arithmetic do not claim
to call its SIMD API.


## Audio dependency extension

| Managed package | Active version | Role |
| --- | --- | --- |
| miniaudio | 0.11.26 | Embedded audio backend and event-driven PCM synthesis |

The program includes the BuildEngine-installed miniaudio.h in one
implementation translation unit. All game sounds are original
synthesized effects; no licensed sound recordings or external
audio assets are shipped. Actual output uses Windows system audio.
The existing BuildEngine PE import closure remains the authority
for staging all runtime dependencies.

## Current architecture and staging contract (1 December 2026)

This is a **native Direct3D 12/DXGI** showcase, not a Mesa/OpenGL rendering path. The current managed CMake contract resolves directx-headers, directxmath, dxc, dxil-validator, jolt-physics and miniaudio; the Jolt shared DLL is explicitly staged and miniaudio is compiled from its installed header. Windows d3d12.dll, dxgi.dll and system audio services are platform components, not BuildEngine-provided DLLs. DXC compilation success, device creation, and GPU presentation remain separate acceptance criteria.

**Evidence boundary:** This document is a source/CMake dependency declaration. Actual loaded DLLs, transitive PE import closure, SHA-256 values, source provenance and GPU device/renderer must be confirmed from an installed BCC64X build and recorded runtime tests. No untested GPU path or license finding is represented as verified.
