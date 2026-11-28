# Tensor Nebula — The Mathematics of Light

**Operator-reported status (28 November 2026): Tensor Nebula runs successfully on the development workstation.** This does not establish benchmark results or independent acceptance of every backend/mode combination.

[TOC|Contents]

![Original wave observatory concept](/images/showcase/graphics-tensor-nebula/tile.svg)

*Original generated concept illustration, not a runtime screenshot.*

## Explore an interference universe

Two luminous circular emitters weave bright and dark interference fringes across a smooth, panoramic field. Add a third source to create intricate symmetry. Change the wave number, separation and relative phase to transform the wave topology. Switch to **3D Wave Landscape** and the actual computed intensity rises into a navigable, depth-tested triangular terrain.

The field is computed by **xtensor 0.27.1** on the CPU and remains the single scientific data source for rendering, metrics and probes. **xsimd 13.2.0** evaluates real vectorized reductions; **xtl 0.8.0** represents measurements that can genuinely be absent. Managed **OpenGL 26.2.1**, **GLEW 2.3.1**, **SDL2 2.32.10** and the official **Dear ImGui 1.93.0** backend handle visualization. No GPU shader secretly substitutes an alternative physical simulation.

## Physics: four mathematical experiences

### Binary stars: coherent two-source interference

For point sources at positions \(\mathbf s_1=(-d/2,0)\) and \(\mathbf s_2=(d/2,0)\), define:

\[
A_1(\mathbf r)=\cos(k\|\mathbf r-\mathbf s_1\|),\quad
A_2(\mathbf r)=\cos(k\|\mathbf r-\mathbf s_2\|+\varphi).
\]

The normalized field is

\[
I_2(\mathbf r)=\frac14(A_1+A_2)^2,\qquad 0\le I_2\le1.
\]

The constructive and destructive fringes arise directly from phase superposition; no texture artwork represents measured physical intensity.

### Trinity: three coherent sources

A third source at \((0,1.4)\) introduces triangular interference topology:

\[
I_3(\mathbf r)=\frac19\left[
\cos(kr_1)+\cos(kr_2+\varphi)+\cos(kr_3-\varphi/2)
\right]^2,\quad r_i=\|\mathbf r-\mathbf s_i\|.
\]

### Standing-wave chamber

A separable stationary pattern gives orthogonal nodal lines:

\[
I_{\mathrm{standing}}(x,y)=\sin^2(kx)\sin^2(ky+\varphi).
\]

### Gaussian pulse

A localized ring field uses the envelope parameter \(\sigma\):

\[
I_{\mathrm{pulse}}(x,y)=
\exp\!\left(-\frac{x^2+y^2}{2\sigma^2}\right)
\cos^2\!\left(k\sqrt{x^2+y^2}-\varphi\right).
\]

These are bounded educational wave models rather than a calibrated radiometric simulation.

## From 3,168 rectangles to a genuine floating-point GPU field

The original renderer displayed **72 × 44** separate SDL rectangles. The new numerical choices are:

| Quality | Tensor resolution | Values |
| --- | --- | ---: |
| Standard | 512 × 288 | 147,456 |
| Detail | 768 × 432 | 331,776 |
| Cinema | 1024 × 576 | 589,824 |

The CPU numerical field is uploaded as a single-channel **GL_R32F** texture. Native OpenGL linear texture filtering smooths the display without pretending that extra samples were computed. Fragments add independently controllable color palettes, exposure, luminous diffusion, intensity contours and gradient-based lighting.

The surface normal used for illuminated relief is approximated by

\[
\mathbf n=\frac{(-\alpha\,\partial_x I,-\alpha\,\partial_y I,1)}
{\sqrt{1+\alpha^2(\partial_xI)^2+\alpha^2(\partial_yI)^2}}.
\]

The **3D Wave Landscape** is not fake perspective. A real indexed OpenGL triangle grid reads the same texture in the vertex shader, displaces mesh vertices and uses a depth buffer. Changing physical parameters recomputes the CPU tensor; changing palettes and camera controls does not alter numerical evidence.

## Four display modes

- **Cinematic Nebula:** flowing colors, luminous diffusion and optional contours
- **Scientific Contours:** emphasized isolines and true individual tensor probes
- **Illuminated Relief:** normal-based surface lighting and exposure controls
- **3D Wave Landscape:** geometric heightfield, orbit camera and depth testing

Color and glow are visual choices, not physical measurements. No GPU speedup or frame-rate claim is made without native profiling.

## Implementation-checked variants, measurements and GPU computation boundaries

