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

## Scientific meaning and mathematical reference

The three viewports are **different VTK visualizations of one analytical
scalar field**. They are not three independent physical simulations.
The cyan geometry is an extracted scalar isosurface, the GPU view maps
sampled scalar intensities to color and opacity, and the gold stream tubes
come from a **separately specified synthetic vector field**. The horizontal
plane displays a movable scalar-data cross-section.

The four presets are dimensionless mathematical constructions:

- **Plasma Reactor:** perturbed toroidal Gaussian plus central Gaussian
  and sinusoidal intensity modulation; not a fusion or plasma simulation.
- **Magnetic Storm:** two helically twisted Gaussian channels; not a
  Maxwell-equation or magnetohydrodynamic field calculation.
- **Quantum Gyroid:** a radially modulated, gyroid-inspired trigonometric
  implicit field; not an exact triply periodic minimal surface or
  quantum-mechanical calculation.
- **Seismic Rift:** fault-shifted sinusoidal layers; not an elastic-wave
  solver or measured geological dataset.

**[Description.md](Description.md)** contains the full implemented
equations, Cartesian sampling, VTK isosurfaces, discrete volume
compositing, the synthetic divergence-free velocity field,
fourth-order Runge-Kutta streamline integration, cutting planes,
analytical sphere verification, and the limits of physical
interpretation. Colors, opacity, tube thickness and labels are
visual encodings, not measurements. The displayed render-duration
average is not a hardware GPU timestamp.

## Real scheduling and metrics

![Scientific visualization data flow](../Images/manuals/vtk-visualization/architecture/scientific-dataflow.svg)

*Scientific visualization data flow. Logical architecture illustration; not a timing diagram or application screenshot.*

The UI/OpenGL context remains on the VTK interactor thread.
Managed **oneTBB** schedules one CPU producer at a time. A producer calls
`vtkSMPTools::For` to calculate the field and vector data, then runs
`vtkFlyingEdges3D` with native normals, `vtkStreamTracer`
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
| `G` | Select Mesa graphics backend and Intel/NVIDIA adapter; apply restarts VTK | 
| `F1` | Show algorithm and interaction help |
| `F11` | Fullscreen |
| Mouse | VTK-native trackball orbit/pan/zoom |

## Build, packages and verification

**[Build and acceptance: individually copyable single-line commands](build.md)** is the authoritative execution guide for Release, Debug, the system OpenGL baseline and the separately installed managed Mesa runtime. The BuildEngine VTK 9.7.2 producer must first be built and published with its seventeen external third-party packages.

The VTK package now consumes managed `jsoncpp@1.9.6`, `verdict@1.4.5`, `scn@4.0.1`, `kissfft@131.1.0`, `fmt@12.1.0`, `pegtl@2.8.3` and `loguru@2.2.0`, including transitive `fast_float@8.3.3`. The showcase resolves these through the active catalog dependency graph and exact configuration-specific CMake package exports. Its runtime closure follows actual PE imports and rejects the former bundled `libvtkjsoncpp`, `libvtkverdict`, `libvtkscn`, `libvtkkissfft`, `libvtkfmt` and `libvtkloguru` DLLs. Private VTK modules not part of this migration remain VTK components.

The underlying VTK modules include `FiltersGeneral`, `FiltersFlowPaths`, `FiltersModeling`, `InteractionWidgets` and `RenderingContext2D`. The headless `--verify` validates analytical reference geometry; `--verify-scenes` validates actual FlyingEdges and StreamTracer output across the four mathematical scenes. `--screenshot` requires a functioning OpenGL context, and `--diagnose-gl` reports the actual graphics driver.

**Validation boundary (30 November 2026):** VTK itself has compiled and published in Debug and Release after the externalization fixes. The last inspected installed-package smoke run failed on missing external CMake targets, which have since been declared in all four smoke contracts. Full smoke acceptance, revised showcase staging and graphics execution remain **[not verified]**.

## Win32 fullscreen fix (29 November 2026)

The first native VTK Scientific Theater could enlarge beyond the
visible monitor and stop accepting F11 after entering fullscreen.
The root cause is the VTK 9.7.2 Windows implementation of
`vtkWin32OpenGLRenderWindow::SetFullScreen()`: when the window is
mapped, it calls `WindowRemap()`, which finalizes and recreates the
OpenGL context/window. The showcase called this synchronously
inside `vtkCommand::KeyPressEvent`, immediately followed by another
`Render()`, so the interactor was invalidated during its callback.

The showcase now toggles **borderless fullscreen on its existing
VTK-created HWND** via native Win32 window styles and
`SetWindowPos`, keeping the render window and OpenGL context alive.
The target rectangle comes from `MonitorFromWindow` and
`GetMonitorInfoW(...).rcMonitor`, not a hard-coded screen size or
the primary monitor when the window is on a secondary display.
On exit the previous normal window styles and
`WINDOWPLACEMENT` are restored. `Esc` exits fullscreen as well
as `F11`; F11 toggles both directions.

Keyboard processing no longer invokes `Render()` recursively.
It only marks a redraw or pending window change. The VTK
`TimerEvent` applies the window change after the key callback
returns, and the following render refreshes all panels. The
initial normal window uses 88% of the primary monitor work
area, capped at 1800x980, so the title and taskbar remain
accessible on smaller laptops.

