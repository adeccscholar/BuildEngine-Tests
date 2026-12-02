# Build Navigation Reactor

Use the configured BCC64X toolchain, from the BuildEngine-Tests checkout root.

```bat
cmake -P bootstrap/Bootstrap.cmake
```

```bat
cmake -S graphics/navigation-reactor -B ../build/Test/navigation-reactor/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/navigation-reactor/Release
```

```bat
cmake --build ../build/Test/navigation-reactor/Release/cmake --parallel 4
```

```bat
ctest --test-dir ../build/Test/navigation-reactor/Release/cmake --output-on-failure
```

```bat
cmake --install ../build/Test/navigation-reactor/Release/cmake
```

```bat
..\build\Test\navigation-reactor\Release\navigation-reactor.exe
```

```bat
..\build\Test\navigation-reactor\Release\navigation-reactor.exe --verify
```

Debug and Release must use separate CMake caches and exact matching managed import DLL variants. **[not verified]** Native Windows build and visual operation are pending.

## 3D view validation

The current main branch defaults to the perspective 3D terrain viewport, with mouse-drag orbit, mouse-wheel zoom, azimuth/elevation/distance sliders and a wireframe toggle. The '3D terrain' checkbox returns to the prior voxel raster. After updating the source, reconfigure and rebuild before installing the new executable. The headless test verifies native Recast/Detour behavior and the oneTBB latest-request scheduler, but does not validate the visual output; inspect terrain elevation, route projection, Softpipe first-frame visibility and interaction on Windows.

## Managed official ImGui GPU backend

Prerequisites are the **installed, active, matching** Recast Navigation 1.6.0, Mesa OpenGL 26.2.1, GLEW 2.3.1, SDL2 2.32.10, and ImGui 1.93.0 packages. ImGui must first be rebuilt and reinstalled with the producer extension `imgui_sdl2_opengl3` (both configurations) from BuildEngine-Admin/main; the Navigation Reactor CMake contract requires the official backend import library and refuses to use a handwritten fallback. Run the existing configure command, then build, CTest and install. The display-dependent GPU test is **opt-in** using `NAVIGATION_REACTOR_ENABLE_GL_CTEST=ON`. The executable also accepts `--verify-gl` directly on a workstation with a real graphics session. The Mesa runtime `opengl32.dll` and its dynamically loaded Gallium `libgallium_wgl.dll` are declared through the shared `DYNAMIC_DLLS` runtime-closure contract. The closure removes old local staging copies before PE scanning, resolves these DLL names exclusively from declared active BuildEngine package roots, validates uniqueness and recursive imports, and records them in the same runtime manifest. No per-showcase `POST_BUILD` DLL copying remains.

## Verify actual Detour polygons and corridor overlays

After rebuilding the managed packages, run `navigation-reactor.exe --verify` to verify native detail mesh triangles, corridor membership and densely sampled surface navigation. Run `navigation-reactor.exe --verify-gl` to validate Mesa OpenGL framebuffer rendering with those native triangles and the path. In the interactive viewport, toggle **NavMesh polygons** (teal) and **Detour corridor** (orange) independently. These overlays are direct Detour geometry, not a painted terrain approximation. **[not verified]** until the executable completes on the BCC64X host.

## Runtime closure correction (20 November 2026)

The previous `buildengine-stage-navigation-reactor` target copied the Mesa WGL DLL pair in a separate `POST_BUILD` command after PE scanning. A subsequent incremental build saw the copied `libgallium_wgl.dll` in the target directory and correctly refused it as an unmanaged PE import. The shared `adecc_test_install(... RUNTIME_CLOSURE DYNAMIC_DLLS ...)` contract now controls the Mesa DLL pair inside the same integrity-checked PE closure. `DYNAMIC_DLLS` is a list of explicit managed DLL basenames, never an instruction to scan or copy an arbitrary SDK directory. CMake regeneration is required to remove the previous build-rule invocation. **[not verified]** Native BCC64X staging and runtime tests must be executed on the Windows host.

## Async navigation and interactive Softpipe acceptance (28 November 2026)

The updated Navigation Reactor uses managed **oneTBB 2023.2.0** in both
its Recast/Detour CPU build scheduler and its separately owned shared
SDL/WGL Softpipe terrain renderer. The numerical task coalesces rapid
sliders into the newest pending revision; only immutable completed
heightfield and path snapshots reach the rendering interface.
A second GL context prepares at most a **320 x 180** software image
using two separate native terrain framebuffers; no fake route or
generated screenshot is substituted for the real Detour path.

The normal CTest is **headless**. It verifies Recast geometry,
native Detour routing, corridor detail triangles and sampled heights,
and now also submits rapid, changing rebuild requests to the
oneTBB worker, requiring the final revision's complete real route.

From the tests repository root after synchronizing `main`:

~~~bat
cmake -S graphics/navigation-reactor -B ../build/Test/navigation-reactor/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/navigation-reactor/Release
~~~

Build the configured targets.

~~~bat
cmake --build ../build/Test/navigation-reactor/Release/cmake --parallel 4
~~~

Run the selected CTest checks and report failures.

~~~bat
ctest --test-dir ../build/Test/navigation-reactor/Release/cmake --output-on-failure
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/navigation-reactor/Release/cmake
~~~

Start the application using the softpipe backend.

~~~bat
..\build\Test\navigation-reactor\Release\navigation-reactor.exe --mesa-backend=softpipe
~~~

The GPU CTest is now intentionally **opt-in**, to keep headless and
reduced production environments from requiring a native graphics
desktop. Enable it only on the workstation:

~~~bat
cmake -S graphics/navigation-reactor -B ../build/Test/navigation-reactor/Release/cmake -DNAVIGATION_REACTOR_ENABLE_GL_CTEST=ON
~~~

Build the configured targets.

~~~bat
cmake --build ../build/Test/navigation-reactor/Release/cmake --parallel 4
~~~

Run the selected CTest checks and report failures.

~~~bat
ctest --test-dir ../build/Test/navigation-reactor/Release/cmake -R NavigationReactorMesaOpenGL --output-on-failure
~~~

For visual acceptance verify: initial UI appears before the first
Recast/Detour result; adjusting slope, relief and obstacle displays
`updating` while the old valid route remains displayed; the
completed current revision updates the native voxel and route
geometry; both 2D overlays and native 3D terrain preserve path
meaning; Softpipe first displays a preparation message and then a
genuine completed image; camera, F1, F11, backend restart and close
remain usable while a worker is active. The actual GL renderer and
rolling 64-sample GPU-pass average must be shown rather than
inferred from selected backend labels.

**[not verified]** BCC64X compilation, new headless oneTBB test,
SDL/WGL cross-context sharing, correct first 3D texture and sustained
UI responsiveness are pending Windows acceptance. The new code does
not establish any GPU-compute acceleration of Recast or Detour.

## Immersive viewport and high-resolution GPU regression (28 November 2026)

The updated desktop GUI uses a **hamburger settings control** (three lines)
in the upper-right toolbar. Click it to hide or restore the entire
Navigation settings panel. With the panel hidden, the 3D view expands across
the remaining window. Press **F11** to additionally use the desktop in
fullscreen mode. The original scene settings and selected backend are
retained while the panel is hidden.

Mouse capture is attached to exactly one invisible interactive viewport.
Test that orbit by left/right dragging and zoom by mouse wheel respond
**only while the pointer is inside the actual 3D scene rectangle**.
Clicking or dragging the hamburger button, toolbar or sidebar must not
change the camera. The 2D walkability raster remains available in the
expanded viewport, without 3D camera rotation.

For real D3D12/Zink hardware drawing, the settings panel now includes
**Hardware scale**:

| Setting | Requested framebuffer | Expected impact |
| --- | --- | --- |
| 100% | Native viewport framebuffer pixels | Baseline image quality |
| 150% | 1.5x width and height | ~2.25x pixel work before dimension clamp |
| 200% | 2x width and height | ~4x pixel work before dimension clamp |

The implementation also multiplies by the actual DPI framebuffer scale
reported by Dear ImGui, and both dimensions are capped at **4096**.
The native `TerrainGL` framebuffer allocates a genuine `GL_RGBA8`
texture plus `GL_DEPTH_COMPONENT24` renderbuffer. This is
real supersampling, not enlargement of a low-resolution source image.
The interactive Softpipe preview intentionally remains at up to
320 x 180 and does not offer a hardware-scale selector.

**Developer workstation acceptance:** After rebuilding and installing
Navigation Reactor, first launch the GPU configuration. Test menu
open/closed, viewport interactions, F11 fullscreen and the 100/150/200%
options. Confirm that the active `GL_RENDERER` matches the selected
GPU backend, that the FBO really changes resolution and that completed
GPU-pass timing increases or changes measurably under higher output
resolution. Do not assume faster or slower performance without measuring.

~~~bat
..\build\Test\navigation-reactor\Release\navigation-reactor.exe --mesa-backend=d3d12 --mesa-adapter=nvidia
~~~

Start the application using the softpipe backend.

~~~bat
..\build\Test\navigation-reactor\Release\navigation-reactor.exe --mesa-backend=softpipe
~~~

Run `--verify` to test native Recast and Detour without a graphics
desktop. The separate opt-in GPU CTest and `--verify-gl`
still use the original fixed-size verification workload; UI
fullscreen/supersampling is not a headless substitute for visual
desktop checks.

**[not verified]** The new UI and supersampling behavior need native
BCC64X compilation and interactive visual acceptance. A source-level
implementation does not establish any particular GPU throughput.