This section has been cross-checked against `TensorField.h`,
`NebulaGL.h`, `AsyncField.h`, the interactive controls
in `main.cpp`, and the Softpipe worker. These are four **physical
field experiments**, four **display modes** and four **color palettes**:
their combinations are not sixteen different simulations.

### The four numerical experiments

All intensity values belong to one rank-two
`xt::xarray<float>` on the CPU. The physical sampling domain is
\(x\in[-3.2,3.2]\), \(y\in[-1.8,1.8]\), with inclusive endpoints:

\[
x_i=-3.2+\frac{6.4i}{N_x-1},\qquad
y_j=-1.8+\frac{3.6j}{N_y-1}.
\]

In the formulas below, \(k\) is **Wave number**, \(\varphi\) is
**Phase / rad**, \(d\) is **Emitter separation**, and \(\sigma\)
is **Pulse width**. The displayed value is clamped into \([0,1]\)
after each physical model is evaluated.

| Experiment | Exact mathematical model implemented on the CPU | Visible behavior |
| --- | --- | --- |
| **Binary stars / two sources** | \(I_2=\frac14[\cos(kr_1)+\cos(kr_2+\varphi)]^2\), where \(r_{1,2}=\sqrt{(x\pm d/2)^2+y^2}\) | Two interfering circular emitters; bright fringes represent constructive interference, dark fringes destructive interference |
| **Trinity / three sources** | \(I_3=\frac19[\cos(kr_1)+\cos(kr_2+\varphi)+\cos(kr_3-\varphi/2)]^2\), where \(r_3=\sqrt{x^2+(y-1.4)^2}\) | An extra emitter creates richer triangular/fringed symmetry |
| **Standing wave chamber** | \(I_s=\sin^2(kx)\sin^2(ky+\varphi)\) | A regular grid of stationary nodal lines |
| **Gaussian pulse** | \(I_p=\exp[-(x^2+y^2)/(2\sigma^2)]\cos^2(k\sqrt{x^2+y^2}-\varphi)\) with \(\sigma=\max(0.2,\text{Pulse width})\) | A localized oscillating ring pattern with Gaussian attenuation |

These equations are educational scalar wave/interference models, not a
numerical solver for Maxwell's equations or a calibrated optical sensor.
The visual light emitted by GLSL is a separate artistic mapping of the
computed scalar field.

### The four actual drawing variants

Each drawing mode consumes **the same uploaded GL_R32F texture**. Changing
the view does not re-compute a new physical model.

| GPU visualization | Implementation in `NebulaGL.h` | How to read it |
| --- | --- | --- |
| **Cinematic nebula** | Fragment shader, continuous color ramp, exposure and a 3×3 neighborhood-based halo | A luminous representation of the true normalized CPU tensor intensities |
| **Scientific contours** | Fragment shader evaluates periodic intensity isolines using derivatives (`fwidth`) | Equal-intensity contours and local samples help expose mathematical structure |
| **Illuminated relief** | Screen-space finite differences in the uploaded scalar texture approximate a normal and directional diffuse lighting | High-frequency gradients appear as illuminated relief; the actual CPU field remains two-dimensional |
| **3D wave landscape** | OpenGL indexed mesh of \(192\times112\) cells (21,504 quads, 43,008 triangles), with vertex-stage `textureLod` height displacement, real depth buffer and camera controls | The numerical field becomes a navigable 3D height surface rather than an image of a simulated 3D object |

The indexed 3D surface has `(192+1) × (112+1)` grid vertices.
Its heights are read from the current tensor texture in the vertex
shader and multiplied by the **Elevation** control. The number of
triangles is independent of the selected physical tensor resolution.

The four **Color science** choices in the GUI are *Nebula violet*,
*Aurora*, *Solar plasma* and *Monochrome*. They select palette index
0, 1, 2 or 3 in the GLSL shader. A palette changes only the displayed
colors. The 3D landscape has its own corresponding palette function
and does not use the same screen-space postprocessing as the 2D views.

### Numerical evidence and CPU parallelism

The three offered physical resolutions contain exactly:

| Field resolution | Physical samples |
| --- | ---: |
| 512 × 288 (Standard) | 147,456 |
| 768 × 432 (Detail) | 331,776 |
| 1024 × 576 (Cinema) | 589,824 |

`oneapi::tbb::parallel_for` divides independent tensor rows
into blocks of eight. The request-coalescing `AsyncField` task
runs in a bounded oneTBB arena and produces an immutable revision,
so obsolete pending UI settings do not force a queue of redundant
computations. xtensor owns the real scalar buffer and xsimd performs
SIMD vector reductions of that buffer.

