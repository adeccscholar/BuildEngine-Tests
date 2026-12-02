# Build directx-prism

Run the following commands from the root of BuildEngine-Tests in the managed C++Builder 13 BCC64X shell. No alternate compiler and no automatic system SDK/library search are used.

**Bootstrap**

```bat
cmake -P bootstrap/Bootstrap.cmake
```

**Configure Release**

```bat
cmake -S graphics/directx-prism -B ../build/Test/directx-prism/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/directx-prism/Release
```

**Compile**

```bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
```

**Run native headless CTest**

```bat
ctest --test-dir ../build/Test/directx-prism/Release/cmake --output-on-failure
```

**Install exact runtime dependency closure**

```bat
cmake --install ../build/Test/directx-prism/Release/cmake
```

**Launch the showcase**

```bat
..\build\Test\directx-prism\Release\directx-prism.exe
```

**Optional native desktop OpenGL check**

```bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --verify-gl
```

Use a separate Debug directory and configuration-specific package imports; do not mix Release and Debug artifacts. The headless test is safe without a graphics desktop, while `--verify-gl` requires an interactive OpenGL-capable Windows session.

**[not verified]** Native BCC64X compile and interactive GPU acceptance pending.

## Matched backend benchmark (Release)

Run after the pinned Vulkan Loader, Mesa Zink and showcase DLL closure are staged:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-vulkan
~~~

Benchmark OpenGL using the softpipe backend.

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=softpipe
~~~

Benchmark OpenGL using the d3d12 backend and nvidia adapter.

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=d3d12 --mesa-adapter=nvidia
~~~

Benchmark OpenGL using the zink backend and auto adapter.

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=zink --mesa-adapter=auto
~~~

The protocol fixes 640 x 360, initial shader parameters, 30 warm-up frames,
200 completed GPU draw-pass samples, and a 2400-frame cap. The final result
prints actual renderer, median and P95; caption displays average(64).
Vulkan devices are enumerated separately; a Zink PASS requires a matching
physical Vulkan GPU name in the actual Zink OpenGL renderer.

**[not verified]** Vulkan/Zink runtime and benchmark pending native BCC64X tests.


## Diagnose: Vulkan Loader startup error 126

Windows error 126 during LoadLibraryExW does **not** prove whether vulkan-1.dll
itself is missing or whether one of its PE imports cannot be resolved.
The application now checks the **exact executable directory** first and prints
its expected loader path. If the file exists but loading fails, the diagnostic
explicitly identifies the dependency-closure investigation, preserving the
actual Win32 error. No PATH, unrelated SDK or system Vulkan DLL is substituted.

Build and install the current native executable from the BuildEngine-Tests root
using the already configured Release tree. Do not run an old installed EXE
before the install step has completed:

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Verify that the installed application and its managed loader are side by side:

~~~bat
dir ..\build\Test\directx-prism\Release\directx-prism.exe
~~~

Check that vulkan-1.dll exists in the installation directory.

~~~bat
dir ..\build\Test\directx-prism\Release\vulkan-1.dll
~~~

The closure manifest is generated in the **build-tree runtime output**, not
necessarily in the installed directory; absence beside the installed EXE is
not itself a failure. For the authoritative manifest, use the location
reported by the stage target below the Release CMake build tree.

The install now validates the presence of directx-prism.exe, vulkan-1.dll,
opengl32.dll, libgallium_wgl.dll and dxil.dll in the install prefix.
If staging cannot find vulkan-1.dll in the active package, rebuild and
verify vulkan-loader@1.4.368 in BuildEngine first; never copy an arbitrary
Windows SDK or system Vulkan runtime as a workaround.

Only after installation succeeds, run:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-vulkan
~~~

**[not verified]** Requires a BCC64X Release build/install and actual
Windows Vulkan ICD execution on the development machine.


## Command-line diagnostics: the console executable

The graphical directx-prism.exe retains the Windows GUI subsystem; Windows
cmd.exe does not wait for this process as it would for a normal console
application, and its std::println output may be invisible. All verification,
probes and GPU benchmarks should use **directx-prism-cli.exe** instead.
This is a second native BCC64X console target built from the same main.cpp,
linked to the same managed DLL imports and staged runtime closure. It does
not replace the interactive showcase.

From BuildEngine-Tests root, rebuild and stage **both** targets, then install
their exact DLL closures (do not merely copy an older executable):

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

