# Native graphics demonstration gallery
**Validation update (4 December 2026):** The operator confirms that the BuildEngine libraries and showcase applications have been built and tested. Earlier dated implementation notes below retain their original engineering context.


## Windows Runtime and native Direct3D 12 laboratories (29 November 2026)

| Standalone showcase | Native technical emphasis | Independent acceptance |
| --- | --- | --- |
| [Windows Runtime Observatory](winrt-observatory/Description.md) | Actual Windows Runtime apartment, HSTRING, activation factories, IInspectable runtime identity and trust levels through native combase ABI; managed cppwinrt and winmd provenance | [Build and CLI WinRT activation checks](winrt-observatory/build.md), no graphics device required |
| [Neon Rift Arena](neon-rift-arena/Description.md) | Genuine D3D12 hardware queue, DXGI flip swapchain, managed DXC Shader Model 6.0, original raymarched space/gaming effects and player-triggered shockwaves | [Build and DXIL acceptance](neon-rift-arena/build.md), optional real GPU device/PSO/present CTest |

These applications are **independent**, not wrappers around DirectX Prism,
Mesa OpenGL or an installed Windows Kits toolchain. The WinRT ABI program uses genuine native Windows common controls, but
does not claim to be a generated C++/WinRT projection client. The native D3D12 project uses the managed DXC COM compiler API,
not the dxc.exe CLI loader or an unmanaged external compiler.
Both remain  until first BCC64X/Windows execution.


This directory groups twelve independent **interactive Windows C++23/BCC64X applications**, each with readable controls, animated scenarios, a headless correctness test and optional independent presentation artifacts.

## New Microsoft graphics laboratory (28 November 2026)

The integration milestone enables a second experimental journey. These are new, independent C++23/BCC64X showcases with their own CMake contracts and real functional checks; they do not replace previously working graphical demonstrations.

| New showcase | What the user sees | Microsoft evidence | Acceleration evidence |
| --- | --- | --- | --- |
| [DirectX Prism](directx-prism/Description.md) | A luminous 3D torus ray marcher, spectral fields and adjustable camera | Real DirectXMath 3.21 SIMD matrix/inverse checks and interactive camera math | Native Mesa OpenGL 3.3 FBO, actual renderer string, nonblocking GPU timer and a `--benchmark-gl` path |
| [DXC Shader Foundry](dxc-shader-foundry/Description.md) | An animated shader vault with native compiler diagnostics | Actual managed `IDxcCompiler3` HLSL to DXIL 6.0 compile and byte-size test | Independent original GLSL 3.3 scene, explicitly **not** falsely labelled DXIL execution |

**Run both on an interactive Windows desktop.** Headless numerical/compiler CTests do not require a graphics desktop. `F1` About and `F11` fullscreen use the existing OpenGLShowcase. Native GPU capability and actual frame timing must be demonstrated, not inferred from a successful library build. DirectX Prism is operator-verified on Intel UHD and NVIDIA RTX 4000 Ada over Mesa D3D12, including 30-frame GPU verification and native GPU benchmarks. DXC Shader Foundry's new backend UI remains .

[Measured acceleration protocol](GPU_ACCELERATION.md) · [Microsoft integration retrospective](/news/2026-11-28/)

## Curated journeys through the laboratory

The goal is to make **real computation visible**. Each showcase connects a scientific question to an installed library, a genuine numerical/image/audio result and a reproducible test. Begin with the effect, study its equation and dependency graph, then inspect the verification status.

| Journey | Open the experience | What becomes visible |
| --- | --- | --- |
| Light and inverse problems | [HDR Photon Observatory](hdr-photon-observatory/Description.md) | Floating-point OpenEXR radiance and real Ceres calibration |
| Nonlinear worlds | [Matplot++ Chaos Atlas](matplot-chaos-atlas/Description.md) | Six maps and parametrized curves sampled by Matplot++ |
| Walkable geometry | [Navigation Reactor](navigation-reactor/Description.md) | Real 3D Recast geometry and Detour corridor |
| From a curved page to words | [Tesseract OCR Studio](tesseract-ocr-studio/Description.md) | OpenCV remap and authentic Tesseract recognition |
| Similarity becomes light | [Vector Galaxy](vector-galaxy/Description.md) | hnswlib neighbor IDs and libigl surface normals |
| Hearing the mathematics | [Pulse Engine](pulse-engine/Description.md) | miniaudio PCM waveforms, measured RMS, optional speakers |
| A message becomes a symbol | [Barcode Signal Lab](barcode-signal-lab/Description.md) | Native Zint/ZXing encode-decode roundtrip |

