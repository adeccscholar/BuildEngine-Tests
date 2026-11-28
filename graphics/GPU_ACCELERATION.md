# OpenGL acceleration and graphics-card evidence

[TOC|Content]

## Architectural distinction

OpenGL and DirectX are not interchangeable APIs. The existing OpenGL showcases use an SDL2/WGL context created with the exact managed Mesa `opengl32.dll` and `libgallium_wgl.dll`. The current experiment requests Mesa's Gallium `d3d12` driver, which can translate an OpenGL workload to the native D3D12 graphics API when that driver is present and functioning. This is **not** achieved automatically by installing DirectX-Headers, DirectXMath, DirectXMesh, DXC or DirectXTK12. Hardware acceleration can only be claimed when the actual GL renderer and measured work confirm it.

A second, genuinely native Direct3D 12 project is an independent milestone. It must create a D3D12 device, command queue, pipeline and swap chain, with its own DXIL shader and GPU timing. The new Shader Foundry compiles DXIL but deliberately does **not** claim that the resulting DXIL was executed through OpenGL.

## Baseline and comparison

1. Use the **same exact BuildEngine package revisions**, scene, frame dimensions, output resolution, animation parameters and graphics card for every comparison.
2. Record Windows version, GPU name, physical adapter, `GL_VENDOR`, `GL_RENDERER`, `GL_VERSION`, Gallium driver request and Mesa build.
3. Run the proven `softpipe` baseline. Record a warm-up and at least 200 rendered passes, including median and 95th-percentile GPU pass duration where timer queries are supported.
4. Run the experimental `d3d12` path *only* when the managed Mesa Gallium D3D12 driver and its installed runtime closure are available. A D3D12 request is not evidence of successful hardware selection.
5. Reject or label any software-renderer fallback; compare actual measured GPU pass times instead of SDL frame presentation rates alone. CPU frame processing, shader compilation, uploads and GPU work are separate costs.
6. Compare Intel and NVIDIA adapters only when the system actually provides the respective devices. Report unsupported drivers or GPU features without silently falling back and calling them successes.

## Independent executable benchmark

The new DirectX Prism program uses a nonblocking OpenGL timer query. It exposes `--verify` for headless DirectXMath checks, `--verify-gl` for a real OpenGL context, and `--benchmark-gl` for a warm-up followed by a timed series of native rendered frames. The latter reports actual renderer, sample count, median GPU duration and p95. Asynchronous GPU queries are sampled only when a completed query is available.

The first reference command, from BuildEngine-Tests root (run after staging the managed DLL closure):

```bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=softpipe
```

Attempt acceleration through the managed Mesa D3D12 backend, without falsely treating a request as GPU evidence:

```bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=d3d12 --mesa-adapter=nvidia
```

A second physical machine or Intel device uses `--mesa-adapter=intel`; do not force a GPU that does not exist. The application rejects an obvious software-only GL renderer when the D3D12 path was requested.

## Existing applications

Tensor Nebula already supports `--mesa-backend=softpipe|d3d12|zink`, `--mesa-adapter=auto|intel|nvidia`, a separate real `--verify-gl`, and actual `GL_VENDOR/GL_RENDERER` reporting. Its CPU xtensor simulation is deliberately independent of OpenGL visualization. No existing Tensor Nebula code or its numerical algorithm was changed to add the new laboratories.

The new measurements in DirectX Prism are a reference instrument for the same Mesa driver selection principle. They must not be presented as speed measurements of Tensor Nebula, OpenCV, CGAL, ImGui or other showcases. These other applications now contain common GPU timer instrumentation and backend selectors, but their new native UI/runtime modifications still require independent BCC64X verification.

## Verifiability

DirectX Prism's Intel UHD and NVIDIA RTX 4000 Ada D3D12 shader paths are now **operator-verified on BCC64X**, with successful 30-frame checks and numeric GPU-pass benchmarks. The other showcases' new UI integrations require independent native execution and remain [not verified]. A full library FSM run and native visual acceptance are separate evidence.

