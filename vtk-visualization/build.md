# VTK Scientific Theater | Build and acceptance (30 November 2026)

The showcase consumes **the installed BuildEngine VTK 9.7.2 package**, never an ad-hoc VTK build or Windows SDK replacement. The current producer was rebuilt in both Debug and Release with the seven external third-party modules enabled. Its four installed-package smoke tests failed at CMake target resolution in the last inspected run; the corresponding CMake package paths were subsequently added to all four smoke configurations. **A green consumer-smoke run and an end-to-end showcase runtime remain [not verified].**

## Package and runtime architecture

The showcase uses VTK's own Common, Filters, Imaging, Rendering and Interaction libraries. VTK's external third-party imports are supplied as separately versioned BuildEngine packages:

| VTK third-party module | BuildEngine package | Imported target |
| --- | --- | --- |
| `VTK::jsoncpp` | `jsoncpp@1.9.6` | `JsonCpp::JsonCpp` |
| `VTK::verdict` | `verdict@1.4.5` | `Verdict::verdict` |
| `VTK::scn` | `scn@4.0.1` | `scn::scn` |
| `VTK::kissfft` | `kissfft@131.1.0` | `kissfft::kissfft` |
| `VTK::fmt` | `fmt@12.1.0` | `fmt::fmt` |
| `VTK::pegtl` | `pegtl@2.8.3` | `taocpp::pegtl` through VTK adapter |
| `VTK::loguru` | `loguru@2.2.0` | `loguru::loguru` |

`fast_float@8.3.3` is a transitive dependency of scn. VTK also uses `onetbb@2023.2.0`, `llvm-openmp@20.1.7` and `opengl@26.2.1`. The seven upstream switches must use module names, e.g. `VTK_MODULE_USE_EXTERNAL_VTK_jsoncpp=ON`; `VTK_MODULE_USE_EXTERNAL_vtkjsoncpp` was wrong. `VTK_USE_EXTERNAL=OFF` sets the default only. VTK-specific source adapters handle upstream KissFFT/loguru external targets, PEGTL naming, JsonCpp CONFIG discovery and fmt-mode loguru logging.

The showcase obtains the full recursive library roots from `adecc_package_dependency_roots(VTK_DEPENDENCY_ROOTS vtk)`, configures versioned package `*_DIR` values, imports the installed `VTK::` targets and stages only its recursive Windows PE dependency closure. A target-local `.buildengine-runtime-closure.txt` records the staged DLL names. The following legacy bundled binaries are **forbidden** in a successful migrated runtime: `libvtkjsoncpp-9.7.dll`, `libvtkverdict-9.7.dll`, `libvtkscn-9.7.dll`, `libvtkkissfft-9.7.dll`, `libvtkfmt-9.7.dll` and `libvtkloguru-9.7.dll`. PEGTL is header-only and therefore has no expected runtime DLL. Other VTK-private libraries, not externalized by the current contract remain VTK components. `libvtkpng-9.7.dll` is now forbidden.

A missing external CMake target or forbidden internal DLL causes a failure. Do not rename, manually copy or remove DLLs to conceal a remaining PE import. This contract is checked at build time, not by interpreting the installation listing alone.

## Requirements and working directory

Use Windows 11 with RAD Studio/C++Builder 13 `bcc64x`, Ninja, CMake and the already provisioned BuildEngine tools. Run each command **individually** from:

`D:\local\embarcadero\test_v3\tests`

The VTK producer must already have published the current 9.7.2 package and its external dependencies for the same build configuration. The shown path assumes the established BuildEngine workspace layout. No Visual Studio, MinGW, Python glue, download or manual DLL copying is required.

## Managed Mesa: accelerated desktop build (primary path)

The updated VTK theater now offers a **native graphics backend and adapter picker**. Build and install a managed-Mesa variant to make that picker available. The picker is displayed before the first OpenGL context on interactive launch; press **G** later to change its backend and restart the process. The currently supported choices are D3D12 / Intel, D3D12 / NVIDIA, D3D12 / Automatic, Zink / Automatic and Softpipe / CPU. Backend selection is a requested preference, not proof of the selected GPU. The application reports the active `GL_VENDOR`, `GL_RENDERER`, `GL_VERSION` and loaded `opengl32.dll`; it rejects Windows System32 OpenGL when explicitly built for managed Mesa.

Start with a current `main` checkout:

```bat
git pull --ff-only
```

Configure a separate managed-Mesa Release tree and installation directory. This explicitly sets `VTK_ENABLE_MANAGED_MESA=ON`, overriding a cached older OFF setting:

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release-Mesa/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release-Mesa -DVTK_ENABLE_MANAGED_MESA=ON
```

Build the renderer and resolve its managed OpenGL, Gallium, Vulkan and DXIL PE import closure:

```bat
cmake --build ../build/Test/vtk-visualization/Release-Mesa/cmake --parallel 4
```

Run all available headless CTest checks:

```bat
ctest --test-dir ../build/Test/vtk-visualization/Release-Mesa/cmake --output-on-failure
```

Install the executable together with its exact staged DLL closure:

```bat
cmake --install ../build/Test/vtk-visualization/Release-Mesa/cmake
```

Launch the native graphics chooser, then open the scientific theater using the selected Mesa driver and D3D12 adapter:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --resolution 129 --backend TBB
```

