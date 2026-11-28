# DirectX Prism — The Geometry of Light

[TOC|Content]

## Experience

A luminous, endlessly moving toroidal cathedral rises out of a spectral star field. Change the radial rib density and orbit angle; observe the real OpenGL framebuffer and deferred GPU timings while the underlying camera transformation is independently checked with Microsoft DirectXMath 3.21.

This is **a native OpenGL visual laboratory** with DirectXMath CPU-side mathematics, not a Direct3D 12 swap-chain or an HLSL application. The renderer can request Mesa Gallium `softpipe` or `d3d12` at process start. A requested backend is not proof of GPU hardware use: the actual `GL_RENDERER` and measured times must be recorded. The D3D12 Gallium backend has passed native device-specific verification on Intel UHD Graphics and NVIDIA RTX 4000 Ada; testing other drivers and host machines remains necessary.

## What the visualization is intended to show

The central exhibit is **Living Geometry**: a continuously animated, luminous
three-dimensional torus resembling a circular architectural structure. The ring
has small sinusoidal ribs rather than a perfectly smooth surface. Its contours
and apparent orientation change with the animation phase and the interactive
orbit control. The ring is surrounded by spectral halo effects and small,
procedurally generated star-like highlights on a predominantly dark
blue-black background. This is a procedural scene, not a loaded mesh, image,
video, or native Direct3D 12 draw.

The original GLSL 3.30 fragment shader implements the entire visual scene.
It performs signed-distance-field (SDF) **ray marching** independently for
each pixel and uses up to **75 distance steps** per ray. An early hit occurs
when the absolute surface distance falls below `0.006`; rays also stop beyond
a travel distance of `12.0`. The camera begins at `(0, 0, 4.8)`.
The torus has a major radius of `1.5` and a tube radius of `0.22`. The
wave displacement has amplitude `0.065`; its angular frequency is selected
by `9 + floor(uComplexity * 9)`, with an additional time-dependent phase.

For a point \(\mathbf p=(x,y,z)\) in the transformed model coordinates,
the signed-distance approximation is:

\[
d(\mathbf p,t) =
\sqrt{\left(\sqrt{x^2+y^2}-1.5\right)^2+z^2}-0.22
+0.065\sin\left((9+\lfloor 9c\rfloor)
\,\operatorname{atan2}(y,x)+0.55t\right),
\]

where \(c=\texttt{uComplexity}\) and \(t=\texttt{uTime}\).
The shader additionally rotates the sample position as the scene evolves.
This expression is a signed-distance **approximation** after modulation,
so the sphere-tracing step is conservatively scaled rather than treated as
an exact distance everywhere.

### Visible effects and how they are produced

| Visual feature | Implemented shader operation | What to look for |
| --- | --- | --- |
| Torus and ribs | Distance to a torus plus a sinusoidal angular displacement | A circular 3D structure with a corrugated surface |
| Animated orientation | Rotations of sampled 3D points and orbit phase | The apparent ring geometry changes over time or when the orbit control moves |
| Surface shading | Finite-difference SDF normal and directional diffuse lighting | Lit and shaded regions that reveal the three-dimensional form |
| Spectral coloration | Three phase-shifted cosine channels in `spectrum()` | Cyan, blue, violet and warm color transitions rather than a flat material |
| Glow | Distance-dependent exponential halo accumulated along the ray | Colored light surrounding the torus edges and nearby space |
| Star-like points | Deterministic pseudo-random pattern in screen-space coordinates | Sparse bright points in the dark background |
| Final tone mapping | `1 - exp(-1.3 * color)` followed by a power curve | Bright accents without a uniformly saturated white image |

The halo is an **artistic screen-space accumulation** along ray-marching
samples, not a physically simulated participating medium. The star pattern
is likewise procedural and does not correspond to an astronomical dataset.

### Expected result and visual acceptance