## Operator-verified Intel versus NVIDIA D3D12 reference — 2026-11-28

The missing managed `DXIL.dll` validator and Mesa's native DXGI adapter-name selection were corrected without MSVC, external SDK DLL copies or static products. DirectX Prism's minimal shader pixel readback, full 30-frame verification and benchmark all passed on Intel UHD Graphics and on NVIDIA RTX 4000 Ada Generation Laptop GPU.

| Adapter | OpenGL | Samples | GPU median | GPU P95 | Benchmark |
| --- | --- | ---: | ---: | ---: | --- |
| Intel UHD Graphics | Mesa D3D12 / GL 4.1 | 105 | 5.062 ms | 5.524 ms | PASS |
| NVIDIA RTX 4000 Ada Laptop | Mesa D3D12 / GL 4.6 | 210 | 0.157 ms | 0.162 ms | PASS |

The NVIDIA-to-Intel **GPU-pass duration ratio** is **32.24× by median** and **34.10× by P95**. Timings come from two actual operator-provided native logs and are specific to this DirectX Prism GPU workload. They are not overall FPS, CPU acceleration or cross-API comparisons; sample counts and device characteristics differ. GPU probes also confirmed the requested DXGI device name matched the actual Mesa renderer.

### Vulkan / Zink is a separate unverified configuration

Mesa Zink translates OpenGL to Vulkan and can use the NVIDIA Vulkan ICD. The updated Mesa 26.2.1 source contract requests `-Dgallium-drivers=softpipe,d3d12,zink`, using the new pinned `vulkan-loader@1.4.368` package; the Mesa Vulkan ICD driver list remains empty because NVIDIA supplies its own device ICD. Native compilation, the actual Vulkan device, GPU shader correctness and benchmark are **[not verified]**. There is no measured Vulkan/Zink benchmark for this workstation. The existing D3D12 results must never be presented as Vulkan performance.

## UI backend selectors and caption timing

The new shared driver/adapter controls are installed in DirectX Prism, Tensor Nebula, DXC Shader Foundry and Navigation Reactor using Dear ImGui, and in OpenGL SDL2 Earth, OpenMP Galaxy and GeoSpatial Terrain using native Win32 dropdowns hosted by their SDL2 windows. A backend change creates a new process before GL context initialization; it does not hot-swap a live Mesa/WGL context. The active renderer identity and most recently completed asynchronous GPU-pass query are independent evidence. Full SDL frame time and CPU simulation time are separate measurements. The Mesa 26.2.1 source contract now requests Softpipe, D3D12 and Zink with the pinned Vulkan Loader 1.4.368; a functional Zink/Vulkan backend and its performance are not verified until a native build, actual renderer check and GPU pass benchmark succeed.

VTK's system-OpenGL build is not automatically interchangeable with the managed Mesa runtime. Switching VTK's GL provider requires a separate package and native acceptance matrix before it can be represented as a working dropdown option.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.

## Fixed-workload Vulkan/Zink comparison — 2026-11-28

DirectX Prism now benchmarks the same 640 x 360 GLSL raymarcher across Softpipe,
Mesa D3D12 and Mesa Zink (OpenGL translated to Vulkan). Benchmark parameters
are frozen: phase=0, complexity=0.65, initial orbit, 30 warm-up frames and
200 completed asynchronous GL_TIME_ELAPSED samples. A 2400-frame upper bound
turns missing measurements into an explicit failure. Final median and P95
are distinct from the live rolling mean over the latest 64 completed passes.

The new --probe-vulkan checks the application-local, pinned Vulkan Loader and
enumerates Vulkan ICD physical devices, names, vendor/device IDs and API versions.
Finding a GPU in the device list is not sufficient proof of Zink acceleration.
A Zink benchmark additionally requires an actual non-software GL renderer
reporting Zink and matching the name of one enumerated physical Vulkan GPU.
D3D12's DXGI adapter-name selection is not used for Vulkan.