A deterministic Zink startup check waits for the process and prints its
exit code to the same command prompt:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --verify-gl --mesa-backend=zink --mesa-adapter=auto
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

For the matched Vulkan benchmark:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=zink --mesa-adapter=auto
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

The diagnostic log now records the selected Mesa backend, every essential
SDL/WGL/GLEW/ImGui startup boundary, first render/swap boundaries, the
benchmark protocol, the measured result or a native exception. The
unhandled-exception filter is installed immediately after opening the
diagnostic log, **before** driver selection and context creation. A native
fail-fast or process termination may still bypass that handler; the last
completed stage remains the principal diagnosis. The log is intentionally
truncated at the beginning of each run. Do not run simultaneous commands
in the same working directory.

**[not verified]** Native BCC64X compile and Zink/GL runtime execution
must be checked on the development machine.


## Bounded Zink diagnostics when the console appears frozen

The companion directx-prism-cli.exe now supervises its GPU checks in a separate
**native Windows child process**. The supervisor never enters SDL/WGL or Vulkan.
Every native startup checkpoint is immediately written to stderr and flushed,
while the child also writes directx-prism-diagnostic.log. The last
SHOWCASE|GL_STARTUP|...|begin message without a matching |ok identifies the
operation that is still blocked. This is diagnostic evidence, not proof of an
upstream driver defect.

Verification has a 60-second process deadline, Vulkan-only device enumeration
has 30 seconds, and the 200-sample graphics benchmark has 360 seconds to allow
the CPU Softpipe reference path. On timeout the supervisor terminates the
isolated process, records SHOWCASE|SUPERVISOR|TIMEOUT and returns exit code 124.
Launcher failures return 125. These limits bound the console test rather than
the interactive GUI. They do not replace the exact GPU timing protocol.

Run these from the BuildEngine-Tests root, after rebuilding and installing the
new CLI executable:

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Probe the GPU with the specified backend and adapter.

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-gpu --mesa-backend=zink --mesa-adapter=auto
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

The small 16 x 16 shader/readback probe is the first independent graphics
checkpoint. Only proceed to --verify-gl and --benchmark-gl when the initial
GPU probe succeeds. To inspect a currently running unmodified test, open a
second command prompt in the same tests directory and read
directx-prism-diagnostic.log without launching another instance.
Do not delete, replace or download arbitrary Vulkan driver DLLs from elsewhere.

**[not verified]** The supervised CLI and native Zink graphics context require
BCC64X Release acceptance. The prior Vulkan ICD enumeration succeeded on
Intel and NVIDIA, but no actual Zink rendering result has yet been supplied.


## Zink WGL DLL-load isolation (2026-11-28)

The previously supplied native trace stopped immediately at
SHOWCASE|GL_STARTUP|SDL_GL_LoadLibrary|begin. This establishes that SDL
has initialized successfully but does **not** distinguish a stalled PE
loader/module initializer from WGL export resolution.

For Zink only, the new preflight loads the exact application-local
vulkan-1.dll, libgallium_wgl.dll and opengl32.dll and then resolves the
WGL functions used by SDL. Each native boundary emits a flushed
SHOWCASE|WGL_DLL or SHOWCASE|WGL_EXPORT checkpoint. SDL subsequently
receives the exact preflighted application-local opengl32.dll path,
not a different copy from the package source tree. Direct3D 12 and
Softpipe source/runtime selection are unchanged. This is an isolated
loader diagnostic, not evidence of functional Zink graphics.

After syncing and building/installing the new CLI, run:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-gpu --mesa-backend=zink --mesa-adapter=auto
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

Interpret the last incomplete checkpoint:
* WGL_DLL|libgallium_wgl.dll|LoadLibraryExW|begin: blocked loading Gallium.
* WGL_DLL|opengl32.dll|LoadLibraryExW|begin: blocked loading Mesa's GL wrapper.
* WGL_EXPORT|...|begin: blocked resolving an exported WGL function.
* GL_STARTUP|SDL_GL_LoadLibrary|begin after native-preflight PASS:
  SDL's own library bookkeeping/export integration needs investigation.
The CLI parent will return 124 on its bounded child timeout.

**[not verified]** The new DLL isolation has not been run natively on BCC64X.


## Native WGL proof before another SDL Zink attempt

