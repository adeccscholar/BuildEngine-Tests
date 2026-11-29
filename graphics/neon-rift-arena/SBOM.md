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