**[not verified]** BCC64X compilation and true Win32 interaction
on the development workstation still require native execution.
Full-window rendering can remain temporarily synchronous and
expensive on software OpenGL; this fix does not claim to have
moved VTK OpenGL rendering to another thread.

## OpenGL provider diagnosis and performance isolation

The application reports the **actual live OpenGL vendor, renderer,
version and loaded opengl32.dll path** after context creation.
The renderer is also displayed in the scientific HUD; software
renderers with known signatures (llvmpipe, softpipe, GDI Generic,
swrast) are marked `[SOFTWARE]`. The diagnostic does not assume
that Windows' opengl32.dll is intrinsically software rendered.

Run `vtk-visualization.exe --diagnose-gl --backend TBB` to initialize
a minimal VTK OpenGL context **without constructing the expensive
3D scalar field, FlyingEdges meshes or streamlines**. Its
`VTK|OPENGL` and `SHOWCASE|CHECK|vtk-opengl-context` lines expose
the actual graphics provider. This diagnostic does not certify
hardware acceleration just because the renderer name is unfamiliar.

In the interactive theater, press **V** to hide/show the GPU volume
raycaster and reset the 64-frame render average. This isolates the
volume rendering contribution without changing the field generation
or the two other renderers. Press **F** to toggle the streamline
actor. These are live performance probes, not synthetic benchmarks.

The current CMake option default is `VTK_ENABLE_MANAGED_MESA=ON`.
The documented baseline explicitly passes `-DVTK_ENABLE_MANAGED_MESA=OFF`
and uses the Windows system OpenGL provider. The D3D12/Zink alternative
uses a separate `VTK_ENABLE_MANAGED_MESA=ON` build/install root and
requires exact PE import closure acceptance and real OpenGL renderer evidence. Merely installing
VTK's PNG, compression or XML DLLs does not identify the GPU backend.

## CPU execution strategies (30 November 2026)

![Three selectable CPU execution strategies](../Images/manuals/vtk-visualization/architecture/cpu-strategies.svg)

![V2 native streamline seed partitioning](../Images/manuals/vtk-visualization/architecture/seed-partition-v2.svg)

*Three selectable CPU execution strategies. Logical architecture illustration; not a timing diagram or application screenshot.*

Select **Pipeline** in the main window, or pass `--pipeline sequential|procedures|optimized`. The selection is independent of the Graphics menu. A change waits for the current CPU task to finish, discards pending output and reconfigures VTK SMP before scheduling the next frame. The GPU context is unchanged.

| Strategy | Execution |
| --- | --- |
| Sequential | Serial VTK SMP backend; the field, two contours and flow filters execute in order. |
| Procedures | Serial VTK SMP inside each filter; oneTBB overlaps the two independent contours and the flow pipeline. |
| Optimized | VTK SMP uses the selected TBB or OpenMP backend. V2 partitions the original seed set into up to 32 independent native StreamTracer and TubeFilter jobs; results are merged with vtkAppendPolyData. Unused vorticity calculation is disabled in all V2 modes. TBB also overlaps the contour and flow branches; OpenMP executes branches in order to avoid nested competing schedulers. |

All strategies retain the grid resolution, 220 seed points, RK4 integration parameters, tube radius and six sides. The tube stage omits unused integration attributes because the flow mapper uses a constant color. The optimized partition changes geometry ordering, not the intended mathematical trajectories. V1 headless structural checks and V2 interactive matched triangle/tube counts passed; pointwise numerical equivalence and V2 headless comparison remain not verified. 

![Measured native CPU bottleneck before tube partitioning](../Images/manuals/vtk-visualization/architecture/measured-bottleneck.svg)

*Measured baseline: Magnetic Storm, phase 7.200, 30 November 2026. Individual stage durations overlap; the illustrated data are from a single frame, not an average or a post-optimization benchmark.*

The frame log includes mode, field, outer, inner, vector, trace, tube, merge, trace/tube partition counts and wall-clock pipeline duration. Overlapping branch times must not be summed as wall time. Compare identical scene, phase, resolution, iso threshold and graphics settings. The previous NVIDIA run (129 cubed, TBB, 32 estimated threads) measured 589–1037 ms pipeline wall time, with 247–490 ms tracing and 320–594 ms tube generation; these are **pre-partition** measurements, not claimed speedups. The render average is a host duration, not a GPU timestamp. 

Use `--quiet` for interactive presentation without console logging. Headless checks retain diagnostics. UI and OpenGL rendering still share the VTK interactor thread.

## Measured performance evidence

[Performance.md](Performance.md) contains the full V1 headless comparison and V2 matched interactive analysis. V1: all 16 scene checks passed. V2: 94 interactive frames, 81 matched scene/phase pairs with identical reported triangle and tube-cell counts. StreamTracer mean duration fell from 410.188 to 86.478 ms (4.743×); pipeline wall time fell from 554.989 to 242.115 ms (2.292×). These are matched interactive CPU measurements, not GPU FPS.

![V1 CPU strategy benchmark](../Images/manuals/vtk-visualization/architecture/benchmark-strategies-v1.svg)

![V2 matched CPU benchmark](../Images/manuals/vtk-visualization/architecture/benchmark-matched-v2.svg)

The full [command-line reference](build.md#command-line-reference-current-v2-implementation) includes all supported switches, quiet presentation mode and reproducible headless comparisons.
