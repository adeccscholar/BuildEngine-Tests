# GeoSpatial Density Observatory — Build and acceptance

## Runtime closure fix after the initial Windows build

The previous GeoSpatial project used the legacy common-output
`adecc_stage_runtime` integration for three targets. That wrote DLLs for
unrelated applications into the same `Release/cmake` directory. When
the active catalog changed, older `libz.dll` or
`libtbb12.dll` files could conflict with current packages at
staging time. The original source also resolved TBB after Skia,
which could leave an older imported TBB target in a reused
CMake configuration.

The project now resolves the exact active **oneTBB 2023.2.0**
package **before Skia**, and all four executables use the
isolated `RUNTIME_CLOSURE` contract from
`cmake/BuildEngineTests.cmake` and its recursive PE
import scanner. Each executable stages to its own
`Release/cmake/runtime/<target>/` directory. The
benchmark and asynchronous headless test declare only
oneTBB/OpenMP. The Skia 2D viewer declares Skia and
its imaging roots. The Mesa 3D viewer declares
SDL2/ImGui/GLEW/OpenGL/Vulkan/DirectX/DXIL roots.
**DLL collision and managed-source hash checks remain
active**; no global silent overwrite or PATH lookup is
introduced.

After updating main, rerun the complete **one-line
configure command** below to refresh imported TBB
targets and regenerate staging. The build must no
longer report links against
`onetbb/2023.1.0`, and must not stage DLLs directly
into the common CMake directory. An old shared
`Release/cmake/libz.dll` may remain from the previous
staging approach, but is no longer a selected
runtime-staging source or target destination.

**[not verified]** Corrected source and CMake
contract are committed; this does not assert a
completed native BCC64X build.

## Managed toolchain and separation of duties

Use the BuildEngine-provisioned **BCC64X/Clang 20.1.7**,
**CMake/Ninja**, and exclusively managed shared DLL packages.
The original **Win32/Skia 2D viewer** and numerical benchmark
continue to exist. Only the Mesa/SDL2 **3D terrain**
viewer has been redesigned with official Dear ImGui.

From `D:\local\embarcadero\test_v3\tests`:

~~~bat
cmake -S geospatial-skia -B ../build/Test/geospatial-skia/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/geospatial-skia/Release
~~~

Build the configured targets.

~~~bat
cmake --build ../build/Test/geospatial-skia/Release/cmake --parallel 4
~~~

Run the selected CTest checks and report failures.

~~~bat
ctest --test-dir ../build/Test/geospatial-skia/Release/cmake --output-on-failure
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/geospatial-skia/Release/cmake
~~~

The first new CTest requires **no external dataset and
no graphics desktop**. It uses an explicitly synthetic,
deterministic 48,000-point, five-cluster input and
verifies identical serial/OpenMP Gaussian heights,
valid unit normals, a 256 × 192 mesh and real
oneTBB asynchronous snapshot publication. Required
diagnostic prefixes:

~~~text
SHOWCASE|CHECK|geo-synthetic-serial|PASS
SHOWCASE|CHECK|geo-async-openmp|PASS
SHOWCASE|RESULT|PASS
~~~

These are **expected**, not asserted results. The
existing geospatial_benchmark still requires an
operator-supplied flat or hierarchical CompareTest
address dataset; it does not invent input files.
Running `ctest -N` shows which tests were registered.

## Launch the redesigned 3D terrain

~~~bat
..\build\Test\geospatial-skia\Release\geospatial_terrain.exe --mesa-backend=d3d12 --mesa-adapter=nvidia
~~~

Start the application using the d3d12 backend and intel adapter.

~~~bat
..\build\Test\geospatial-skia\Release\geospatial_terrain.exe --mesa-backend=d3d12 --mesa-adapter=intel
~~~

Start the application using the zink backend.

~~~bat
..\build\Test\geospatial-skia\Release\geospatial_terrain.exe --mesa-backend=zink
~~~

Start the application using the softpipe backend.

