# BuildEngine VTK 9.7.2 | SCIENTIFIC THEATER

Native **BCC64X / C++23 / Win64** science-visualization showcase built on
actual VTK 9.7.2 algorithms and its OpenGL2 volume renderer.

## Four cinematic synthetic datasets

1. **Plasma Reactor:** a rippling high-energy torus with a concentrated core
2. **Magnetic Storm:** two intertwined vortex channels and helical flow
3. **Quantum Gyroid:** triply periodic implicit material structure
4. **Seismic Rift:** layered distorted stratigraphy and a displaced fault

All four scenes are **analytical mathematical visualizations**. No medical,
geophysical or experimental data is implied.

The application shows three simultaneously live VTK viewports:

- **01 / FlyingEdges + Topology:** actual extracted/normal-mapped
  triangulated isosurface, a second wireframe shell, and 3D axes
- **02 / GPU Volume Raycast:** `vtkGPUVolumeRayCastMapper` sampling the
  same immutable scalar volume with a vibrant transfer function
- **03 / Streamlines + Data Slice:** real `vtkStreamTracer` / Runge-Kutta4
  integration of per-voxel vector data; `vtkTubeFilter` converts results
  into illuminated tubes and `vtkCutter` extracts a movable slice

Every panel shares a single camera and actual VTK datasets. The orientation
marker and camera trackball come from VTK's native InteractionWidgets.

## Real scheduling and metrics

The UI/OpenGL context remains on the VTK interactor thread.
Managed **oneTBB** schedules one CPU producer at a time. A producer calls
`vtkSMPTools::For` to calculate the field and vector data, then runs
`vtkFlyingEdges3D`, `vtkPolyDataNormals`, `vtkStreamTracer`
and `vtkTubeFilter`. Finished datasets are transferred on the interactor
thread to the three native rendering pipelines. Intermediate scene revisions
are superseded; workers never touch OpenGL.

The on-screen measurements distinguish completed **CPU field generation**,
**CPU pipeline filters**, and a rolling mean over the last 64 completed
**whole `vtkRenderWindow::Render()` calls**. The latter is **not a hardware
GPU timestamp or pure GPU execution duration**. There are no fabricated
benchmark values.

## Keys and interaction

| Key | Action |
| --- | --- |
| `1`–`4` | Switch between the four scientific fields |
| `Space` | Pause/resume progressive field animation |
| `[` / `]` | Lower/raise actual FlyingEdges isovalue |
| `Up` / `Down` | Move the physical `vtkCutter` slice |
| `F` | Toggle VTK stream tubes |
| `F1` | Show algorithm and interaction help |
| `F11` | Fullscreen |
| Mouse | VTK-native trackball orbit/pan/zoom |

## Build and verification

Run in `D:\local\embarcadero\test_v3\tests`:

```bat
git pull --ff-only
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release
cmake --build ../build/Test/vtk-visualization/Release/cmake --parallel 4
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake --output-on-failure
cmake --install ../build/Test/vtk-visualization/Release/cmake
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend TBB
```

The new `--verify-scenes` headless command checks all four sources, actual
FlyingEdges triangles and nonempty StreamTracer tube geometry. Existing
`--verify` remains the separate analytic spherical-volume and topology
proof. `--screenshot vtk-theater.png` uses VTK's real window-to-image
pipeline.

The VTK BuildEngine package itself must first be rebuilt with the newly
enabled `FiltersGeneral`, `FiltersFlowPaths`, `FiltersModeling`,
`InteractionWidgets` and `RenderingContext2D` modules. This is an
explicit BuildEngine-package dependency upgrade, not a local SDK fallback.

**[not verified]** The new VTK module build, BCC64X showcase compilation,
native OpenGL context, and rendered screenshot have not been verified on
the Windows development machine.
