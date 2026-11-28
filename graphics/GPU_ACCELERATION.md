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

The first reference command, from BuildEngine-Tests root:

```bat
..\build\Test\directx-prism\Release\directx-prism.exe --benchmark-gl --mesa-backend=softpipe
```

Attempt acceleration through the managed Mesa D3D12 backend, without falsely treating a request as GPU evidence:

```bat
..\build\Test\directx-prism\Release\directx-prism.exe --benchmark-gl --mesa-backend=d3d12 --mesa-adapter=nvidia
```

A second physical machine or Intel device uses `--mesa-adapter=intel`; do not force a GPU that does not exist. The application rejects an obvious software-only GL renderer when the D3D12 path was requested.

## Existing applications

Tensor Nebula already supports `--mesa-backend=softpipe|d3d12|zink`, `--mesa-adapter=auto|intel|nvidia`, a separate real `--verify-gl`, and actual `GL_VENDOR/GL_RENDERER` reporting. Its CPU xtensor simulation is deliberately independent of OpenGL visualization. No existing Tensor Nebula code or its numerical algorithm was changed to add the new laboratories.

The new measurements in DirectX Prism are a reference instrument for the same Mesa driver selection principle. They must not be presented as speed measurements of Tensor Nebula, OpenCV, CGAL, ImGui or other showcases. Extending those applications with the same timer protocol is a later independently tested change.

## Verifiability

**[not verified]** This report provides a reproducible measurement contract and new native source code, but does not establish successful BCC64X executable output, Mesa D3D12 driver availability, or a numerical GPU speedup. A full library FSM run and native visual acceptance are separate evidence.

## Operator-verified Intel versus NVIDIA D3D12 reference — 2026-11-28

The missing managed `DXIL.dll` validator and Mesa's native DXGI adapter-name selection were corrected without MSVC, external SDK DLL copies or static products. DirectX Prism's minimal shader pixel readback, full 30-frame verification and benchmark all passed on Intel UHD Graphics and on NVIDIA RTX 4000 Ada Generation Laptop GPU.

| Adapter | OpenGL | Samples | GPU median | GPU P95 | Benchmark |
| --- | --- | ---: | ---: | ---: | --- |
| Intel UHD Graphics | Mesa D3D12 / GL 4.1 | 105 | 5.062 ms | 5.524 ms | PASS |
| NVIDIA RTX 4000 Ada Laptop | Mesa D3D12 / GL 4.6 | 210 | 0.157 ms | 0.162 ms | PASS |

The NVIDIA-to-Intel **GPU-pass duration ratio** is **32.24× by median** and **34.10× by P95**. Timings come from two actual operator-provided native logs and are specific to this DirectX Prism GPU workload. They are not overall FPS, CPU acceleration or cross-API comparisons; sample counts and device characteristics differ. GPU probes also confirmed the requested DXGI device name matched the actual Mesa renderer.

### Vulkan / Zink is a separate unverified configuration

Mesa Zink translates OpenGL to Vulkan, potentially using the NVIDIA Vulkan ICD. The managed Mesa 26.2.1 package currently configures `-Dgallium-drivers=softpipe,d3d12` and `-Dvulkan-drivers=` (empty). Zink must be built, staged and tested with a managed Vulkan loader before claiming any result. There is no measured Vulkan/Zink benchmark for this workstation. The existing D3D12 results must never be presented as Vulkan performance.