~~~bat
..\build\Test\geospatial-skia\Release\geospatial_terrain.exe --mesa-backend=softpipe
~~~

Starting without a data path shows the conspicuously
labeled synthetic demonstration, **not** an address
distribution or measured geographic height. A real
flat CSV input may be passed after the backend arguments
or loaded through **Open address file**.
**Open hierarchy** selects the root directory of
genuine CompareTest street data. The renderer
never downloads geographic records.

For genuine input, launch for example:

~~~bat
..\build\Test\geospatial-skia\Release\geospatial_terrain.exe --mesa-backend=d3d12 --mesa-adapter=nvidia D:\path\to\input.dat
~~~

The path above is a placeholder, not a claimed
existing file; replace it with an actual accessible
local dataset.

### Visual interaction and verification matrix

| Feature | Expected observation |
| --- | --- |
| Three-stroke menu | Right sidebar hides/restores; the 3D viewport expands |
| Input provenance | Synthetic demo is clearly labeled; loading real file changes the label and totals |
| Left-drag in image | Rotates terrain yaw/pitch without affecting UI sliders |
| Right-drag in image | Pans camera |
| Mouse wheel | Zooms only inside the actual 3D viewport |
| Gaussian sigma | Rebuilds actual geospatial density and alters rendered hills |
| Compute method | Serial/oneTBB/OpenMP are selectable and produce the same density |
| Visual height | Changes shader height only, not CPU density normalization |
| Iso-density contours | Real GLSL lines follow the normalized density field, without CPU reprocessing |
| Palette | Changes colors without modifying input counts |
| Light and fog | Changes directional shading, haze and exposure only |
| Wireframe | Shows actual 97,410 triangle edges |
| Native GPU scaling | D3D12/Zink render at 100%, 150%, 200% of the DPI-adjusted viewport, 4096 max per axis |
| Softpipe | Renders a genuine at-most-320×180 preview while preserving full CPU data resolution |
| Timer | Caption/sidepanel report completed OpenGL GPU-pass rolling mean separately from CPU Gaussian time |
| F1/F11 | Native About and fullscreen |
| Shutdown | No outstanding oneTBB worker may outlive UI/data state |

**The separate original Skia viewer remains unchanged:**

~~~bat
..\build\Test\geospatial-skia\Release\geospatial_viewer.exe
~~~

Its controls remain Ctrl+O for flat input, Ctrl+D for
hierarchical street input, 1/2/3 for points/density/relief,
S/T/P for serial/TBB/OpenMP, wheel for pointer-centered zoom,
left-drag for pan, and 0 to reset. The classic
`geospatial_benchmark.exe` continues to validate
real input externally.

### Acceptance and hardware integrity

Confirm the sidebar's actual `GL_RENDERER`
string: requesting NVIDIA/D3D12 or Zink does not
prove an accelerated device was created. Intel Zink
may still have a device-startup problem, as separately
observed in DirectX Prism. If measuring performance,
compare equal vertex counts, framebuffer dimensions,
smoothing sigma, selected driver and visual effects.
The software preview and supersampled hardware paths
have **different pixel workloads**.

**[not verified]** New code and CMake definitions
have been committed but native BCC64X compilation,
headless CTest and real desktop GPU image remain
to be checked on the development workstation.

## Acceptance of luminous rendering (29 November 2026)

Verify that positive-density peaks extend upward in the chosen camera view;
the real input-point sampling follows the fitted local projection; the world
floor grid lies below the density surface; and toggling each effect does not
rebuild the oneTBB/OpenMP numerical field. Bloom adds a separate GPU pass and
must be evaluated in comparable pass timings. On Softpipe bloom defaults to
off, so an image comparison with D3D12 is not performance-equivalent.

Run the existing one-line configure, build, CTest and install commands above,
then inspect the native desktop with the active GL_RENDERER string and a
captured screenshot. Do not infer frame correctness from a successful compile.
No win32 SDK fallback, NuGet or external SDK copies are permitted.

