# Tensor Nebula — The Mathematics of Light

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

**[not verified]** This upgraded application has not yet been compiled or executed with BCC64X.

## Responsiveness: independent numerical computation and GPU presentation

The former implementation performed CPU trigonometric wave calculations, SIMD reductions and OpenGL texture uploads synchronously inside the SDL/ImGui event loop. In particular, software Mesa rendering and large 1024 by 576 tensors could delay sliders, mouse events and window redraw.

The updated design keeps SDL2/ImGui as the sole owner of the GL context. A dedicated C++23 std::jthread computes wave tensors using genuine oneTBB 2023.2.0 parallel_for over independent rows, inside a bounded task_arena to leave cores for the UI. Rapid changes replace pending requests rather than growing a work queue. Every completed CPU tensor and its exact parameters cross the worker/UI boundary as a shared immutable snapshot; no expensive calculation, GL upload or draw runs under the short ownership mutex.

A completed tensor may be displayed even if a newer phase has been requested; this prevents continual phase animation from starving the display. The R32F texture is reallocated only for changed dimensions, and normal updates use glTexSubImage2D. The Mesa framebuffer is updated at most approximately 25 times per second, while the ImGui input loop continues between draws.

### Scheduling architecture

```mermaid
flowchart LR
   UI[SDL2 and ImGui events] --> Q[Latest pending settings]
   Q --> W[std::jthread numerical worker]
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



**Integration boundary:** Softpipe is the existing managed runtime. D3D12 is a source-only experimental Mesa build attempt depending on DirectX-Headers 1.619.1. Zink is not yet compiled in the package and requires a managed Vulkan Loader with full upstream tests; its selection is explicitly experimental and must not be described as a working NVIDIA/Intel GPU path.



Headless `--verify` does not load OpenGL. Desktop verification accepts `--verify-gl --mesa-backend=d3d12 --mesa-adapter=nvidia` and records both the requested mode and actual renderer. Known software rasterizer fallback is reported as failed evidence, not successful GPU use.

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes official Dear ImGui combobox and an asynchronously measured GPU pass during actual field/terrain updates. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.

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