Diagnose the D3D12/NVIDIA selection without constructing the expensive scientific scene:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver d3d12 --gl-adapter nvidia
```

Diagnose the D3D12/Intel selection independently:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver d3d12 --gl-adapter intel
```

Compare with the Zink/Vulkan path (automatic Vulkan adapter selection):

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver zink --gl-adapter auto
```

**[not verified]** A successful VTK render context, actual NVIDIA/Intel selection and frame rates must be confirmed on the native desktop. The diagnostic rejects a System32 OpenGL fallback, but it cannot guarantee that the requested GPU is the one selected by the driver.

## Release: system OpenGL baseline (comparison, not primary acceleration)



Update the showcase checkout on its existing `main` branch:

```bat
git pull --ff-only
```

Configure the Release consumer with the managed BCC64X initialization and Ninja. **Explicitly select system OpenGL** for the baseline graphics comparison; this avoids confusing the separate Mesa validation with the current system-ICD test:

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release -DVTK_ENABLE_MANAGED_MESA=OFF
```

Build the executable, resolve its exact PE imports, and reject all six former bundled DLL names:

```bat
cmake --build ../build/Test/vtk-visualization/Release/cmake --parallel 4
```

Run the headless VTK tests, including geometry, scenes and the supported CPU backends:

```bat
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake --output-on-failure
```

Install the executable and the staged runtime DLLs into the Release showcase directory:

```bat
cmake --install ../build/Test/vtk-visualization/Release/cmake
```

Identify the **actual** OpenGL vendor, renderer, version and loaded OpenGL runtime before evaluating performance:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --diagnose-gl --backend TBB
```

Start the interactive three-viewport VTK theater at the baseline grid resolution:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend TBB
```

## Additional Release acceptance

Validate analytical reference-sphere geometry, surface area, volume and topology without a graphics context:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify --resolution 129 --backend TBB
```

Validate the actual FlyingEdges and StreamTracer pipelines for all four generated scenes without OpenGL:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify-scenes --resolution 97 --backend TBB
```

Execute the specified scene regression alone with verbose CTest output:

```bat
ctest --test-dir ../build/Test/vtk-visualization/Release/cmake -R VTK972Scenes --output-on-failure -V
```

Create a real VTK screenshot from the interactive rendering path. This **does** require a working graphics context:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --screenshot vtk-theater.png --resolution 129 --backend TBB
```

Run the existing four-iteration CPU/VTK workload:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --stress --resolution 193 --iterations 4 --backend TBB
```

## Debug: separate package and executable

Configure Debug against the corresponding managed Debug VTK packages; do not reuse Release imports:

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Debug/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILDENGINE_CONFIGURATION=Debug -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Debug -DVTK_ENABLE_MANAGED_MESA=OFF
```

Compile and stage its Debug DLL closure:

```bat
cmake --build ../build/Test/vtk-visualization/Debug/cmake --parallel 4
```

Run the Debug headless regression suite:

```bat
ctest --test-dir ../build/Test/vtk-visualization/Debug/cmake --output-on-failure
```

Install the Debug runtime:

```bat
cmake --install ../build/Test/vtk-visualization/Debug/cmake
```

## Managed Mesa: additional explicit graphics acceptance

The source CMake option `VTK_ENABLE_MANAGED_MESA` defaults to `ON` in the current checkout; **the Release/Debug baseline commands above explicitly override it to OFF**. The managed alternative stages the exact `opengl32.dll`, `libgallium_wgl.dll`, `dxil.dll` and `vulkan-1.dll` dependencies from declared package roots. It must never be represented as successful D3D12 or Vulkan acceleration until the real GL vendor/renderer and runtime execution are verified.

Configure a separate, non-overlapping Release build tree and installation root:

```bat
cmake -S vtk-visualization -B ../build/Test/vtk-visualization/Release-Mesa/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/vtk-visualization/Release-Mesa -DVTK_ENABLE_MANAGED_MESA=ON
```

Build and verify its separate managed-Mesa PE import closure:

```bat
cmake --build ../build/Test/vtk-visualization/Release-Mesa/cmake --parallel 4
```

Install only into the separate Mesa directory:

```bat
cmake --install ../build/Test/vtk-visualization/Release-Mesa/cmake
```

Diagnose the D3D12 provider and selected Intel adapter. The actual renderer strings, not the requested adapter, determine whether the selection succeeded:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver d3d12 --gl-adapter intel
```

Repeat the diagnosis on the NVIDIA adapter:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver d3d12 --gl-adapter nvidia
```

Diagnose Zink using its currently supported automatic Vulkan-device selection (explicit Intel/NVIDIA selection is not yet wired for Zink):

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver zink --gl-adapter auto
```

