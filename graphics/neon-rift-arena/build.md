# Neon Rift Arena — BCC64X / Direct3D 12 build

From `D:/local/embarcadero/test_v3/tests`:

```bat
cmake -S graphics/neon-rift-arena -B ../build/Test/neon-rift-arena/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/neon-rift-arena/Release
cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake --output-on-failure
cmake --install ../build/Test/neon-rift-arena/Release/cmake
..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe
..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify
```

The build requires the BuildEngine-packaged DXC executable in the
active `dxc` package. The source explicitly checks supported
package-internal paths and fails if the producer did not publish the
compiler. The shader is compiled twice via native CMake/Ninja rules,
producing `rift.vs.dxil` and `rift.ps.dxil`. No shader blob, tool,
binary or SDK from PATH may substitute for the managed artifact.

Gameplay input: left click activates a shockwave; Space pauses; Up
and Down adjust energy; Esc closes the application. A desktop with
a native D3D12 device and supported display driver is required.
The headless test checks only shader-artifact presence and nonzero
size; it does not establish interactive GPU rendering correctness.

**[not verified]** Run BCC64X compilation and capture an actual image
from the NVIDIA and Intel desktops before accepting the presentation.

### Optional GPU acceptance on an interactive desktop

```bat
cmake -S graphics/neon-rift-arena -B ../build/Test/neon-rift-arena/Release/cmake -DNEON_RIFT_ENABLE_D3D12_CTEST=ON
cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake -R NeonRiftD3D12Present --output-on-failure -V
```

The optional test creates an actual native D3D12 device, command queue,
compiled-Shader-Model-6.0 graphics PSO, DXGI swapchain and presents a
frame. It requires a working Windows graphics desktop/driver and is not
run on a headless production server by default. The application currently
performs an explicit GPU fence wait every frame, so a renderer performance
number must not be inferred from the shader-artifact check.

## DXC Windows loader failure (0xC0000135)

The initial native invocation of the installed
`dxc@1.9.2609/bin/dxc.exe` exited with
`STATUS_DLL_NOT_FOUND (0xC0000135)` before either the `vs_6_0` or
`ps_6_0` shader could be compiled. This error does **not** prove
an HLSL syntax problem and does not identify the missing DLL by itself.

The shader build now prepares
`../build/Test/neon-rift-arena/Release/cmake/tools/dxc/`
using the repository's existing `StageRuntimeClosure.cmake`.
The active DXC package, its transitive dependencies in the
BuildEngine catalog, the separate DXIL validator, and the explicitly
named BCC64X runtime DLLs constitute the allowed sources. The
staging script follows recursive PE imports, checks collisions
and creates a runtime manifest before marking the tool ready.
Both HLSL commands invoke the **staged dxc.exe**, not the copy under
`install/packages` or an arbitrary tool on PATH.

The staging step is a native CMake/Ninja dependency of both shader
outputs. If a required managed DLL cannot be resolved, it fails
with an explicit PE import diagnostic instead of copying arbitrary
DLLs from an SDK or picking an unmanaged compiler.

After syncing `main`, rerun the one-line CMake **configure**
command before the build so Ninja receives the new tool-runtime
dependency graph.

**[not verified]** The updated staging workflow has not yet been
executed on the BCC64X Windows development workstation.
