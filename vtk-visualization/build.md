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


## Scientific verification versus simulation validation

The mathematical definitions, exact coefficients and field equations
are documented in [Description.md](Description.md). The
`--verify` headless route checks numerical sphere geometry and
topological indicators against analytical area and volume; the
`--verify-scenes` route checks sampled field ranges, extracted
FlyingEdges meshes and generated streamline tubes. Both are real
VTK processing tests. Neither constitutes validation of the
artistic scenes as physical simulations, measured scientific
data, calibrated material maps, or a physically solved velocity
field. The three GUI panels share a sampled scalar field, while
streamline integration uses an independent synthetic vector field.

This distinction must be maintained in logs, showcase descriptions,
screenshots, and any published performance comparison.

## Incremental runtime DLL conflict (29 November 2026)

A BCC64X link succeeded, but the former **package-wide POST_BUILD**
runtime staging failed when a preexisting local
`libvtkCommonCache-9.7.dll` differed from the same-named DLL in the
active `vtk@9.7.2` Release package. This means that an existing
consumer-local DLL was not identical to the current managed package
artifact; **it does not prove a VTK source or link failure**.

The system-OpenGL configuration now uses the shared
`adecc_test_install(... RUNTIME_CLOSURE)` contract. Its executable
and recursive PE dependencies reside in an isolated
`runtime/vtk-visualization` directory. The existing
`StageRuntimeClosure.cmake` stage tracks previously staged DLL
basenames in `.buildengine-runtime-closure.txt`, removes only those
previous managed copies and resolves the new exact PE imports against
the pinned package roots. The process does not modify the active
VTK package, does not search arbitrary Windows SDK installations
and does not silently accept conflicting DLL sources.

**A CMake reconfigure is required**, since the output path and staging
target have changed. Run:

```bat
git pull --ff-only
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release
cmake --build ../build/Test/vtk-visualization/Release/cmake --parallel 4
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake --output-on-failure
cmake --install ../build/Test/vtk-visualization/Release/cmake
```

Do not manually delete or overwrite package DLLs, suppress the
hash collision, or broaden PE resolution to an unrelated SDK.
A new conflicting dependency within the exact closure must
continue to fail with a diagnostic.

**[not verified]** The modified isolated runtime staging still
requires the next native BCC64X build and execution.


## Win32 fullscreen fix (29 November 2026)

VTK 9.7.2's mapped-window `vtkWin32OpenGLRenderWindow::SetFullScreen()`
calls `WindowRemap()`, finalizing and recreating the OpenGL context
and HWND. The previous showcase performed this operation inside a
KeyPressEvent callback and immediately rendered again, risking a
stuck Win32 interactor. The fullscreen transition now uses native
borderless styles on the *same* VTK HWND via `SetWindowLongPtrW`
and `SetWindowPos`, without destroying the graphics context.
The active monitor's true `rcMonitor` bounds determine the
fullscreen rectangle; the saved normal `WINDOWPLACEMENT` and
window styles are restored on F11 or Esc. The initial normal window
fits 88% of the primary monitor's `rcWork`, capped at 1800x980.

Key callbacks now only set pending flags, and the TimerEvent
performs the state change before drawing. A second Render() is
never invoked synchronously inside KeyPressEvent.

### Interactive acceptance

1. Check the initial title and entire window fit the desktop.
2. Press F11, then F11 again, verifying normal placement restores.
3. Enter fullscreen again; Esc must exit it.
4. Move the window to another monitor; repeat F11 / Esc.
5. Verify the four scenes, camera trackball and keyboard controls
   continue to work across the transitions.

**[not verified]** BCC64X build, Windows monitor transitions and
driver behavior require testing on the native development machine.

## Runtime OpenGL diagnosis and performance analysis

The current system-OpenGL build must identify its **actual**
OpenGL ICD/vendor/renderer at runtime, rather than treating the
`opengl32.lib` import library or DLL filenames as proof of acceleration.

From the installed Release directory:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --diagnose-gl --backend TBB
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 97 --backend TBB
```

The first command opens only a small 160×120 native VTK GL context,
prints `VTK|OPENGL|backend=...|vendor=...|renderer=...|version=...`
and `VTK|OPENGL|loaded_opengl32=...`, and exits. It never creates
the scientific scalar field, streamline tubes, or OpenGL volume
textures. The second command is a lower-resolution interactive
comparison, not a substitute for driver diagnostics.

In the theater use **V** to toggle GPU volume ray casting and
reset the rolling Render average. Use **F** to hide stream tubes.
Compare CPU field/filter timings separately from full Render timings.

If `renderer` contains `llvmpipe`, `softpipe`, `GDI Generic`
or `swrast`, software rendering is indicated. Otherwise,
actual acceleration and adapter identity still depend on
the driver and the OpenGL capability report.

### Bundled VTK third-party DLLs

VTK 9.7.2 builds private prefixed modules such as `vtkpng`,
`vtklz4`, `vtklzma`, `vtkpugixml`, `vtkjsoncpp`,
`vtkkissfft`, and `vtkloguru`. These are **not OpenGL
software renderer indicators**. Upstream supports external
packages for png, lz4, lzma, pugixml and jsoncpp, but the
BuildEngine-managed dependency's version, exported CMake
targets and DLL ABI must first be checked. Internal-only
VTK kissfft/loguru cannot simply be replaced by renaming DLLs.
The active VTK package XML currently does not request these
external packages, and therefore ships the VTK-prefixed copies.

**[not verified]** Native BCC64X compilation and OpenGL provider
report must be verified on the development workstation. The
original runtime error text was not included in the reported
message; it cannot yet be diagnosed.