### The evidence pipeline

```mermaid
flowchart LR
    INPUT["Real input or reproducible model"] --> ENGINE["Managed library computation"]
    ENGINE --> RESULT["Actual numerical or pixel result"]
    RESULT --> VIEW["Native interactive presentation"]
    RESULT --> TEST["Independent headless checks"]
    TEST --> EVIDENCE["PASS / FAIL and metrics"]
```

An inverse problem such as HDR sensor fitting minimizes a residual:

$
\min_{\theta}\;\frac12\sum_{i=1}^{N}\bigl(y_i-f(x_i;\theta)\bigr)^2.
$

Other exhibits use iterated nonlinear maps, signal synthesis, computer vision or geometry. Their exact equations and known limits are now included on each project page. **Not verified** always means no completed native BCC64X runtime acceptance evidence is being claimed.

| Showcase | Native user experience | Managed libraries |
| --- | --- | --- |
| [Dear ImGui Neon Laboratory](imgui-neon-lab/Description.md) | Four time-dependent particle fields, scene selection, zoom and playback controls | ImGui, SDL2 |
| [ImPlot Real-Time Signal Theater](implot-signal-theater/Description.md) | Four oscilloscope models, animated ImPlot curves, labeled axes, signal toggles and parameter sliders | ImPlot, ImGui, SDL2 |
| [Matplot++ Mathematical Discovery Gallery](matplot-chaos-atlas/Description.md) | Six tiled mathematical scenes, detailed progressive animation, zoom and optional six-file SVG export | Matplot++, ImGui, SDL2 |
| [Vector Galaxy](vector-galaxy/Description.md) | 851-star mathematical nebula with real HNSW similarity rings and libigl vertex-normal lighting | hnswlib, libigl, Eigen, ImGui, SDL2 |
| [Barcode Signal Lab](barcode-signal-lab/Description.md) | Universal barcode laboratory with five writer formats, real external Zint encoding and native ZXing round-trip decoding | ZXing-C++, Zint, ImGui, SDL2 |
| [OpenCV Barcode Vision](opencv-barcode-vision/Description.md) | Native OpenCV/ZXing barcode and ISBN recognition, DirectShow cameras, asynchronous Open Library/Google Books REST metadata and cover preview | OpenCV, ZXing-C++, Zint, ImGui, SDL2 |
| [Tesseract OCR Studio](tesseract-ocr-studio/Description.md) | Selectable HD/4K DirectShow camera, full-page or cropped German/English Tesseract OCR, native OpenCV document rectification and copyable text | Tesseract, Leptonica, OpenCV, ImGui, SDL2 |
| [Navigation Reactor](navigation-reactor/Description.md) | Real Recast triangle classification and voxelized heightfields; interactive slope and relief controls | Recast Navigation, ImGui, SDL2 |
| [Pulse Engine](pulse-engine/Description.md) | Glowing PCM oscilloscope, four true miniaudio oscillators, optional audible sound synthesis | miniaudio, ImGui, SDL2 |
| [HDR Photon Observatory](hdr-photon-observatory/Description.md) | Interactive HDR photon fields, genuine OpenEXR round-trip, Ceres nonlinear calibration, exposure and sensor visualization, headless numerical checks | Ceres Solver, OpenEXR, Imath, ImGui, SDL2 |

Each application builds independently with CMake/Ninja, uses installed BuildEngine DLLs, and provides one-line build commands in its own `build.md`. The graphic is part of the native application, **not** a browser rendering of pre-generated SVGs. The central server can additionally display independently generated SVGs when available.

 The revised interactive GUI code requires native Windows BCC64X compilation and a visual desktop verification. Existing library smoke tests remain unchanged.