The software path can be diagnosed independently; graphics performance is expected to be substantially different from GPU-backed OpenGL:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --diagnose-gl --backend TBB --gl-driver softpipe --gl-adapter auto
```

## Interactive and scientific acceptance criteria

The theater must show three synchronized VTK viewports; keys `1`–`4` must change actual sampled fields and geometry; `[`/`]` change the isovalue; `Up`/`Down` move the Cutter slice; `F` toggles stream tubes and `V` volume rendering; `F11`/`Esc` preserve the Win32 VTK context while changing fullscreen; `F1` shows help; mouse input controls the VTK camera.

`field_ms` and `filters_ms` are CPU/pipeline timings. `Render avg(64)` is the average of complete host `Render()` calls, **not** a GPU timestamp. The four fields are synthetic mathematical visualizations, not physically validated plasma, magnetic, quantum or seismic simulations. See [Description.md](Description.md) for implemented equations and evidence limits.

**Current evidence:** the 30 November producer build reached successful Release/Debug build and publication. The final consumer-smoke correction and this showcase's complete BCC64X runtime have not yet been validated on both machines. Do not report a green migration or GPU benchmark without those results.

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

### Reproducible strategy comparison

Run from the tests root after installing the managed Mesa Release build:

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --verify-scenes --resolution 129 --backend TBB --pipeline sequential
```

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --verify-scenes --resolution 129 --backend TBB --pipeline procedures
```

```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --verify-scenes --resolution 129 --backend TBB --pipeline optimized
```
```bat
..\build\Test\vtk-visualization\Release-Mesa\vtk-visualization.exe --verify-scenes --resolution 129 --backend OpenMP --pipeline optimized
```

## Measured performance evidence

[Performance.md](Performance.md) contains the full V1 headless comparison and V2 matched interactive analysis. V1: all 16 scene checks passed. V2: 94 interactive frames, 81 matched scene/phase pairs with identical reported triangle and tube-cell counts. StreamTracer mean duration fell from 410.188 to 86.478 ms (4.743×); pipeline wall time fell from 554.989 to 242.115 ms (2.292×). These are matched interactive CPU measurements, not GPU FPS.

![V1 CPU strategy benchmark](../Images/manuals/vtk-visualization/architecture/benchmark-strategies-v1.svg)

![V2 matched CPU benchmark](../Images/manuals/vtk-visualization/architecture/benchmark-matched-v2.svg)

## Command-line reference (current V2 implementation)

| Option | Values / default | Purpose |
| --- | --- | --- |
| `--resolution N` | 33–321; default 129 | Cartesian points per axis |
| `--backend NAME` | TBB (default), OpenMP, Sequential | CPU SMP backend; Sequential forces the sequential strategy |
| `--pipeline MODE` | sequential, procedures, optimized (default) | CPU execution strategy |
| `--gl-driver NAME` | d3d12 (default), zink, softpipe | Managed Mesa driver preference |
| `--gl-adapter NAME` | auto (default), intel, nvidia | D3D12 adapter preference; use auto for Zink and Softpipe |
| `--quiet` | flag | Detach interactive console, suppress routine logging and skip startup selector; diagnostics and tests retain output |
| `--verify` | flag | Headless analytical sphere verification |
| `--verify-scenes` | flag | Headless four-scene structural regression and stage timings |
| `--stress` | flag | Repeated analytical sphere workload |
| `--iterations N` | 1–100; default 4 | Number of stress iterations |
| `--diagnose-gl` | flag | Minimal actual OpenGL context diagnostic |
| `--screenshot FILE` | output filename | Render and save real PNG, then exit |

The spelling is **`--quiet`**, not `--quit`. Escape exits fullscreen first
or closes the window in windowed mode. Use the Graphics menu or G to change
the graphics provider (process restart); Pipeline changes CPU strategy
without restarting. The quiet option survives a graphics restart.

### Interactive commands (managed Mesa Release)

From the tests root, using the existing Release installation configured
with VTK_ENABLE_MANAGED_MESA=ON:

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend TBB --pipeline optimized --gl-driver d3d12 --gl-adapter nvidia --quiet
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend OpenMP --pipeline optimized --gl-driver d3d12 --gl-adapter intel
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend TBB --pipeline procedures --gl-driver zink --gl-adapter auto
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --resolution 129 --backend TBB --pipeline sequential --gl-driver softpipe --gl-adapter auto
```

### Headless V2 comparison (run serially, not concurrently)

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify-scenes --resolution 129 --backend TBB --pipeline sequential > vtk-sequential-v2.log 2>&1
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify-scenes --resolution 129 --backend TBB --pipeline procedures > vtk-procedures-v2.log 2>&1
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify-scenes --resolution 129 --backend TBB --pipeline optimized > vtk-optimized-tbb-v2.log 2>&1
```

```bat
..\build\Test\vtk-visualization\Release\vtk-visualization.exe --verify-scenes --resolution 129 --backend OpenMP --pipeline optimized > vtk-optimized-openmp-v2.log 2>&1
```

For a separate Release-Mesa installation, substitute Release-Mesa in
the executable path. See [Performance.md](Performance.md) for historical
V1 and matched V2 measured results.