In the source, the reported **MEAN** is

\[
\mu=\frac1N\sum_{i=1}^{N} I_i,
\]

and **ENERGY** is

\[
E=\frac1N\sum_{i=1}^{N} I_i^2.
\]

The latter is **mean squared intensity**, not the unnormalized sum,
not a GPU energy measurement and not a physical radiometric energy.
**MINIMUM** and **MAXIMUM** are taken from the actual CPU samples.
`xtl`-based optional probes return an absent value for invalid
coordinates rather than fabricating extrapolated measurements.
The results remain CPU calculations even when a dedicated GPU is active.

### Why the graphics card matters, and where it does not (yet)

A graphics processor excels at massively parallel execution of
similar operations over pixels, vertices or independent data samples.
Tensor Nebula uses that capacity **today for visualization**:
GLSL evaluates the palette, contour derivatives, neighborhood glow,
normals and lighting for every output fragment. The 3D view also
samples vertex heights and applies geometric projection and depth
testing on the graphics pipeline. More output pixels, more texture
samples and a higher frame rate increase the graphics workload.

The actual numerical computation, however, still runs on the **CPU**.
No OpenGL compute shader, Vulkan compute pipeline or Direct3D 12
compute dispatch currently evaluates the four physical field formulas.
A hardware-backed D3D12 or Zink implementation may significantly
accelerate the **drawing**, but it is incorrect to attribute an
observed overall speedup to GPU-accelerated **physics** without a
separate compute implementation and measurements.

In the current design, the CPU sends a rank-two field of 32-bit
floats to the graphics runtime as a GL_R32F texture. The raw numeric
payload is 4 bytes per sample, i.e. 589,824 samples require
2,359,296 bytes (about 2.25 MiB) at Cinema resolution, excluding
driver overhead and any other buffers. Reducing **GPU render scale**
changes the offscreen output pixel count, **not** the field
resolution or the number of physical simulation samples. The
difference between these two scales is essential to the meaning of
all performance comparisons.

An optional future GPU-compute version could evaluate
\(I_2,I_3,I_s,I_p\) in an HLSL or SPIR-V compute shader and keep the
result on the GPU for subsequent rendering. To justify that change,
a fair benchmark would measure CPU oneTBB/xsimd computation, GPU
dispatch and synchronization, host-to-device/device-to-host
transfers where required, and numerical error relative to the
existing CPU reference. **That is a proposed extension, not a
currently implemented or measured feature.**

For the current user interface, **Softpipe** is Mesa's CPU software
renderer; **D3D12** and **Zink** request GPU-capable translation
backends, subject to actual driver identity and successful native
execution. The standalone Softpipe render worker has a
320 × 180 maximum interactive preview. Comparing that reduced
workload with full-resolution D3D12/Zink output would not constitute
a like-for-like graphics benchmark.

### Verification status

The operator reports that **Tensor Nebula now runs successfully**
on the development workstation. This is operational feedback, not
an independently inspected capture or measured cross-backend
performance report. The individual 4×4 display/experiment
combinations, first-frame Softpipe handoff and comparative GPU
benchmarks have not all been demonstrated by separately supplied
native evidence. Any such outstanding verification remains
**[not verified]** rather than being silently inferred from the
successful application startup.

## Architecture and managed dependencies

```mermaid
flowchart TD
   A[Phase, wave number, emitter separation] --> B[xtensor CPU rank-two intensity]
   B --> C[xsimd reduction: mean and energy]
   B --> D[xtl optional: sample or missing]
   B --> E[OpenGL R32F field texture]
   E --> F{Display mode}
   F --> G[2D GLSL: palette, glow, contours, relief]
   F --> H[3D GLSL: real vertex displacement and depth]
   G --> I[Native framebuffer]
   H --> I
   I --> J[Official Dear ImGui OpenGL3 backend]
   J --> K[SDL2 window: F1 About, F11 fullscreen]
   B --> L[Headless numerical CTest]
   E --> M[Optional native GL CTest]
```

```mermaid
flowchart LR
   XT[xtensor] --> XTL[xtl]
   XT --> XS[xsimd]
   GL[Managed Mesa OpenGL] --> GW[GLEW]
   GL --> UI[Official ImGui SDL2/OpenGL3 backend]
   GW --> UI
   SDL[SDL2] --> UI
   XT --> APP[Tensor Nebula]
   XS --> APP
   XTL --> APP
   UI --> APP
```

