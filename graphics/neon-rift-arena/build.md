# Neon Rift Arena — BCC64X / Direct3D 12 build

From `D:/local/embarcadero/test_v3/tests`:

```bat
cmake -S graphics/neon-rift-arena -B ../build/Test/neon-rift-arena/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/neon-rift-arena/Release
```

Build the configured targets.

```bat
cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
```

Run the selected CTest checks and report failures.

```bat
ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake --output-on-failure
```

Install the executables and their managed runtime dependencies.

```bat
cmake --install ../build/Test/neon-rift-arena/Release/cmake
```

Start the application.

```bat
..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe
```

Run the command-line verification.

```bat
..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify
```

The build creates a native BCC64X `neon-rift-shader-compiler` that
uses the same `IDxcCompiler3` COM API pattern as the existing
`graphics/dxc-shader-foundry`. The helper is staged with its exact PE
runtime closure and loads the managed `dxc@1.9.2609` `dxcompiler.dll`
from its isolated executable directory. A single compiler invocation
produces `rift.vs.dxil` and `rift.ps.dxil`. Neither `dxc.exe` nor any
unmanaged compiler/SDK/PATH fallback is used.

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
```

Build the configured targets.

```bat
cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
```

Run the selected CTest checks and report failures.

```bat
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

## DXIL validator is not a mandatory DXC tool-runtime seed (29 November 2026)

A subsequent build failed at `StageRuntimeClosure.cmake:111` because
`dxil.dll` was declared as an unconditional dynamic seed, while no
matching DLL was found in the active package runtime roots. The
BuildEngine catalog declares the standalone validator under
`dxil-validator/1.9.2609/bin/Win64x/{Configuration}/dxil.dll`;
this package is deliberately distinct from the DXC compiler.

The version-bound DXC loader patch explicitly loads
`dxcompiler.dll` next to `dxc.exe`. The Neon Rift tool-runtime
configuration now requires only this dynamic compiler module, in
addition to any actual recursive PE imports and the declared BCC64X
runtime DLLs. It does **not** silently remove required imports:
if the actual compiler binary or its dependency closure imports
`dxil.dll`, the existing PE resolver still attempts to resolve it
and reports a missing import when unavailable.

A missing optional validator package artifact is therefore no
longer confused with a required loader dependency. This is limited
to the DXC *build-tool* staging; other graphics applications may
still require a separate DXIL validator runtime.

**[not verified]** Successful native DXC invocation and Shader Model 6
compilation remain subject to the next BCC64X build.

## SPIRV-Tools-opt missing from the tool runtime (29 November 2026)

The next native stage reported a real transitive PE import:
`dxcompiler.dll -> libSPIRV-Tools-opt.dll`. Examination of the active
BuildEngine catalog found an independent root cause: the `dxc@1.9.2609`
library opening line contains **literal backslash-n separators** followed
by the three dependency tags for `dxil-validator`, `spirv-headers`,
and `spirv-tools`. The old `adecc_package_dependency_roots()` CMake
implementation inspected at most one tag per physical line, silently
losing those dependencies.

The shared test integration now extracts and processes **each tag on
each catalog line** in document order, retains active-version checking
and continues to exclude superseded package versions. With this
correction, the DXC tool-runtime roots include `spirv-tools@2026.4`,
whose managed dynamic installation is the permitted source of
`libSPIRV-Tools-opt.dll`. The existing PE closure still determines
the exact set of files copied; package roots alone do not request
full-package staging. No SDK fallback or manually copied DLL was added.

The catalog source itself remains unchanged. Its embedded literal
backslash-n characters should be corrected independently by the
BuildEngine-Admin owner when project-file changes are authorized.

**[not verified]** Correct transitive roots and native DLL staging still
require CMake configure and BCC64X execution on the development host.

## Native IDxcCompiler3 compilation path (29 November 2026)

After the managed PE closure completed with five DLLs, the legacy
`dxc.exe` process still printed
`dxcompiler.dll failed to load (HRESULT=0x8007007E, Win32=126)`.
This is a Windows runtime-load failure, not evidence of invalid HLSL.
The specific loader dependency was not identified by the error alone.

The earlier approach introduced an unnecessary second command-line DXC
loader, even though `graphics/dxc-shader-foundry` already implements
`DxcCreateInstance`, `IDxcCompiler3::Compile`,
`IDxcResult::GetStatus` and extraction of `DXC_OUT_OBJECT`.
Neon Rift now uses that proven *source-level COM API pattern* in the
dedicated `neon-rift-shader-compiler` native C++23 target. It compiles
both `VSMain/vs_6_0` and `PSMain/ps_6_0` from the same original HLSL
source and writes the exact generated DXIL files.