When the interactive renderer works, the **GPU Scene** pane should display
the colored, illuminated torus and its surrounding spectral field against
the dark background. The separate left-hand ImGui pane should display
the controls, actual renderer identity, and measured GL-pass duration.
Changing **Lattice complexity** changes the rib structure; changing
**DirectXMath orbit** alters the orientation parameter; **Animated light
field** enables or pauses time-dependent scene animation.

A completely black client area is **not** the intended output. In the
reported pre-fix Softpipe run the title displayed
`GPU pass 10528.868 ms` (approximately 10.53 seconds) while the window
remained black. Source inspection found that the expensive full-resolution
software ray marcher ran synchronously on the thread that also processed SDL
events and submitted ImGui's draw data: a completed OpenGL time query did
not prove that a window frame had actually been presented. The newly
separated oneTBB/SDL-WGL Softpipe preview path described below is intended
to address this; its first visible frame and UI responsiveness remain
**[not verified]** until a new native visual test.

### What this image does and does not validate

DirectXMath provides CPU-side vector and matrix operations, including the
interactive orbit transformation. The button **Verify DirectXMath** checks
a 90-degree Z-axis rotation of `(2, 0, 0)`, its inverse round-trip, and the
64-sample rolling-average/reset bookkeeping. It does **not** draw the torus,
test a GPU, execute HLSL, or validate a Direct3D 12 swap chain.

The visualization itself is drawn through **OpenGL 3.3** using the same
GLSL shader for each selected managed Mesa backend: `softpipe` executes
software rendering on the CPU, `d3d12` translates through Direct3D 12, and
`zink` translates OpenGL through Vulkan. Backend selection is not proof
of hardware acceleration: the actual `GL_RENDERER`, a completed image and
comparable timings provide that evidence. The **interactive Softpipe
160 x 90 preview** deliberately uses a smaller workload than the fixed
**640 x 360 Full benchmark**; their absolute durations are not comparable.

## Computation and real GPU rendering

The headless check calls `XMMatrixRotationZ`, `XMVector3TransformCoord`, `XMMatrixInverse` and `XMStoreFloat3` from the installed DirectXMath package, verifying a quarter-turn and inverse roundtrip. It never passes only a header-presence check.

The interactive orbit angle is transformed by a genuine DirectXMath matrix before it is used as the GLSL camera parameter. The animated GPU scene uses an independently authored GLSL 330 ray-marching shader. It samples a signed-distance model of a modulated torus:

\[
d(\mathbf p) = \sqrt{\left(\sqrt{x^2+y^2}-R\right)^2+z^2}-r
 + a\sin(n\operatorname{atan2}(y,x)+\omega t).
\]

Lighting, normals and spatial glow are calculated per fragment on the real OpenGL backend. The GPU timer is obtained with a nonblocking `GL_TIME_ELAPSED` query. Each measurement reflects a completed pass; it is **not** a claim of GPU-versus-CPU speedup without matched reference runs.

```mermaid
flowchart LR
  A[DirectXMath native SIMD transforms] --> B[Headless rotation / inverse evidence]
  C[User orbit and complexity] --> D[Original GLSL 3.3 signed-distance raymarcher]
  D --> E[Managed Mesa OpenGL FBO]
  E --> F[Official ImGui OpenGL3 backend]
  E --> G[Asynchronous GPU timer query]
  H[Selected Gallium backend] --> I[Actual GL renderer and driver]
  I --> G
```

## Interactive controls

`F1` displays the shared About dialog; `F11` reversibly toggles fullscreen. The left control panel adjusts torus complexity, orbit angle and animation. A **Verify DirectXMath** button runs the native numerical checks. The right panel shows the live shader composition.

## Evidence and constraints

`--verify` is headless and validates DirectXMath. `--verify-gl` opens a real desktop GL context and validates completion of GPU frames and a timer result. The `--benchmark-gl` mode records a warm-up followed by GPU-timer samples, reporting median and p95; it is the reproducible performance reference for later acceleration experiments. The current default interactive run requests `d3d12`; `softpipe` remains an explicitly selectable CPU reference. `--mesa-backend=d3d12 --mesa-adapter=nvidia` (or `intel`) requests the experimental Gallium GPU route. The actual renderer must be inspected before claiming hardware execution.