| Managed component | Technical role |
| --- | --- |
| [xtensor 0.27.1](/library/xtensor/0.27.1/) | Real numerical field storage |
| [xsimd 13.2.0](/library/xsimd/13.2.0/) | SIMD block reduction and metrics |
| [xtl 0.8.0](/library/xtl/0.8.0/) | Nullable scientific probe |
| [OpenGL 26.2.1](/library/opengl/26.2.1/) | Mesa managed OpenGL context and GPU renderer |
| [GLEW 2.3.1](/library/glew/2.3.1/) | GL 3.3 entry points |
| [ImGui 1.93.0](/library/imgui/1.93.0/) | Official SDL2/OpenGL3 UI backends |
| [SDL2 2.32.10](/library/sdl2/2.32.10/) | Native desktop and input |

## Presentation and interaction

Begin with Binary Stars, cinematic palette and animated phase. Slowly adjust emitter separation. Switch to Trinity, then Scientific Contours, to expose mathematical structure. Use a 3D landscape and orbit camera to explore the same field as actual mesh geometry.

| Input | Action |
| --- | --- |
| **F1** | About, including library renderer and help |
| **F11** | Reversible fullscreen/windowed toggle |
| 2D left drag | Pan |
| 2D wheel | Zoom |
| 2D hover | Real xtensor sample |
| 3D left drag | Orbit the camera |
| 3D wheel | Camera distance |
| Screenshot button | Capture actual rendered framebuffer as BMP |

F1/F11 come from the existing shared OpenGLShowcase adapter, not a new SDL event subsystem.

## Verification and evidence

The default **headless** CPU test executes all four physical modes, checks finite intensity and bounds, tensor dimensions, symmetry, xtl missing samples and xsimd reductions. The separately selectable **GPU** test constructs a real managed Mesa OpenGL context, uploads the tensor, renders a shader pass and a 3D heightfield, then checks GPU status. Desktop testing is explicitly opt-in through TENSOR_NEBULA_ENABLE_GL_CTEST.

A valid library build is not proof of a successful showcase UI. Native GPU support and screenshots require an executed Windows BCC64X application.

## Conceptual desktop application preview

![Generated future-window concept](/images/manuals/graphics-tensor-nebula/concept/window.svg)

*Generated concept only, not a runtime screenshot. Genuine captures belong under Images/manuals/graphics-tensor-nebula/runtime/.*

**Operator-reported:** Tensor Nebula now runs on the developer workstation. The concept illustration above is not a runtime capture, and GPU-backend comparisons or complete mode-by-mode native acceptance remain **[not verified]**.

## Responsiveness: independent numerical computation and GPU presentation

The former implementation performed CPU trigonometric wave calculations, SIMD reductions and OpenGL texture uploads synchronously inside the SDL/ImGui event loop. In particular, software Mesa rendering and large 1024 by 576 tensors could delay sliders, mouse events and window redraw.

The updated implementation runs the numerical calculation through oneTBB 2023.2.0 task_group inside a bounded task_arena; it uses genuine oneTBB parallel_for over independent rows rather than a dedicated std::jthread. Rapid edits replace pending requests rather than growing a work queue. Each completed CPU tensor and its exact parameters cross the task/UI boundary as a shared immutable snapshot. On D3D12 and Zink, the GL context and texture uploads remain on the UI thread. In interactive Softpipe, an additional texture-sharing WGL context on another oneTBB task performs the upload and draw instead. No expensive numerical calculation runs under the short ownership mutex.

A completed tensor may be displayed even if a newer phase has been requested; this prevents continual phase animation from starving the display. The R32F texture is reallocated only for changed dimensions, and normal updates use glTexSubImage2D. The Mesa framebuffer is updated at most approximately 25 times per second, while the ImGui input loop continues between draws.

### Scheduling architecture

```mermaid
flowchart LR
   UI[SDL2 and ImGui events] --> Q[Latest pending settings]
   Q --> W[oneTBB task_group numerical worker]
   W --> T[Bounded oneTBB task_arena]
   T --> P[parallel_for independent xtensor rows]
   P --> X[xtensor intensity and xsimd metrics]
   X --> S[Immutable completed snapshot]
   S -->|short ownership exchange| U[UI OpenGL thread]
   U --> G[R32F GPU texture upload]
   G --> F[GPU framebuffer at up to 25 Hz]
   F --> I[ImGui view and interactive controls]
```

### User-adjustable performance

The Motion and Evidence panel exposes Compute frames / second (4 to 40) and GPU render scale (0.4 to 1.0). The former controls numerical sampling frequency, while the latter reduces pixel workload without changing the physical tensor's numerical resolution. For software Mesa, begin with 512 by 288 tensor values, 16 to 24 compute frames per second and a GPU scale of 0.6 to 0.75.