This helper receives its own isolated BuildEngine PE runtime closure via
`adecc_test_install(... RUNTIME_CLOSURE ...)`. It explicitly loads
`dxcompiler.dll` **beside its staged executable**, using
`LoadLibraryExW` and `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`. COM interfaces use RAII
`unique_ptr` releasers and do not require ATL/WRL/TAEF. The helper
never starts `dxc.exe`, searches PATH, or selects another SDK.

The HLSL build now depends on the helper executable and its staged
runtime target. A failed DLL load emits a `SHOWCASE|CHECK|dxc-loader|FAIL`
record containing the exact staged DLL path and Win32 error.

This replaces the prior tool-staging workflow; the old documentation
describing `tools/dxc/dxc.exe` is retained above only as incident
history. The real native D3D12 renderer and its HLSL entry points are
unchanged.

**[not verified]** The newly built helper, DXC compilation and final
D3D12 rendering still require BCC64X/Windows execution. The existing
DXC Shader Foundry is evidence for the API approach, not proof that the
new target has already passed.

## DXGI SDK header correction (29 November 2026)

The managed DXC COM stage successfully compiled both shaders:
`VSMain/vs_6_0` produced 3,048 bytes and `PSMain/ps_6_0` produced
10,440 bytes. Subsequent BCC64X compilation failed because
`<directx/dxgi1_6.h>` does not exist in the managed
`directx-headers@1.619.1/include` namespace.

The D3D12 interfaces remain included from
`<directx/d3d12.h>` in the pinned BuildEngine package.
DXGI interfaces now use `<dxgi1_4.h>` from the
Embarcadero-managed SDK include path already supplied by the
BCC64X toolchain. The application uses `IDXGIFactory4`,
`IDXGISwapChain3` and DXGI 1.4-compatible flip swapchain APIs,
so no DXGI 1.6 header is necessary. No Windows Kits, Visual Studio,
PATH lookup or copied SDK headers are introduced.

**[not verified]** Header availability and subsequent native BCC64X
compilation still require execution on the target host.

## Installed executable does not open (29 November 2026)

The development-host build now compiles and installs, but the interactive
executable was reported not to start. No native failure code or runtime
diagnostic was supplied, so the exact original startup failure remains
**[not verified]**.

Review of the source exposed a concrete D3D12 graphics-pipeline defect:
the zero-initialized render-target blend descriptors contained invalid
D3D12 enum values, even though blending was disabled. The graphics PSO
now explicitly sets valid ONE/ZERO/ADD blend defaults, a valid logic
operation and well-defined depth/stencil comparators and operations.

Startup diagnostics now report Win32 window initialization, system
D3D12/DXGI loading, factory, device, queue, swapchain, root signature,
DXIL file sizes, PSO, fence and first completed frame. On each GUI
launch (or --verify-gpu launch) they replace the file next to that
specific running executable:

neon-rift-arena-diagnostic.log

Both successful stages and HRESULT failures are logged. Early
Windows-loader failures before entry to the process cannot be
diagnosed from inside the program.

### Rebuild and validate installed binaries

From D:/local/embarcadero/test_v3/tests:

    git pull --ff-only
    cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
    cmake --install ../build/Test/neon-rift-arena/Release/cmake
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-gpu
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe
    type ..\build\Test\neon-rift-arena\Release\neon-rift-arena-diagnostic.log

--verify checks compiled DXIL file availability.
--verify-gpu exercises the same native D3D12 device, graphics PSO
and first-frame initialization as the GUI. The GPU probe needs an
interactive Windows desktop with a working GPU driver; do not
enable it in default headless server CTest. The file next to the
installed executable is the correct log, not the copy inside the
CMake runtime target directory.

If the diagnostic file contains SHOWCASE|RESULT|FAIL, the preceding
SHOWCASE|PHASE and the HRESULT/Win32 fields distinguish the failed
stage. If the file is not created, investigate PE loader/import
closure and exact installation path before guessing about DXIL or
GPU support.

**[not verified]** The fixed PSO and startup diagnostic instrumentation
still require native BCC64X compilation and interactive GPU acceptance.

## GUI entry point corrected after successful native GPU probe

The installed CLI checks passed with actual native outputs:
`--verify`: VS 3048 bytes, PS 10440 bytes; and
`--verify-gpu`: D3D12 device, PSO, swapchain and first frame PASS.