SDL 2.32.10's WIN_GL_LoadLibrary calls WIN_GL_InitExtensions during loading,
which itself creates a temporary Win32 window and invokes WGL functions.
The earlier test proves that Mesa and Gallium DLL loads and all WGL symbol
lookups return successfully. The first WGL context operation remains untested.

The new isolated --probe-wgl-native runs a real, SDL-independent Win32
WGL context test against the existing staged Mesa DLL pair. It traces
RegisterClassW, CreateWindowExW, GetDC, ChoosePixelFormat, SetPixelFormat,
wglCreateContext, wglMakeCurrent, glGetString, and cleanup. All steps are
flushed immediately. The existing external process supervisor limits the
probe to 60 seconds, and a timeout returns status 124.

After updating the repository and rebuilding/installing DirectX Prism:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-wgl-native --mesa-backend=zink --mesa-adapter=auto
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

If the native probe hangs at wglCreateContext or wglMakeCurrent, the blocking
operation is inside the native Mesa/Zink path, not just SDL's loader bookkeeping.
If native WGL succeeds while SDL_GL_LoadLibrary still hangs, investigate
SDL's WIN_GL_InitExtensions integration against Mesa, with no global
SDL/Toolchain change until a reproducible incompatibility is established.

**[not verified]** The native BCC64X probe has not been run on this host.

## Vulkan logical device diagnostic after native WGL hangs

Native SDL-independent WGL reached wglCreateContext successfully and blocked
at wglMakeCurrent. The SDL loader is not the initiating operation. Physical
Vulkan device enumeration succeeded for Intel 0x8086 and NVIDIA 0x10DE, but
that alone does not prove successful vkCreateDevice.

The new SDL/GL/Mesa-independent probe uses only the application-local Vulkan
loader, creates a Vulkan 1.0 instance, chooses an actual physical device by
vendor, finds a graphics queue family, calls vkCreateDevice and vkGetDeviceQueue,
then destroys the native objects. Each vendor is tested in a separate,
supervised process.

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-vulkan-device=intel
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-vulkan-device=nvidia
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

The process supervisor retains the 60-second diagnostic deadline and exit
code 124 for a timeout. Read the last SHOWCASE|VK_DEVICE|...|begin stage.
A device PASS proves basic graphics-queue initialization, not every Zink
extension requirement. Do not change the working D3D12 implementation based
on the Vulkan device inventory alone.

**[not verified]** Native BCC64X build and execution remain outstanding.

## Per-ICD Zink/WGL isolation after independent logical-device PASS

Both actual physical devices now pass the independently supervised
vkCreateDevice and vkGetDeviceQueue tests (Intel 0x8086 and NVIDIA 0x10DE).
However, the SDL-independent native Mesa Zink WGL test blocks in
wglMakeCurrent after successfully creating a WGL context. This does not
identify which Vulkan ICD Mesa chose.

The optional --zink-icd selector sets the **Vulkan Loader's documented**
VK_LOADER_DRIVERS_SELECT filter in the supervised **child process only**.
The selector currently uses common Windows ICD manifest names:
igvk64.json (Intel) and nv-vk64.json (NVIDIA). Actual installed manifest
filenames can vary. This is a diagnostic assumption, not an assertion about
the operator's Windows registry. The child immediately enumerates actual
physical Vulkan devices with the already-managed Vulkan Loader and
**rejects the test** unless every returned device is hardware from the
requested vendor. No false GPU selection PASS is emitted when a manifest
is absent or named differently.

The exact D3D12/Mesa packaging and the default Zink path remain
untouched. Test the two paths separately:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-wgl-native --mesa-backend=zink --mesa-adapter=auto --zink-icd=intel
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-wgl-native --mesa-backend=zink --mesa-adapter=auto --zink-icd=nvidia
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

The log is overwritten at every start; collect each result separately.
The supervised test returns 124 after its 60-second deadline if the
child remains blocked in native driver code. A failed ICD-selection gate
is **not** evidence that the selected hardware driver itself is broken.
If the real manifest uses another filename, the selection gate will fail,
and the operator must provide the observed manifest name before changing
the code. Do not download or substitute any driver DLL.

**[not verified]** Per-ICD Zink WGL runs require native BCC64X verification.

## Confirmed Zink native context: NVIDIA RTX 4000 Ada