Run the following after the managed package closure is staged:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --probe-vulkan
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=softpipe
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=d3d12 --mesa-adapter=nvidia
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-gl --mesa-backend=zink --mesa-adapter=auto
~~~

The pre-existing Intel/NVIDIA results use an earlier sampling protocol and
must not be compared directly with this new fixed-workload protocol.
A Vulkan device inventory is not a Vulkan render-time benchmark.

**[not verified]** The new Zink path and native BCC64X benchmark still require
a desktop run on the actual machine. No Vulkan timings are claimed.


## Diagnostic console runner (post-probe correction)

DirectX Prism now builds two executables from the **same C++ sources**:
the Windows GUI application for interactive use, and the
directx-prism-cli.exe console application for probes and benchmarks.
The latter blocks the calling command interpreter, returns a visible exit
code, and writes std::println messages to the command prompt. Both use
identical pinned Mesa, Vulkan, ImGui and toolchain DLL closures.

Zink startup has detailed checkpoints for SDL initialization, managed Mesa
library loading, GL context creation, GLEW and official ImGui initialization,
followed by frame draw and swap phases. This exposes the last completed
native operation if Zink fails before rendering. An early Windows exception
filter records normal unhandled structured exceptions but cannot guarantee
capture of all driver failures or deliberate fail-fast termination.

Use directx-prism-cli.exe --verify-gl before running
directx-prism-cli.exe --benchmark-gl, and inspect
directx-prism-diagnostic.log if either fails. A successful Vulkan physical
device inventory is not evidence that the Zink graphics pipeline is working.
**[not verified]** Native Zink pipeline and GPU performance remain pending.


### Bounded diagnostic execution for Zink startup

A Vulkan loader and ICD inventory can succeed while Mesa Zink's OpenGL context
blocks during SDL/WGL creation or GPU command submission. The diagnostic CLI
now runs graphics verification in an isolated child process, streams flushed
SHOWCASE checkpoints, and terminates a stalled child with exit code 124.
The parent performs no GL work. The implementation uses native Win32 process
handles and waits, not std::thread, std::async, external scripting or an SDK
driver substitution. The GUI showcase is unchanged.

The first recommended Zink graphics test is --probe-gpu on
directx-prism-cli.exe: a real 16 x 16 GLSL draw/readback with detailed
context and GPU synchronization checkpoints. A failure in the context cannot
be fixed by changing GPU benchmark statistics. Read the last incomplete
SHOWCASE|GL_STARTUP / SHOWCASE|PROBE step from the diagnostic log.
**[not verified]** These changes have not been run on the target Windows host.


### Mesa Zink WGL load boundary

The first operator Zink GPU-probe trace ends at SDL_GL_LoadLibrary, before
window and GL context creation. A scoped Zink-only native loader preflight
now distinguishes loading libgallium_wgl.dll, loading opengl32.dll and
resolving SDL's WGL exports. The staged application-local files are used
and retained until the SDL GL context has been destroyed. Existing D3D12
and Softpipe paths remain unchanged. Zink remains [not verified] until
native execution confirms the exact blocking module and first GPU pass.


### Native WGL boundary isolation

SDL 2.32.10 performs WIN_GL_InitExtensions inside SDL_GL_LoadLibrary, before
returning. Thus success of LoadLibraryExW and GetProcAddress is not sufficient
to rule out a blocked WGL context operation. DirectX Prism now provides a
separately supervised --probe-wgl-native mode. It loads only exact managed
local Mesa/Vulkan runtimes and performs native context creation, activation
and GL_RENDERER interrogation without SDL or ImGui. Each native boundary
has a flushed begin/ok checkpoint. Run this before repeating a full Zink
benchmark; no Vulkan performance claims follow from the device inventory
alone. Native acceptance remains [not verified].

### Confirmed native WGL blocker and independent ICD verification