However launching the GUI executable returned immediately, and the
diagnostic file still contained only the preceding GPU probe run.
The source had two executable entry points in one translation unit:
`main()` always selected the CLI-only argument parser and returned 2
for no arguments, while the interactive path was in `wWinMain()`.
BCC64X builds the GUI using the same `main()` Windows-subsystem
startup convention already used by DirectX Prism and DXC Shader
Foundry. As a result no GUI diagnostic start marker was emitted.

The GUI implementation was moved to `RunInteractive(HINSTANCE)`.
A single `main()` now dispatches at compile time: the GUI target calls
`RunInteractive(GetModuleHandleW(nullptr))`, while the console
target receives the explicit `ADECC_NEON_RIFT_CLI=1` definition and
continues to support `--verify` and `--verify-gpu`.
The native D3D12 renderer and compiled shader objects are unchanged.

This modification changes the CMake target's compile definitions.
**Run the original one-line configure command again** after pulling,
then build, install and launch the GUI. The new GUI launch should
write `SHOWCASE|PHASE|register-Win32-window` to the installed
`neon-rift-arena-diagnostic.log`, followed by D3D12 initialization.

**[not verified]** A native rebuild and interactive launch of the
corrected GUI still require the development workstation.

## NVIDIA selection and Jolt physics (29 November 2026)

Native D3D12 adapter selection has three modes:
`--adapter=auto` (default, prefer NVIDIA then other hardware),
`--adapter=nvidia` (vendor 0x10DE only), and
`--adapter=intel` (vendor 0x8086 only).
The selected adapter name, vendor and device identifiers appear in
the executable-local diagnostic file under `SHOWCASE|GPU|adapter=`.

The existing BCC64X shared-library contract is reused from
`neon-physics-arena`: Jolt 5.7 headers, matching JPH ABI definitions,
the exact Release/Debug import library and shared Jolt DLL, and
the BuildEngine PE runtime closure. No extra SDKs or static Jolt
library are allowed.

Run the following from the tests root, after updating and configuring:

    git pull --ff-only
    cmake -S graphics/neon-rift-arena -B ../build/Test/neon-rift-arena/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/neon-rift-arena/Release
    cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
    ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake --output-on-failure
    cmake --install ../build/Test/neon-rift-arena/Release/cmake
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-physics
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-gpu --adapter=nvidia
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe --adapter=nvidia

`NeonRiftPhysics` is a headless fixed-step Jolt solver test,
exercising twelve bodies, 360 simulation ticks, finite positions,
movement and a radial impulse. It does not need a graphics desktop.
`--verify-gpu` validates the actual selected adapter and renders
a real frame with the Jolt body transform constants.

Interactive left click picks the physical spherical collision volume
and launches an outward Jolt impulse as well as the visible HLSL
shockwave. F1, F11, Space and energy Up/Down remain available.
Graphics performance is the rolling **wall-clock** frame average;
it is not misrepresented as a calibrated GPU timestamp.

**[not verified]** Confirm native build/CTest, install, live picking,
colliding objects, vendor ID and stable simulation on the hardware.

## Physics and camera acceptance (29 November 2026)

After updating `main`, rebuild and run the existing native tests:

    git pull --ff-only
    cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
    ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake --output-on-failure
    cmake --install ../build/Test/neon-rift-arena/Release/cmake
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-physics
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-gpu --adapter=nvidia
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe --adapter=nvidia

The physics regression exercises projected picking with a rotated,
zoomed-out camera, confirms a direct impulse larger than the total
area shock, verifies 360 120-Hz fixed updates, finite positions and
bounded final orbits. This is not a visual collision acceptance test.

Manually verify:
1. Left-click directly on a rendered satellite: it receives a
   conspicuous directed kick; surrounding spheres receive a smaller
   outward wave. The log records a non-negative `selected`,
   `direct`, `wave` and `affected` count.
2. Click empty space: `selected=-1`, `direct=0`, and nearby bodies
   receive only the small area impulse.
3. When real Jolt spheres collide, orange contact highlights are
   tied to actual `OnContactAdded` callbacks, not a screen-space
   approximation. Check `SHOWCASE|CONTACT|Jolt` in the log.
4. Observe that bodies return toward the center after strong hits;
   they are not silently deleted or teleported.
5. Drag left to orbit, drag right to pan, roll mouse wheel to zoom,
   and press C to restore the camera. Confirm clicking stays accurate
   after each adjustment and F11 fullscreen or window resize.

GPU root constants now use all 64 available 32-bit slots, so
additional uniforms require a constant buffer rather than more root
constants. This is a documented interface constraint, not a tuning
recommendation.