The native C++Builder 13 BCC64X GPU test and benchmark are **verified for the operator-tested Intel UHD and NVIDIA RTX 4000 Ada adapters**. Zink/Vulkan remains [not verified].

[Build commands](build.md) · [Microsoft integration retrospective](/news/2026-11-28/) · [Showcase gallery](/showcases/)

## Verified GPU acceleration and adapter selection — 28 November 2026

DirectX Prism has now passed **both** the full 30-frame OpenGL/ImGui/WGL verification and the shader benchmark on the developer workstation, using Mesa 26.2.1 over D3D12 and a managed `dxil-validator@1.9.2609`. Intel UHD Graphics exposed OpenGL 4.1 / GLSL 4.10; NVIDIA RTX 4000 Ada Generation Laptop GPU exposed OpenGL 4.6 / GLSL 4.60. The GPU was selected by the actual DXGI adapter name and independently confirmed by `GL_RENDERER`.

| Measured result | Intel UHD Graphics | NVIDIA RTX 4000 Ada Laptop GPU |
| --- | ---: | ---: |
| 30-frame OpenGL verification | PASS | PASS |
| Benchmark samples | 105 | 210 |
| Median completed GPU pass | 5.062 ms | 0.157 ms |
| P95 completed GPU pass | 5.524 ms | 0.162 ms |
| Benchmark exit code | 0 | 0 |

NVIDIA's median shader-pass duration is **32.24× shorter**, and its P95 duration **34.10× shorter**, for these two observed runs. These are OpenGL timer-query GPU durations for this scene, not full frame times, and the sample counts differ. They do not establish CPU speedup or a Vulkan performance result. The diagnostic journey also established why the explicit DLL closure matters: Mesa's first shader synchronization failed until the official `DXIL.dll` validator was included; the first-adapter DXGI behavior then required a version-pinned Mesa adapter-selection patch.

The interface now exposes the requested backend and adapter separately from the *actual* renderer; the native window title displays the live GPU pass and, in benchmark mode, the running median, P95 and sample count. Switching Gallium drivers must restart the executable before SDL/WGL context creation. `zink` denotes the OpenGL-to-Vulkan Gallium path, **not a completed Vulkan benchmark**: the previous verified Mesa build contained `softpipe,d3d12` only; Zink is now requested by a new unverified build contract, so Zink cannot be claimed as supported without rebuilding and validating that package.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.

## Fixed Zink/Vulkan benchmarking (2026-11-28)

The updated benchmark renders a fixed 640 x 360 scene with 30 warm-up frames,
then collects 200 completed nonblocking OpenGL time-elapsed queries.
The median and P95 use only actual completed samples; the UI caption keeps
the separate rolling arithmetic average of the latest 64 GPU passes.

The --probe-vulkan mode loads the staged application-local vulkan-1.dll and
enumerates actual Vulkan ICD devices and hardware types. During Zink rendering,
the actual GL renderer must report Zink and match an enumerated physical Vulkan
GPU. This is OpenGL translated through Vulkan, not a native Vulkan renderer.
No Vulkan timing can be inferred from the existing D3D12 numbers.

See the separate comparison protocol in the parent GPU_ACCELERATION.md.

**[not verified]** Native Zink execution and benchmark evidence pending.


## Visible diagnostic console application

The Windows GUI showcase remains directx-prism.exe. Command-line GPU
verification and benchmark runs use the companion directx-prism-cli.exe,
compiled from the **same main.cpp**, linked to the same BuildEngine managed
packages. It gives cmd.exe synchronous completion, visible
SHOWCASE|CHECK / SHOWCASE|RESULT messages and a process exit code.
The detailed diagnostic log traces the SDL/Mesa/WGL/GLEW/ImGui start sequence,
render, swap, Vulkan device discovery and completed benchmarks.

