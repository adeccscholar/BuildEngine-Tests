# VTK Scientific Theater | Declared SBOM and runtime evidence

**Type:** declared dependency inventory, **not** an independently verified binary SBOM. Source provenance and pinned versions follow the BuildEngine library catalog. A complete installed-runtime PE import closure must be validated on the native BCC64X host.

## Direct packages and versions

| BuildEngine library | Version | Role |
| --- | --- | --- |
| vtk | 9.7.2 | Native shared VTK Common, Filters, Imaging, Interaction and Rendering modules |
| onetbb | 2023.2.0 | Asynchronous CPU scene construction and VTK SMP |
| llvm-openmp | 20.1.7 | Optional VTK SMP backend |
| opengl | 26.2.1 | Managed OpenGL import/runtime package |

## VTK externally managed third-party modules

| Package | Version | Exported identity | Expected runtime |
| --- | --- | --- | --- |
| jsoncpp | 1.9.6 | `JsonCpp::JsonCpp` | Managed shared DLL |
| verdict | 1.4.5 | `Verdict::verdict` | Managed shared DLL |
| scn | 4.0.1 | `scn::scn` | Managed shared DLL |
| kissfft | 131.1.0 | `kissfft::kissfft` | Managed shared DLL |
| fmt | 12.1.0 | `fmt::fmt` | Managed shared DLL |
| pegtl | 2.8.3 | `taocpp::pegtl` through VTK's adapter | Header-only, no DLL |
| loguru | 2.2.0 | `loguru::loguru` | Managed shared DLL |
| fast_float | 8.3.3 | Transitive scn dependency | Header-only |

The seven VTK third-party modules use `VTK_MODULE_USE_EXTERNAL_VTK_<module>=ON` in the producer's CMake contract. The showcase resolves the full version-locked dependency graph through `adecc_package_dependency_roots`, and the target-local runtime staging scans actual PE imports. A successful migrated runtime must **not** contain `libvtkjsoncpp-9.7.dll`, `libvtkverdict-9.7.dll`, `libvtkscn-9.7.dll`, `libvtkkissfft-9.7.dll`, `libvtkfmt-9.7.dll` or `libvtkloguru-9.7.dll`. PEGTL has no expected shared library.

Other `libvtk*` libraries still belong to VTK. PNG, JPEG, compression, FreeType, XML and related prefixed DLLs are not included in this seven-package migration; their presence alone does not violate this contract.

## Graphics and toolchain provenance

- RAD Studio/C++Builder 13 / BCC64X native Win64 C++23 compiler and managed runtime DLLs.
- `VTK_ENABLE_MANAGED_MESA=OFF` baseline: Windows system OpenGL dispatch and installed graphics driver; exact vendor and GPU are determined at runtime.
- `VTK_ENABLE_MANAGED_MESA=ON`: separately installed managed Mesa Gallium WGL, D3D12 or Zink, plus required DXIL/Vulkan dependencies. Explicit selection is not evidence of actual adapter usage.
- VTK 9.7.2 includes real FlyingEdges, StreamTracer, Cutter, OpenGL2 volume and rendering modules; `onetbb` computes CPU scenes, while VTK's interactor owns OpenGL rendering.

## Acceptance and evidence

The 30 November 2026 native VTK producer reached successful Debug/Release builds, installs and publication after the JsonCpp and loguru source adapters. Its four smoke configurations then failed on unresolved external imported CMake targets. The smoke contract was corrected subsequently, but **native consumer and Showcase acceptance remain [not verified]**.

The manifest `.buildengine-runtime-closure.txt` is generated per installed showcase staging target, not a replacement for source/license/SBOM analysis. A verified runtime record should contain exact source paths, SHA256 hashes, actual PE import chains, CMake target origins and the GL vendor/renderer. See [build.md](build.md) for commands and [Description.md](Description.md) for scientific interpretation.