**[not verified]** The newly integrated camera, contact events,
root-constant layout and native DXGI resize have not yet undergone
the next BCC64X/GPU acceptance run.

## Orbital dynamics regression (29 November 2026)

The physics verification now runs 240 fixed steps before applying
a camera-projected direct hit, then 120 steps for immediate response
and **960 additional steps (8 seconds)** for orbital recovery.
It checks finite state, actual movement, direct-hit dominance,
intermediate containment and a recovered annulus. All final
satellites must lie between radii 0.95 and 2.3 local units,
with height within 0.55 units from the simulation plane.
The CLI prints `orbit_min`, `orbit_max`, `recovered`,
`direct`, `wave`, `picked` and `affected` metrics.

From the tests directory:

    git pull --ff-only
    cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
    ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake -R NeonRiftPhysics --output-on-failure -V
    cmake --install ../build/Test/neon-rift-arena/Release/cmake
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-physics
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe --adapter=nvidia

Visual acceptance: the satellites should keep circulating with
visible gaps instead of collecting at the center; a selected
satellite should be kicked noticeably off its track before
gradually returning; satellite/satellite and satellite/core
contacts should bounce and produce genuine Jolt contact flashes.
The orbital controller restores energy deliberately, so this
is not a closed, conservative astrophysical simulation.

**[not verified]** Rebuild and execution on BCC64X have not yet run
for this revision.


## Optional sound effects: build and acceptance (29 November 2026)

The implementation reuses BuildEngine miniaudio 0.11.26 from
graphics/pulse-engine. One translation unit contains the miniaudio
implementation, with decoding and encoding features disabled.
The program links the existing Win32 winmm, ole32 and comctl32
libraries. No SDK download, codec, external DLL or sound asset
is introduced.

From D:/local/embarcadero/test_v3/tests:

    git pull --ff-only
    cmake -S graphics/neon-rift-arena -B ../build/Test/neon-rift-arena/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/neon-rift-arena/Release
    cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
    ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake -R NeonRiftAudio --output-on-failure -V
    cmake --install ../build/Test/neon-rift-arena/Release/cmake
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-audio
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe --adapter=nvidia

The native CLI prints SHOWCASE|CHECK|miniaudio-offline-pcm and
SHOWCASE|RESULT records. The headless test does not initialize
any audio output device, preserving production-server compatibility.

Interactive acceptance requires selecting Neon, Arcade and Cinematic
from the sound dropdown and hearing distinct effects on direct impacts,
shockwave events and real Jolt collisions. Adjust the 0-100 master
volume slider and select Off to confirm immediate mute and device
shutdown. Missing audio hardware must not prevent GPU rendering.

**[not verified]** Device playback, GUI control layout and BCC64X
compilation remain subject to native testing.


## Toolbar controls and live GPU switching (29 November 2026)

Revised GUI geometry reserves a 90-pixel native Win32 control bar
above the dedicated Direct3D 12 viewport HWND. This addresses the
previous controls being hidden by fullscreen swapchain Present.
The current GPU dropdown lists actual DXGI hardware adapters by
name and uses a hardware adapter LUID on selection; the audio
dropdown offers Off, Neon, Arcade, Cinematic and has a 0-100
master-volume slider immediately to its right.

The GPU device can be changed while the simulation runs:
D3D12 resources are released and recreated for the new adapter.
An unsuccessful replacement restores the previous adapter, returns
the visible selection to its prior value and logs the failure.
Physics and audio continue independently; the frame-average
benchmark resets after each switch. The original launch
`--adapter=nvidia` and `--adapter=intel` remain supported.

A CLI diagnostic enumerates actual non-software DXGI adapters
without creating a gaming graphics pipeline:

    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-adapters

From D:/local/embarcadero/test_v3/tests, rebuild and inspect:

    git pull --ff-only
    cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
    cmake --install ../build/Test/neon-rift-arena/Release/cmake
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-adapters
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify-audio
    ..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe --adapter=nvidia

The GUI must visibly show Graphics (first row), Sound and Volume
(second row), while 3D content appears only below the toolbar.
Select NVIDIA and Intel devices in turn, confirm the adapter
identity in `neon-rift-arena-diagnostic.log` and the GPU-specific
frame benchmark reset, then switch sound between profiles and Off.
Resize and press F11, verify all controls remain visible, and
use the mouse on the lower viewport to check picking after resize.
When a requested adapter is unsupported, verify restoration rather
than process termination.

**[not verified]** Windows BCC64X compilation and interactive
desktop validation remain outstanding for this revision.