Native operator verification (2026-11-28) isolates the NVIDIA Windows Vulkan
ICD (nv-vk64.json, vendor 0x10DE). Mesa Zink WGL context completed
wglMakeCurrent, glGetString, cleanup and returned 0. Actual renderer:
"zink Vulkan 1.4(NVIDIA RTX 4000 Ada Generation Laptop GPU
(NVIDIA_PROPRIETARY))", Mesa 26.2.1, OpenGL 4.6 compatibility profile.

Intel-only ICD (igvk64.json, vendor 0x8086) passed Vulkan logical-device
testing, but native Zink WGL stopped at wglMakeCurrent and was interrupted
manually. Intel Zink remains unresolved; no silent fallback to NVIDIA.

Next, from the BuildEngine-Tests root, use the same NVIDIA-only ICD.
Synchronize and rebuild/install first:

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Run the independent 16 x 16 shader/readback test:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-gpu --mesa-backend=zink --mesa-adapter=auto --zink-icd=nvidia
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

If that GPU test succeeds, continue with fixed 640 x 360 workload:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=zink --mesa-adapter=auto --zink-icd=nvidia
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Read the diagnostic log.

~~~bat
type directx-prism-diagnostic.log
~~~

Benchmark requires 30 warm-up frames and 200 completed asynchronous
GL_TIME_ELAPSED measurements, with a maximum of 2400 frames and the CLI
supervisor deadline. Output includes median and P95 GPU draw-pass durations,
not full frame times. No Vulkan performance numbers are yet verified.

## Matched five-variant benchmark suite — 2026-11-28

The current development-workstation evidence verifies a complete shader
render/readback (RGBA 64,127,191,255, zero GL errors) on Mesa Zink through the
NVIDIA RTX 4000 Ada Vulkan ICD, with a real hardware renderer match and exit
code zero. The earlier Intel-only Zink WGL test hangs at wglMakeCurrent;
successful Intel Vulkan logical-device creation does not establish Zink
rendering. Historical D3D12 timings must not be mixed into the new protocol.

The native directx-prism-cli.exe now provides a **sequential** benchmark suite.
It runs five independently supervised cases with the same fixed scene:

| Case | Mesa backend | Requested hardware path | Limit |
| --- | --- | --- | --- |
| softpipe-cpu | softpipe | CPU reference | 360 s |
| d3d12-intel | d3d12 | Intel via DXGI | 360 s |
| d3d12-nvidia | d3d12 | NVIDIA via DXGI | 360 s |
| zink-nvidia | zink | NVIDIA-only Vulkan ICD | 360 s |
| zink-intel | zink | Intel-only Vulkan ICD | 45 s |

A failed or timed-out case does **not** prevent later cases. Each trial gets
its own process, working directory, console log and flushed diagnostic log.
A Windows Job Object with kill-on-close bounds blocked native drivers.
The Zink child must validate actual vendor-filtered Vulkan physical devices
and the actual OpenGL hardware renderer, never just the requested name.

Measurement contract: identical 640 x 360 GLSL raymarcher, complexity
0.65, initial orbit 0.55, animation frozen at t=0, 30 warm-up frames
**without GPU timer queries**, then exactly 200 completed positive GPU
draw-pass GL_TIME_ELAPSED samples. VSync is requested OFF; inability to
disable it is a test failure, not a silently incomparable measurement.
The result records mean, median, P95, min/max, measured frames, elapsed wall
seconds, wall FPS and renderer. GPU pass duration does not include CPU
preparation, UI drawing or buffer presentation. Wall FPS does include those
components and must be interpreted separately from GPU-pass measurements.

Start one exploratory trial per variant from the BuildEngine-Tests directory:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-trials=1
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

For a more stable comparison, use three repetitions per variant:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-trials=3
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Output is placed in a unique UTC/PID-named directory under
benchmark-results. results.csv contains one row per trial, including failed
and timed-out runs; comparison.csv contains per-case PASS counts, median of
trial medians and median of trial P95 values. Incomplete cases contain no
fabricated aggregate. Each trial's console.log and
directx-prism-diagnostic.log remain available for inspection. Every run is
sequential; do not start a second suite concurrently.

**[not verified]** The complete five-case suite has not yet passed a native
BCC64X compile or execution. The NVIDIA Zink 16 x 16 shader/readback is
operator-verified, not a performance measurement. Intel Zink is expected
to remain a separate incomplete case until its activation hang is repaired.