See the current one-line commands in build.md. Vulkan/Zink native shader
execution remains [not verified] until an actual GPU run succeeds.

## Native Zink evidence: NVIDIA and Intel ICD isolation (2026-11-28)

Operator-provided actual Windows runs now prove that both Intel RaptorLake-S
and NVIDIA RTX 4000 Ada ICDs create Vulkan logical devices and graphics
queues. With VK_LOADER_DRIVERS_SELECT filtering, both expose exactly their
requested hardware GPU (vendor IDs 0x8086 and 0x10DE).

The native, SDL-independent Mesa Zink WGL context tests differ:

* NVIDIA: wglMakeCurrent, glGetString and context cleanup all PASS;
  the actual renderer reports
  "zink Vulkan 1.4(NVIDIA RTX 4000 Ada Generation Laptop GPU
  (NVIDIA_PROPRIETARY))", OpenGL 4.6 compatibility profile, Mesa 26.2.1;
  exit code 0.
* Intel: with verified Intel-only ICD selection, the last event is
  wglMakeCurrent|begin and the operator manually interrupts the process.
  No Intel Zink rendering result or process error code was produced.

These are native OpenGL context results, not GPU draw/readback or a
completed GPU timing benchmark. The Intel-specific hang is not evidence of a
generic Intel Vulkan logical-device failure. Use NVIDIA ICD for the next
GPU draw/readback and matched benchmark; investigate Intel's Mesa/Zink
WGL initialization independently.

The GPU probe now validates a hardware Vulkan device name against the
actual GL_RENDERER before it can report a Zink PASS, as the full-scene
benchmark already does. The benchmark remains [not verified] until
native 200-sample GPU timing completes.

## Common-scene benchmark matrix

DirectX Prism now supports a reproducible benchmark matrix: Softpipe CPU,
Mesa D3D12 Intel, Mesa D3D12 NVIDIA, Mesa Zink NVIDIA and Mesa Zink Intel.
The five variants are tested with separate native Windows processes, DLL
closures, ICD isolation where applicable, fixed input shader and identical
GPU-pass measurement rules. A blocked GPU test is bounded and retained
as TIMEOUT, never substituted with the measurement from another GPU.

Every trial produces an individual diagnostic log and a CSV row. The
comparison report combines only complete measured runs. The currently
confirmed Zink NVIDIA shader/readback is PASS, whereas a Zink 200-sample
performance result is still [not verified]. See build.md for the CLI.

## Google Benchmark on the installed graphics stack

The benchmark harness now uses the already managed Google Benchmark 1.10.0
shared library for 200 fixed offscreen render iterations and JSON reporting.
A hidden SDL2/WGL context replaces the visible ImGui showcase during
performance measurement. The original DirectX Prism shader and workload
remain identical for Softpipe CPU, Mesa D3D12 Intel/NVIDIA, and Mesa Zink
Intel/NVIDIA. Each trial has independent synchronized wall-duration metrics
and optional GL_TIME_ELAPSED GPU-pass values. A missing GPU query result
does not invalidate the legitimate CPU Softpipe wall-time reference.

All five cases are sequential, isolated and independently supervised.
Operator-verified NVIDIA Zink shader/readback is PASS; the full Google
Benchmark comparison is still [not verified].

## First measured quick-profile results

The 2026-11-28 operator run confirmed four synchronized 160x90 Google
Benchmark results. Median wall times were NVIDIA Zink 0.097750 ms,
NVIDIA D3D12 0.106400 ms, Intel D3D12 0.723450 ms and Softpipe CPU
993.568150 ms. Intel Zink timed out and has no measurement. The observed
Zink NVIDIA advantage is specific to one trial and this workload.

The new --benchmark-cases=hardware|cpu|all suite selector allows
separate hardware and CPU runs for long workloads. It does not change
the rendering shader or measurement contract. Selection remains
[nicht verifiziert] until native execution.

