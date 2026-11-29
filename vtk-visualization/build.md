# VTK Scientific Theater | Build and Acceptance

The BuildEngine package configuration was expanded on 29 November 2026.
**Rebuild/publish VTK 9.7.2 with its newly enabled dynamic modules before
configuring this showcase.** The version remains 9.7.2; the module
configuration and cache identity have changed.

From `D:\local\embarcadero\test_v3\tests`:

```bat
git pull --ff-only
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release
cmake --build ../build/Test/vtk-visualization/Release/cmake --parallel 4
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake --output-on-failure
cmake --install ../build/Test/vtk-visualization/Release/cmake
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend TBB
```

Additional acceptance:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify --resolution 129 --backend TBB
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify-scenes --resolution 97 --backend TBB
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --screenshot vtk-theater.png --resolution 129 --backend TBB
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake -R VTK972Scenes --output-on-failure -V
```

The new headless test requires **real vtkStreamTracer tube geometry**
for each of four independent source fields. Its output includes
`VTK|SCENE` and `VTK|RESULT` and never opens an OpenGL context.
The pre-existing `VTK972Geometry`, `VTK972TBB`, `VTK972OpenMP`
and `VTK972Load` tests remain unchanged.

Interactive acceptance requires: all three actual VTK viewports,
different scene geometry when pressing 1–4, moving physical slice
on Up/Down, active streamline visibility on F, smooth orbit/zoom,
F11/F1, advancing phase while unpaused, stable input processing
while the oneTBB computation runs, and a nonempty real PNG screenshot.

**Measurement labels:** `field_ms` and `filters_ms` refer to CPU
computation, while `Render avg(64)` is the mean measured duration
of 64 completed VTK `Render()` calls, not actual GPU duration.

For system OpenGL, the existing runtime closure remains the default.
The separate `VTK_ENABLE_MANAGED_MESA=ON` configuration still requires
its own renderer/DLL-closure acceptance before it can be described as
validated D3D12 or Vulkan acceleration.

**[not verified]** Expanded VTK module compilation and runtime
acceptance on Windows/BCC64X are still outstanding.