## Google Benchmark 1.10.0: native hidden-context matrix

The suite now consumes the **existing BuildEngine package**
google-benchmark@1.10.0, exported as benchmark::benchmark (shared DLL).
The CLI benchmark is no longer the visual showcase loop: each trial creates a
**hidden 640x360 SDL2/WGL OpenGL context** using the same application-local
Mesa DLL and exact DirectX Prism GLSL shader. Dear ImGui and window presentation
are deliberately excluded. This removes the GUI window shown during the first
Softpipe suite attempt and avoids dependence on SDL_GL_SwapWindow/VSync.

The sequence is identical for each backend: shader compilation before timing,
30 synchronized unmeasured warm-up renders, then exactly 200 iterations in
Google Benchmark (UseRealTime). Each iteration renders the fixed shader,
calls glFinish and records actual elapsed host wall time of that synchronized
offscreen pass. The Google Benchmark JSONReporter writes
google-benchmark.json beside the trial's existing console and diagnostic logs.

GL_TIME_ELAPSED query results, where supported and available, are retained as
**separate optional GPU-pass metrics**. Softpipe may provide no GPU timer
readings; it still produces a valid synchronized wall-time result when actual
work completes. Results are never substituted with CPU timings under a
GPU metric name. The common comparative columns in results.csv and
comparison.csv now explicitly contain **wall** timings; gpu_* columns are
independent and can be absent. Old GPU timings and new synchronized wall
timings are NOT directly comparable.

The five-case suite remains sequential, process-isolated and bounded:
Softpipe, D3D12 Intel, D3D12 NVIDIA, Zink NVIDIA, Zink Intel. The currently
observed Intel Zink wglMakeCurrent hang is recorded as a separate TIMEOUT
rather than blocking other trials. Before interpreting a PASS, the requested
hardware backend must match the actual renderer, with a verified Vulkan
device when Zink is used. Each case retains its own JSON and diagnostics.

Configure/build/install from the existing native BCC64X Release build tree:

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Start with one measured trial per variant:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-trials=1
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Then run three sequential repetitions for a more stable comparison:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-trials=3
~~~

Check the exit code of the preceding command before running anything else.

~~~bat
echo ExitCode=%ERRORLEVEL%
~~~

Check benchmark-results/<UTC-run-id>/results.csv and comparison.csv and
the individual trial google-benchmark.json and diagnostic logs. Benchmark
exit status may be INCOMPLETE because of the known Intel Zink hang even if
the four other cases have valid timing evidence.

**[not verified]** The new Google Benchmark integration has not yet been
compiled or executed with native BCC64X on this workstation.

## Softpipe first-case stall: bounded and observable benchmark profiles

The initial Google Benchmark suite launched softpipe-cpu and then appeared
silent because each child writes to its own file and the parent previously
waited for 360 seconds without reading it. This is **not** evidence that
Softpipe was definitely hung: a synchronized CPU raymarch pass may be very
slow and diagnostic logs may contain the exact blocked step.

The suite now runs D3D12 Intel, D3D12 NVIDIA, Zink NVIDIA, Zink Intel and
**finally Softpipe**. Every case remains independently supervised; the parent
polls the child diagnostic file every two seconds and emits changes as
BENCH_SUITE|PROGRESS and a bounded heartbeat after ten seconds without changes.
A slow Softpipe test can no longer hide the progress of all hardware tests.

Two separate, non-interchangeable profiles now exist:
* quick (default): **160x90, 5 warm-up frames, 40 measured passes**. This
  is an initial functional/performance survey for all five backends.
* full: **640x360, 30 warm-up frames, 200 measured passes**. This is the
  original high-workload comparison and should run after the quick survey.

Within each profile, all backends use identical shader, inputs and
measurement method. Results.csv records the profile per trial and only
accepts the correct number of completed measurements. Measurements from
quick and full must **not** be compared against each other. Time limits for
the quick survey currently are 120 seconds per hardware case, 30 seconds
for the known blocking Intel Zink case, and 60 seconds for Softpipe.
A timed-out CPU case is reported as TIMEOUT, not as a zero duration.

Run one quick trial after synchronizing and rebuilding:

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Run the benchmark suite with the quick profile using 1 trial(s).

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=quick --benchmark-trials=1
~~~

Only after verifying actual quick output, run the full profile:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=full --benchmark-trials=1
~~~