## Updated native performance comparison

Repeated Quick (160x90) Google Benchmark runs on 28 November 2026
show median-of-medians wall durations of 0.089050 ms for NVIDIA D3D12,
0.112250 ms for NVIDIA Zink, and 0.744000 ms for Intel D3D12. All
three Intel Zink attempts timed out. On one Full (640x360) trial, the
medians were NVIDIA D3D12 0.140400 ms, NVIDIA Zink 0.145250 ms and
Intel D3D12 2.485800 ms. Intel Zink again timed out.

The optional stable-hardware case selector permits repeated comparisons
of the three currently working hardware paths without restarting the
known Intel Zink hang every trial. The stable-hardware subset has now passed the native repeated Full
acceptance below. These measurements describe the specific shader workloads,
not a universal API performance ranking.

## Repeated Full-profile backend comparison, 28 November 2026

The native BCC64X `stable-hardware` suite completed all nine cases:
three 640x360 Full-profile trials each for Intel D3D12, NVIDIA D3D12
and NVIDIA Zink, with 30 warm-up passes and 200 synchronized samples
per trial. All cases exited 0 and the suite returned PASS.

| Backend | Full wall median of trial medians | Median of trial P95s | Trials |
| --- | ---: | ---: | --- |
| Intel D3D12 | 2.069500 ms | 2.292100 ms | PASS 3/3 |
| NVIDIA D3D12 | 0.134650 ms | 0.183000 ms | PASS 3/3 |
| NVIDIA Zink | 0.164500 ms | 0.227600 ms | PASS 3/3 |

For this specific shader and workload, NVIDIA Zink took 22.17% longer
than NVIDIA D3D12 using the median of three trial medians.
The isolated runs are not interleaved and do not establish a universal
Direct3D/Vulkan ranking. Intel Zink remains a separate unresolved Mesa
startup timeout and was not included in the stable-hardware subset.
The full individual measurements and limitations are documented in
`../GPU_ACCELERATION.md`.

## Interactive Softpipe presentation and DirectXMath verification (2026-11-28)

The original interactive application evaluated the complete ray-marched scene
at the native window resolution on the SDL/ImGui UI thread. A measured
Softpipe draw could exceed ten seconds per frame; therefore the user saw an
apparently black window before the first complete ImGui presentation, even
though GL timer measurements were produced.

The interactive Softpipe code now creates an additional shared SDL/WGL
context and schedules one 160x90 software ray-marched frame at a time through
the managed **oneTBB** task-group API. The main thread retains the original
SDL event loop and the official ImGui OpenGL3 renderer. It presents the UI
before queuing the first expensive software frame. Until the first completed
shared texture is available, the scene panel displays a preparation message.
Completed textures are reused while the next frame is rendered, and the
existing 64-sample rolling GL-pass duration is preserved. GL resource
cleanup happens while the worker's own context is current and before the SDL
window is destroyed.

This is an interactive rendering adaptation, **not** a change to the
headless verification or Google Benchmark Full/Quick workloads. Softpipe's
160x90 interactive preview must not be compared with the benchmark's
640x360 Full profile as though they were the same workload.

The **Verify DirectXMath** control runs the package's actual DirectXMath
SIMD/matrix checks: a 90-degree Z rotation of (2,0,0), its inverse
round-trip, and the 64-sample rolling-average/reset checks. These
calculations run on the CPU and neither probe a GPU nor verify Direct3D 12
rendering. The GUI now displays a persistent PASS/FAIL result and writes
`SHOWCASE|GUI_MATH` diagnostics.

**[not verified]** BCC64X compilation, SDL/WGL context sharing across
threads, correctness of the first displayed Softpipe texture, and responsive
interaction while the worker renders still require a native Windows
acceptance run. If the managed Mesa WGL backend serializes operations
between shared contexts, UI interaction may remain slower than expected;
actual native measurements determine that limitation.