The latest native WGL probe completed context creation and blocked at
wglMakeCurrent. SDL and ImGui were absent. This rules out the SDL loader
as the direct origin. BuildEngine-Tests now provides supervised native
Vulkan 1.0 logical-device probes for the Intel and NVIDIA devices, without
using Mesa, SDL, GL, external Vulkan SDK binaries, or PATH fallback.
Run --probe-vulkan-device=intel and --probe-vulkan-device=nvidia in
separate CLI processes before investigating Vulkan ICD/Gallium integration.
Physical-device enumeration success alone does not establish vkCreateDevice.
Native logical-device results are [not verified].

### Verified Vulkan ICD creation versus blocked Zink activation

The development machine completed vkCreateDevice, vkGetDeviceQueue and
native cleanup for both Intel RaptorLake-S (vendor 0x8086) and NVIDIA
RTX 4000 Ada (vendor 0x10DE), each returning process status 0.
The subsequent SDL-independent native WGL test still hangs at
wglMakeCurrent, after successful Mesa DLL loading and wglCreateContext.

To disambiguate Mesa's automatic Vulkan ICD choice, the supervised native
Zink test now accepts --zink-icd=intel or --zink-icd=nvidia. It uses
VK_LOADER_DRIVERS_SELECT (no D3D12 adapter override) with common Windows
manifest names and then **validates the actual enumerated vendor IDs**.
The guessed manifest names must not be presented as operator-confirmed;
an unsuccessful selection gate invalidates that vendor-specific test.
No new GPU-performance measurements or fixes to Mesa itself are claimed.
Native results [not verified].

### Native ICD-isolated Zink results (2026-11-28)

Operator logs confirm Vulkan logical-device and graphics-queue creation
for Intel RaptorLake-S (0x8086) and NVIDIA RTX 4000 Ada (0x10DE).
The Vulkan loader's vendor-filtered selection was verified against actual
physical devices.

NVIDIA ICD (nv-vk64.json): Mesa 26.2.1 Zink creates, makes current,
identifies and releases an OpenGL context. Actual renderer:
zink Vulkan 1.4(NVIDIA RTX 4000 Ada Generation Laptop GPU
(NVIDIA_PROPRIETARY)), OpenGL 4.6 compatibility profile; exit status 0.

Intel ICD (igvk64.json): native wglCreateContext succeeds but
wglMakeCurrent stalls; the operator interrupts the test. There is no
verified Intel Zink context, shader draw or benchmark. Investigate
independently without modifying known-good NVIDIA or D3D12 paths.

Next NVIDIA-only acceptance: --probe-gpu (16x16 GLSL shader and readback),
then fixed 200-sample --benchmark-gl, both with --zink-icd=nvidia.
GPU probe now checks the actual Zink renderer against a real Vulkan
physical hardware device name. The full GPU benchmark is [not verified].

### Reproducible five-variant comparison suite (2026-11-28)

The latest operator log verifies shader execution and RGBA8 readback on
Zink/Vulkan NVIDIA RTX 4000 Ada: pixel 64,127,191,255, GL errors all zero,
physical hardware renderer match and exit status 0. This validates the
render path, **not** its speed. Intel Zink still blocks on native
wglMakeCurrent under Intel-only ICD selection.

A native CLI benchmark-suite mode runs Softpipe CPU, D3D12 Intel/NVIDIA,
Zink NVIDIA and Zink Intel sequentially, in independently bounded Windows
processes. Every combination uses the exact same 640x360 GLSL scene and
frozen input, 30 unmeasured warm-up frames followed by 200 completed
GL_TIME_ELAPSED samples. Results include mean, median, P95, minimum,
maximum and separately labeled wall FPS. The suite writes per-run evidence
to unique directories and produces results.csv and comparison.csv.
Only actual successful complete trials contribute aggregates. Timing
windows deliberately exclude shader compilation and prewarming.
VSync must be disabled or the comparison rejects the run.