The Google Benchmark hidden context now traces every warm-up frame's
begin/completion and every tenth measured frame, with an additional first
and final measurement checkpoint. CPU Softpipe does not issue GPU timer
queries; synchronized wall-time is the mandatory measurement for all cases.
No driver or shader changes were introduced for this diagnostic correction.

**[not verified]** Native BCC64X build/execution of the revised suite is
still required. The user's preceding output only proves suite launch and
Softpipe trial start.

## Quick benchmark acceptance and selected-case runs

The first native quick run completed four of five combinations. Median
synchronized wall times: Zink NVIDIA 0.097750 ms, D3D12 NVIDIA 0.106400 ms,
D3D12 Intel 0.723450 ms, Softpipe CPU 993.568150 ms. Intel Zink timed
out (exit code 124) without measurements. Softpipe did render; previous
silence was not evidence of a deadlock.

The option --benchmark-cases=all|hardware|cpu selects all five cases,
the four hardware paths, or Softpipe alone. Unselected cases are omitted
from CSV and aggregate, not marked failed. The same shader and workload
remain intact within each chosen quick or full profile.

After synchronizing, rebuilding and installing Release, repeat the
quick hardware run three times:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=quick --benchmark-trials=3 --benchmark-cases=hardware
~~~

Then run the full 640x360 hardware profile:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=full --benchmark-trials=1 --benchmark-cases=hardware
~~~

Softpipe can be measured independently:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=quick --benchmark-trials=1 --benchmark-cases=cpu
~~~

The 60-second Softpipe limit is not sufficient evidence that a full
640x360 CPU trial can finish. A timeout stays a timeout, never a speed
measurement. Intel Zink also remains a timeout until the driver path
passes. New selected-case execution is [not verified].

## Hardware measurements: repeated Quick and first Full pass

Native results (28 November 2026) under Google Benchmark's synchronized
wall-time contract:

| Case | Quick median-of-medians (3 trials) | Quick median P95 | Full median (1 trial) | Full P95 |
| --- | ---: | ---: | ---: | ---: |
| D3D12 NVIDIA | 0.089050 | 0.149100 | 0.140400 | 0.201300 |
| Zink NVIDIA | 0.112250 | 0.215100 | 0.145250 | 0.212900 |
| D3D12 Intel | 0.744000 | 0.909300 | 2.485800 | 3.461000 |
| Zink Intel | TIMEOUT (3/3) | — | TIMEOUT | — |

All durations are milliseconds. The Quick rows aggregate trial medians
at 160x90; Full records one 640x360 trial. Do not compare Quick and Full
numbers directly. The Quick NVIDIA Zink duration is 26.05% longer than
NVIDIA D3D12. Full is 3.45% longer on one trial, not a robust conclusion
about every workload. Three Intel Zink Quick attempts and its Full
attempt timed out at Mesa load; no render-time value exists.

The selectable subset --benchmark-cases=stable-hardware adds a convenient
repeatable three-case benchmark excluding the blocked Intel Zink startup.
The existing --benchmark-cases=hardware and --benchmark-cases=all still
retain that failing diagnostic case. After updating and building the CLI,
repeat Full for the three known working hardware backends:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=full --benchmark-trials=3 --benchmark-cases=stable-hardware
~~~

**Operator-verified (2026-11-28):** The stable-hardware subset selector
and its repeated Full-profile suite completed on the BCC64X workstation:
9/9 cases PASS, exit 0. The same command above remains the reproducible
acceptance invocation. See the repeated Full results below.

## Accepted three-trial Full-profile benchmark

The operator ran the `stable-hardware` subset with Full 640x360
workloads, 30 warm-up frames and 200 synchronized render measurements
per trial. All three backends completed all three trials successfully.

| Backend | Trial median durations (ms) | Median of medians (ms) | Trial P95 durations (ms) | Median of P95s (ms) |
| --- | --- | ---: | --- | ---: |
| D3D12 Intel | 2.223200, 2.069500, 1.931600 | 2.069500 | 4.155600, 2.292100, 2.138900 | 2.292100 |
| D3D12 NVIDIA | 0.152850, 0.134650, 0.131450 | 0.134650 | 0.202000, 0.183000, 0.167600 | 0.183000 |
| Zink NVIDIA | 0.164500, 0.162400, 0.170800 | 0.164500 | 0.227600, 0.231800, 0.226700 | 0.227600 |