Headless CTest also stresses latest-request coalescing by submitting 24 rapid changes and verifying the final field arrives. Native BCC64X execution and measured latency remain **[not verified]**.

OpenMP is intentionally not nested with oneTBB in the same computation: a second scheduler would introduce oversubscription and make responsiveness harder to reason about. This makes no general performance claim comparing oneTBB with LLVM OpenMP.


## Managed Mesa runtime backend selection



The observatory can now request **Softpipe**, **Gallium D3D12**, or **Gallium Zink** from the dark-blue control panel. The selection is a request; the actual `GL_VENDOR`, `GL_RENDERER`, GL version and GLSL version are shown separately. A D3D12 adapter preference can be `Automatic`, `Intel`, or `NVIDIA` using Mesa's documented adapter-name substring setting. This does not override actual GPU availability.



An existing WGL context cannot safely change its selected Gallium driver. The **Apply backend and restart** button therefore launches a new copy with explicit `--mesa-backend` / `--mesa-adapter` arguments and closes the previous instance only after successfully launching the new one. The new process sets the environment **before** creating its Mesa context.



```mermaid

flowchart TD

   U[User selects requested Gallium backend] --> R[Launch new Tensor Nebula process]

   R --> E[Set GALLIUM_DRIVER and optional D3D12 adapter name]

   E --> C[SDL loads managed Mesa opengl32.dll and creates WGL context]

   C --> A[Read actual GL_VENDOR and GL_RENDERER]

   A --> V{Requested GPU driver actually running?}

   V -->|Yes| P[Display GPU evidence and render scene]

   V -->|No / CPU fallback| F[Explicit GPU verification failure]

```



**Integration boundary:** Softpipe is the managed software reference. The managed Mesa D3D12 backend has been exercised on Intel and NVIDIA in the separate DirectX Prism suite. The Zink path has been exercised with NVIDIA in that suite, while Intel Zink has a known startup timeout. These results do not verify the Tensor Nebula shader or its GPU-backed viewport: each backend must display the actual GL renderer and pass this showcase's own visual acceptance.



Headless `--verify` does not load OpenGL. Desktop verification accepts `--verify-gl --mesa-backend=d3d12 --mesa-adapter=nvidia` and records both the requested mode and actual renderer. Known software rasterizer fallback is reported as failed evidence, not successful GPU use.

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes official Dear ImGui combobox and an asynchronously measured GPU pass during actual field/terrain updates. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The managed Zink NVIDIA backend is independently evidenced in DirectX Prism, not yet validated in this Tensor Nebula scene. The interactive Softpipe implementation now creates a second shared SDL/WGL context and schedules drawing through oneTBB; the actual responsiveness and cross-context visibility remain **[not verified]** until native acceptance.

## oneTBB Softpipe GPU worker and live UI (28 November 2026)

The numerical calculator already publishes immutable xtensor snapshots through
a bounded oneTBB scheduler. A further interactive-only Softpipe adaptation
now moves the OpenGL shader/terrain rendering and GL_R32F texture upload out
of the ImGui/SDL event thread. `SoftpipeTensorRenderer` has a separately
owned, texture-sharing SDL/WGL context dispatched through oneTBB, with two
distinct worker-owned `NebulaGL` instances. Every completed frame is published
only after GL completion; the UI presents that completed texture while the
next numerical/visual frame may be computed. New tensor revisions cause a
real GL_R32F update in the selected worker slot. Both the original 2D
shader modes and the depth-tested 3D surface mode use the same immutable
numerical source and render settings.

The interactive Softpipe output is capped at **320 x 180 pixels** while
preserving the requested aspect ratio. This reduces CPU software-fragment
work but does not reduce the chosen 512x288/768x432/1024x576 physical
xtensor resolution. Captures read the last genuinely completed shared GL
texture; no generated approximation replaces scientific evidence.

D3D12 and Zink continue along the original UI-owned GL renderer without
this workload change. The headless numerical and OpenGL verification
paths also remain unchanged. The caption shows the rolling mean of the
last 64 completed software GL timer measurements. The UI shows a
preparation status until the first real render result becomes available.

**[not verified]** BCC64X compilation, correct sharing of WGL context
textures on Mesa Softpipe, actual first-frame image, window interaction
under software load, screenshot correctness and clean worker shutdown
require operator acceptance. The driver may internally serialize calls
between shared contexts, so the new worker by itself is not proof of
smooth presentation.