Start with --benchmark-suite --benchmark-trials=1, then run three trials
per case for a more stable comparison. Existing historical timings remain
historical and cannot be compared quantitatively with the new protocol.
Native suite compilation and full output remain [not verified].

### Google Benchmark and GPU timer separation (2026-11-28)

Google Benchmark 1.10.0 was already a managed, shared BCC64X BuildEngine
package, complete with installed CMake target benchmark::benchmark. The
DirectX Prism CLI now consumes it for the five-backend comparison. Benchmark
runs use a hidden SDL2/WGL context, the original 640x360 GLSL shader, and no
ImGui/presentation. This resolves the earlier accidental GUI window in the
Softpipe suite and removes VSync as a source of frame pacing.

For each backend, 30 untimed draws are synchronized before the 200
Google Benchmark real-time iterations. Each iteration records the actual
wall time of a GPU/CPU-completed offscreen render (glFinish). Google
Benchmark writes JSON results, while the suite retains per-case CSV and
diagnostics. GPU GL_TIME_ELAPSED results are optional **separate** columns.
If Softpipe does not expose a usable GPU timer, its real synchronized wall
measurements still provide a legitimate CPU reference. Historical GPU-pass
figures cannot be compared directly with this new wall-time metric.

**[not verified]** BCC64X native build and execution of the adapted CLI
require operator acceptance before publishing a quantitative speedup.

### Benchmark execution visibility and workload profiles

The operator's first Google Benchmark suite stopped visibly at
BENCH_SUITE|START|case=softpipe-cpu. The prior process supervisor redirected
all child diagnostics into a file and did not report progress for up to six
minutes; no actual driver blockage is established by that one line.

To avoid hiding the remaining hardware results, cases now execute D3D12
Intel/NVIDIA, Zink NVIDIA/Intel, and Softpipe CPU last. The parent polls the
active child diagnostic log every two seconds and reports the last stage,
while timeouts remain per case.

Use --benchmark-profile=quick (default, 160x90, five warm-up and 40 measured
synchronized passes) for a first comparable survey; use
--benchmark-profile=full (640x360, 30 warm-up and 200 measured passes)
for the original workload. Profiles are distinct experimental workloads:
do not compare durations between them. Softpipe's GPU timer queries are
disabled in this framework; wall durations remain actual synchronized
renderpass measurements. Results.csv and comparison.csv record the profile.
Both new profiles require native validation [not verified].

### First verified Google Benchmark quick run — 2026-11-28

The operator's completed quick profile (160x90, 5 warm-up frames,
40 synchronized wall-time measurements per successful case) produced:

| Case | Median wall ms | P95 wall ms | Result |
| --- | ---: | ---: | --- |
| Zink NVIDIA | 0.097750 | 0.149400 | PASS |
| D3D12 NVIDIA | 0.106400 | 0.186600 | PASS |
| D3D12 Intel | 0.723450 | 0.892600 | PASS |
| Softpipe CPU | 993.568150 | 2900.069900 | PASS |
| Zink Intel | unavailable | unavailable | TIMEOUT 124 |

Zink NVIDIA's median was 8.13% lower than D3D12 NVIDIA in this one quick
trial. This is not yet a statistically established improvement. Softpipe
completed: its slow rendering, not a confirmed deadlock, explains the
previously silent execution. Intel Zink timed out after 30 seconds at
SHOWCASE|GOOGLE_BENCHMARK|mesa-load|begin. No Intel Zink timing exists.

The suite now additionally accepts --benchmark-cases=all|hardware|cpu.
Unselected cases do not enter results or comparisons. This allows
hardware-only full-profile runs without delaying on costly CPU Softpipe.
Run quick hardware at three trials and full hardware at one trial:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=quick --benchmark-trials=3 --benchmark-cases=hardware
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=full --benchmark-trials=1 --benchmark-cases=hardware
~~~

Do not compare quick synchronized wall-time measurements with earlier
640x360 GPU-timer durations. Quick results are operator-verified; the new
selection filter and future full-profile results remain [not verified].

