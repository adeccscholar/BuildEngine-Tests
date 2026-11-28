# VTK Visualization: Build and run

Run from the `BuildEngine-Tests` checkout under the BuildEngine root.
Requires the BCC64X RAD Studio 13 development environment and installed
**active** BuildEngine packages:
`vtk@9.7.2`, `onetbb@2023.2.0`, `llvm-openmp@20.1.7`,
`opengl@26.2.1`.

The OpenGL package provides the producer-time import library. The
interactive executable uses the native Windows OpenGL driver (ICD), not
the BuildEngine Mesa softpipe DLL. Its runtime closure intentionally
excludes `opengl32.dll` and does not deploy the Mesa WGL DLL.

## Release

```bat
cmake -P bootstrap/Bootstrap.cmake
```

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release
```

```bat
cmake --build ../build/Test/vtk-visualization/Release/cmake --parallel 4
```

```bat
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake --output-on-failure
```

```bat
cmake --install ../build/Test/vtk-visualization/Release/cmake
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 161 --backend TBB
```

## Debug

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Debug/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILDENGINE_CONFIGURATION=Debug -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Debug
```

```bat
cmake --build ../build/Test/vtk-visualization/Debug/cmake --parallel 4
```

```bat
ctest --test-dir ../build/Test/vtk-visualization/Debug/cmake --output-on-failure
```

```bat
cmake --install ../build/Test/vtk-visualization/Debug/cmake
```

## Focused benchmarks and screenshot

```bat
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake -R VTK972Load --output-on-failure -V
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --stress --resolution 257 --iterations 6 --backend OpenMP
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --screenshot vtk-lab.png --resolution 161 --backend TBB
```

A screenshot can also be included in CTest with
`-DVTK_ENABLE_GRAPHICS_CTEST=ON`. Use an interactive desktop,
not a headless build worker or Windows service session.

## Interpretation

Numerical tolerances are 3.5% for volume and area, with exactly one
connected surface and no boundary/nonmanifold edges. All runs emit
`VTK|METRIC|`, `VTK|CHECK|` and `VTK|RESULT|` lines for log analysis.
Performance is reported without brittle machine-specific timing thresholds.
Native BCC64X and GPU rendering remain **not verified** until run on
the target Windows system.

## Application execution and operation

**vtk-visualization:** Interactive dual-viewport VTK scientific isosurface and volume renderer.

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 161 --backend TBB
```

### Controls and verification boundaries

The viewer shows side-by-side VTK OpenGL2 isosurface and GPU volume rendering, with native VTK interactor camera controls. Use mouse drag to rotate, wheel to zoom and the VTK interaction gestures to inspect geometry. `--resolution` sets sample density, `--backend` chooses Sequential, TBB or OpenMP. `--verify` performs headless geometric checks, `--stress` repeats computational loads, and `--screenshot` saves a rendered PNG.

## Experimental BuildEngine-managed Mesa / Vulkan closure

This **opt-in** acceptance configuration does not change the proven system OpenGL runtime. It needs the active `directx-headers@1.619.1`, `dxil-validator@1.9.2609` and `vulkan-loader@1.4.368` packages in addition to VTK and Mesa. The Vulkan loader must be built and the Mesa 26.2.1 Zink option must pass a fresh greenfield build first. Keep the Mesa and system OpenGL build/install roots separate.

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release-mesa/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DVTK_ENABLE_MANAGED_MESA=ON -DVTK_ENABLE_GRAPHICS_CTEST=ON -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release-mesa
cmake --build ../build/Test/vtk-visualization/Release-mesa/cmake --parallel 4
ctest --test-dir ../build/Test/vtk-visualization/Release-mesa/cmake --output-on-failure
cmake --install ../build/Test/vtk-visualization/Release-mesa/cmake
```

The application now accepts a **separate graphics provider choice**, independent of VTK's existing `--backend TBB|OpenMP|Sequential` numerical scheduling argument. For Mesa D3D12 use `--gl-driver d3d12 --gl-adapter nvidia` or `intel`. For Zink use `--gl-driver zink --gl-adapter auto` (explicit Vulkan device selection is not yet wired). These switches are rejected by the system-OpenGL build. Example after install, from the active tests checkout:

```bat
..\build\Test\vtk-visualization\Release-mesa\vtk-visualization.exe --resolution 161 --backend TBB --gl-driver d3d12 --gl-adapter nvidia
```

After the first actual VTK render, the executable reports `VTK|OPENGL|...` with the capabilities returned by VTK's active OpenGL context. This is required evidence, not a predicted driver. Validate screenshot file size, volume raycast, actual OpenGL provider and dependency closure before approving a GUI backend combobox. The managed variant is **[not verified]** on the operator's Windows system; no VTK Vulkan/D3D12 performance figure exists yet.
