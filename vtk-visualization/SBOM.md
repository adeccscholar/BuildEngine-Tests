# Software Bill of Materials

This is a **declared dependency register**, not a verified
binary SBOM. The complete runtime PE import closure must be established
after a successful BCC64X build.

- VTK 9.7.2: VTK modules in `CMakeLists.txt`, BSD licenses as supplied upstream
- oneTBB 2023.2.0: native SMP backend
- LLVM OpenMP 20.1.7: native SMP backend
- Mesa OpenGL 26.2.1: managed link-time import library only
- Windows system OpenGL32: actual runtime ICD dispatch, not bundled Mesa
- RAD Studio 13 / BCC64X: Windows native C++23 compiler/runtime

## Expanded VTK graphics and scientific modules (2026-11-29)

The VTK 9.7.2 shared package now declares these additional native
runtime modules: `FiltersGeneral`, `FiltersFlowPaths`,
`FiltersModeling`, `InteractionWidgets`,
`RenderingContext2D`. This is an in-place BuildEngine package
configuration expansion; no new third-party version is assumed.
Each requested Release/Debug module has a declared dynamic DLL
and import library in the producer's install contract.

The application links the VTK modules directly and uses
BuildEngine's pinned oneTBB task group for asynchronous field/geometry
generation. Graphics remain native VTK RenderingOpenGL2 and
RenderingVolumeOpenGL2. Exact runtime dependency verification and
native install acceptance are **[not verified]**.