Suite: `BENCH_SUITE|RESULT|PASS|cases=stable-hardware|profile=full`;
output: `benchmark-results/20261128T204826Z-26268`.
For this Full-profile shader workload, Zink NVIDIA's median-of-medians
wall duration is 22.17% higher than D3D12 NVIDIA. These are synchronized
render wall-times, not GPU-only timings or a general API speed ranking.
Intel Zink was excluded only from this known-stable subset and remains
an independently unresolved start timeout.

## Vulkan Zink capability diagnostics, 28 November 2026

This capability probe is optional and runs only on a GPU desktop. It is not
called by the BuildEngine package build, installation, publication or smoke.
The production Windows Server 2025 VM builds all Mesa Gallium backends
without requiring Intel/NVIDIA hardware, Vulkan ICDs or GPU features.

After rebuilding the development workstation CLI, run independently:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-zink-capabilities=intel
~~~

Probe Zink capabilities on the nvidia adapter.

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-zink-capabilities=nvidia
~~~

The existing CLI supervisor bounds each probe to 60 seconds. It records
device/vendor identities, the complete advertised Vulkan device extension
inventory, core/extended feature bits, selected limits, formats and explicit
native API checkpoints. Individual missing candidates are UNSUPPORTED,
missing matching GPU is UNAVAILABLE, and a completed inventory is INVENTORIED.
These are **diagnostic subsets**, not Mesa's complete upstream Zink profile:
a completed inventory cannot be treated as a blanket Zink compatibility
PASS. Do not infer Intel Zink support from an API version or vkCreateDevice.
This source change is [not verified] until native BCC64X execution.

## Interactive Softpipe GUI regression (2026-11-28)

The non-benchmark Softpipe executable now uses a separately owned shared
SDL/WGL context dispatched by the managed oneTBB package. Its preview is
160x90 pixels, not the Full benchmark's 640x360 fixed workload. The SDL
event thread keeps the control panel available and initially displays a
preparation status. Clicking **Verify DirectXMath** displays numerical
PASS/FAIL feedback and records `SHOWCASE|GUI_MATH` in
`directx-prism-diagnostic.log`.

Build and install the edited Release project with the exact managed package
dependencies:

~~~bat
cmake -S graphics/directx-prism -B ../build/Test/directx-prism/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/directx-prism/Release
~~~

Build the configured targets.

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
~~~

Run the selected CTest checks and report failures.

~~~bat
ctest --test-dir ../build/Test/directx-prism/Release/cmake --output-on-failure
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Start the application using the softpipe backend.

~~~bat
..\build\Test\directx-prism\Release\directx-prism.exe --mesa-backend=softpipe
~~~

Visual desktop acceptance must confirm: the controls appear before the first
software ray-marching frame, the worker produces a visibly nonblack shared
texture, F1/F11/backend selection and Verify DirectXMath remain functional,
the rolling average advances from completed samples only, and closing or
switching the backend leaves no running worker. Compare the GUI behavior
with the already accepted independent CLI Full benchmark, which has not been
changed by this GUI-only adaptation.

**[not verified]** The new multi-context interactive path has not yet
been compiled or visually accepted with BCC64X.

## Benchmark raw evidence and external analysis (2026-11-28)

A new suite run now preserves the individual Google Benchmark samples
**after**, rather than inside, its timed loop. Each trial folder includes:

| Evidence | Content |
| --- | --- |
| `google-benchmark.json` | Native Google Benchmark 1.10.0 JSON report |
| `google-benchmark-framework.log` | Framework diagnostics |
| `wall-samples.csv` | Every synchronized render wall duration, indexed by iteration |
| `gpu-samples.csv` | Each available asynchronous GL timer result, indexed independently |
| `directx-prism-diagnostic.log` | Renderer identity, stages and native check results |
| `console.log` | Original supervised process output |

The run root's `results.csv` now links to both raw sample files alongside
its per-trial statistics, and `comparison.csv` retains the grouped
median-of-medians and P95 summary. Asynchronous GPU and wall samples must
**not** be assumed to share an iteration index. A missing GPU timer value
must not be replaced by a wall sample.

Example (from the tests repository root):

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=full --benchmark-trials=3 --benchmark-cases=stable-hardware
~~~

**[not verified]** The new CSV raw-sample export requires a new native BCC64X
run. Earlier output folders are not retroactively populated.
