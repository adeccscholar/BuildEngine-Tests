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