### Repeated Quick measurements and first Full hardware run (2026-11-28)

Operator-supplied native Google Benchmark results from the same development
machine confirm the following **synchronized wall-time** measurements.
All numbers below are in milliseconds; Quick and Full have different workload
sizes and must not be compared against each other as a single benchmark.

| Case | Quick trial medians (3 independent trials) | Median of medians | Median trial P95 |
| --- | --- | ---: | ---: |
| D3D12 NVIDIA | 0.095250, 0.088200, 0.089050 | 0.089050 | 0.149100 |
| Zink NVIDIA | 0.101150, 0.117400, 0.112250 | 0.112250 | 0.215100 |
| D3D12 Intel | 0.638700, 0.754950, 0.744000 | 0.744000 | 0.909300 |
| Zink Intel | timeout, timeout, timeout | unavailable | unavailable |

Quick profile: 160 x 90, five warm-up frames and 40 measured iterations
per trial. Three separate NVIDIA D3D12 trials have lower median durations
than all three NVIDIA Zink trials. The median-of-medians D3D12 advantage
corresponds to 20.67% shorter time versus Zink, equivalently Zink takes
26.05% longer than D3D12. This is a repeated observation within this
workload, not a universal GPU or Vulkan performance statement. The
median trial P95 for Zink is 44.27% higher than D3D12.

First Full profile (640 x 360, 30 warm-up and 200 measured iterations):
D3D12 NVIDIA median 0.140400 / P95 0.201300; Zink NVIDIA median
0.145250 / P95 0.212900; D3D12 Intel median 2.485800 / P95 3.461000.
NVIDIA Zink thus takes 3.45% longer than NVIDIA D3D12 in this one
full-profile trial. More full trials are needed to judge repeatability.

Intel Zink consistently timed out at the managed Mesa load boundary,
after 30 seconds for each Quick attempt and the Full attempt. This is a
driver/backend startup issue, not a measured rendering time. Softpipe
was not included in the new selected hardware runs; retain its earlier
Quick 993.568150 ms median separately.

The suite adds --benchmark-cases=stable-hardware, selecting only D3D12
Intel, D3D12 NVIDIA and Zink NVIDIA. It intentionally excludes the
reproducibly hanging Intel Zink path without claiming that path passed
or removing it from the full diagnostic hardware selection.

To obtain repeated Full comparisons without three known Intel Zink
timeouts, use:

~~~bat
..\build\Test\directx-prism\Release\directx-prism-cli.exe --benchmark-suite --benchmark-profile=full --benchmark-trials=3 --benchmark-cases=stable-hardware
~~~

Three trial medians are descriptive evidence, not a formal confidence
interval. Run order and thermal / power-state effects may influence a
small difference; additional interleaved trials could improve confidence.

**Operator-verified (2026-11-28):** The stable-hardware selector completed
the repeated Full-profile suite successfully, as recorded below.

### Repeated Full-profile stable-hardware acceptance (2026-11-28)

The operator completed the native BCC64X DirectX Prism CLI suite with
`--benchmark-profile=full --benchmark-trials=3 --benchmark-cases=stable-hardware`.
All nine independently supervised cases returned **PASS, exit 0**;
the aggregate result was `BENCH_SUITE|RESULT|PASS`. The suite used the
640x360 Full workload with 30 warm-up frames and 200 synchronized render
measurements per trial. The output folder reported by the native run is
`benchmark-results/20261128T204826Z-26268` (relative to the tests root).

| Backend | Full trial median wall ms (1 / 2 / 3) | Median of trial medians ms | Full trial P95 wall ms (1 / 2 / 3) | Median of trial P95s ms | Result |
| --- | --- | ---: | --- | ---: | --- |
| D3D12 Intel | 2.223200 / 2.069500 / 1.931600 | 2.069500 | 4.155600 / 2.292100 / 2.138900 | 2.292100 | PASS 3/3 |
| D3D12 NVIDIA | 0.152850 / 0.134650 / 0.131450 | 0.134650 | 0.202000 / 0.183000 / 0.167600 | 0.183000 | PASS 3/3 |
| Zink NVIDIA | 0.164500 / 0.162400 / 0.170800 | 0.164500 | 0.227600 / 0.231800 / 0.226700 | 0.227600 | PASS 3/3 |