## Backend selection across OpenGL showcases — 28 November 2026

Seven OpenGL applications have now been updated to present native backend selectors and a GPU draw-pass duration in the window caption. These modifications are committed, but the new UI implementations have **not yet completed native BCC64X build and visual acceptance** except for the previously verified DirectX Prism GPU pipeline and performance measurements.

| Showcase | UI selector | GPU timing caption |
| --- | --- | --- |
| [DirectX Prism](directx-prism/Description.md) | Dear ImGui driver + adapter | Existing deferred shader timer |
| [Tensor Nebula](tensor-nebula/Description.md) | Dear ImGui driver + adapter | Deferred tensor/terrain GPU pass |
| [DXC Shader Foundry](dxc-shader-foundry/Description.md) | Dear ImGui driver + adapter | Deferred GLSL GPU pass |
| [Navigation Reactor](navigation-reactor/Description.md) | Dear ImGui driver + adapter | Deferred terrain draw GPU pass |
| [OpenGL SDL2 Earth](../opengl-sdl2-earth/Description.md) | Win32 comboboxes on SDL2 | Deferred scene GPU pass |
| [OpenMP Galaxy](../openmp-galaxy/Description.md) | Win32 comboboxes on SDL2 | Deferred star draw GPU pass; CPU simulation benchmarks remain separate |
| [GeoSpatial Terrain](../geospatial-skia/Description.md) | Win32 comboboxes on SDL2 | Deferred terrain draw GPU pass |

The separate GeoSpatial Skia/GDI window does not use OpenGL. [VTK Visualization](../vtk-visualization/Description.md) deliberately uses system OpenGL and requires its own staged Mesa/VTK ABI and renderer compatibility proof before a real backend switch could be offered. The updated managed Mesa package contract requests Softpipe, D3D12 and Zink with a pinned Vulkan Loader; the native Zink build and Vulkan GPU benchmark remain .

The verified DirectX Prism median GPU-pass durations were Intel UHD 5.062 ms (105 samples) and NVIDIA RTX 4000 Ada 0.157 ms (210 samples), a 32.24× ratio for this shader workload. These figures must not be recycled as other projects' benchmark results.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are . Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.

## Current Vulkan/Zink benchmark milestone (2026-11-28)

DirectX Prism provides an additional --probe-vulkan device inventory and
a matched three-backend GPU-pass benchmark. The same 640 x 360 shader,
30-frame warm-up and 200 completed queries apply to Softpipe, D3D12 and Zink.
The actual Zink GL renderer must match an enumerated hardware Vulkan ICD device.
Vulkan adapter selection is automatic; DXGI device-name overrides remain D3D12
specific. Historical D3D12 benchmarks do not establish Vulkan performance.
See GPU_ACCELERATION.md and directx-prism/build.md.

 Native BCC64X Vulkan/Zink GPU evidence is still outstanding.


### DirectX Prism GPU-test visibility

The DirectX Prism interactive Windows GUI and the new console-test target
share the same source and dependency closure. Use directx-prism-cli.exe for
headless checks, Vulkan ICD inventory and Zink/Direct3D 12/Softpipe GPU
benchmarks; directx-prism.exe is retained for interactive windows. The
console target waits in cmd.exe and reports an exit code while the diagnostic
log now records every SDL/WGL startup phase. Native execution .

## Next desktop acceptance: interactive Softpipe and measured evidence

DirectX Prism and DXC Shader Foundry now use a oneTBB-scheduled, secondary
shared OpenGL context for the **interactive** Softpipe 160 x 90 ray-marched
preview. The UI presents a preparation panel before the first software
frame completes. GPU and compiler verification paths continue unchanged.
The new worker/context integration is  until an operator
has compiled and visually accepted both applications on BCC64X.

The DirectX Prism suite additionally exports per-iteration wall-time and
independent asynchronous GPU-time CSV files in each trial folder.
The run root retains `results.csv` and `comparison.csv`.
See [GPU acceleration and evidence](GPU_ACCELERATION.md) and the individual
showcase build instructions.