For this Full workload, NVIDIA Zink's median-of-medians synchronized
wall duration is 22.17% higher than NVIDIA D3D12 (0.164500 versus
0.134650 ms); conversely D3D12's duration is 18.15% lower than Zink's.
The median of trial P95 values is 24.37% higher for Zink NVIDIA than
for D3D12 NVIDIA. On the same workload, Intel D3D12's median-of-medians
duration is 15.37 times the NVIDIA D3D12 duration. These are measured
workload-specific wall timings, **not** GPU-only timer readings, universal
API rankings, cross-profile results, or proof of improved UI responsiveness.
The suite executes backends sequentially rather than interleaving them,
so thermal/power-state and ordering effects remain possible. The
D3D12 Intel first-trial P95 (4.155600 ms) illustrates tail variation.
Intel Zink is excluded by the explicitly requested stable-hardware
selection and remains unresolved; it was not counted as PASS.

### GPU-independent BuildEngine and optional Zink capability diagnostics

BuildEngine must compile/install/publish Mesa 26.2.1 with
softpipe,d3d12,zink even on a virtual Windows Server without any physical
GPU or Vulkan ICD. Its package ABI smoke is now hardware-independent.

An optional DirectX Prism CLI inventory supports the
--probe-zink-capabilities=intel and --probe-zink-capabilities=nvidia arguments.
Each runs in an independently bounded process and reports device extensions,
features, limits, formats and precise Vulkan API checkpoints. Missing
features do not block the BuildEngine. The capability subset is not a
complete Zink requirements profile; native results remain [not verified].

### Softpipe interactive responsiveness versus benchmark throughput

An observed DirectX Prism interactive Softpipe window showed a fully black
client area with `GPU pass 10528.868 ms` in the native caption. Source
inspection established that the original code submitted a full-window,
expensive ray-marched render on the same thread that later processed SDL
events and presented ImGui draw data. Thus having a completed GL timer
sample did not establish that an ImGui frame had reached the display.

DirectX Prism now isolates the *interactive* Softpipe ray-marching task in
a shared SDL/WGL context scheduled by **oneTBB**, with a 160x90 software
preview and an immediate ImGui preparation display. The fixed Quick/Full
benchmark remains untouched; the interactive preview is a different
workload and cannot be compared directly with the reference benchmark
numbers.

**[not verified]** Real BCC64X compilation, first-frame image visibility,
native SDL/WGL context sharing and UI responsiveness remain subject to a
visual workstation acceptance test.

### Raw Google Benchmark evidence for subsequent statistical analysis

Future DirectX Prism CLI benchmark suite runs write `wall-samples.csv`
(ordered synchronized render durations, milliseconds) and
`gpu-samples.csv` (completed asynchronous GL timer samples, milliseconds)
**within each isolated trial directory**. The suite's `results.csv`
provides relative links to the files and to `google-benchmark.json`.
The run-level `comparison.csv` still records per-backend medians
aggregated across trials.

These raw values permit distributions, outlier investigations, time-order
drift and bootstrap confidence intervals in an independent analysis
application. They do not, by themselves, establish statistical significance
between hardware APIs, because thermal and power-state drift and sequential
backend run ordering remain possible confounders.

**[not verified]** The new CSV exports are committed but await a BCC64X
trial and inspection of the generated evidence files.

DXC Shader Foundry now shares DirectX Prism's **interactive-only**
oneTBB-backed Softpipe preview architecture. Its DXIL compiler test and
the original headless GPU path remain independent and unchanged.
Native GUI acceptance is outstanding.
