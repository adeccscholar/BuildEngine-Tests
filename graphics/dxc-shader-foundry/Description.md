# DXC Shader Foundry — The Language of Light

[TOC|Content]

## Experience

A rotating, iridescent vault of refracted rings illustrates the journey from code to light. Beside the live GLSL stage, an authentic DXC 1.9.2609 compiler compiles a Shader Model 6.0 compute shader **through IDxcCompiler3**, returning DXIL object bytes, a native compiler status and elapsed compilation time.

**There are two explicitly different pipelines:** the real native HLSL → DXIL compiler test and the separate real OpenGL → GLSL animation. The DXIL blob is *not* represented as having been executed by the OpenGL shader. A later pure Direct3D 12 showcase can consume native DXIL through a D3D12 command queue and pipeline-state object; that is not asserted here.

## Observable native behavior

`--verify` dynamically loads the pinned managed `dxcompiler.dll`, obtains `DxcCreateInstance`, constructs `IDxcCompiler3`, compiles a thread-group-based RWTexture2D program for `cs_6_0`, checks the compilation HRESULT and obtains `DXC_OUT_OBJECT`. A real object of nontrivial size is required. The COM objects are released through RAII and the native module is unloaded only after their destruction.

```mermaid
flowchart TD
  A[Embedded original HLSL compute source] --> B[Managed dxcompiler.dll]
  B --> C[IDxcCompiler3 / Shader Model 6]
  C --> D[DXIL object and compiler diagnostics]
  D --> E[Headless --verify]
  F[Independent original GLSL 330 scene] --> G[Managed Mesa OpenGL framebuffer]
  G --> H[Official ImGui OpenGL3]
  G --> I[Deferred GPU timer]
```

The native DXC runtime uses its managed package and the transitive SPIR-V tools runtime closure. No Visual Studio compiler, TAEF or unpinned shader compiler is selected.

## Interaction and observability

`F1` opens About, `F11` toggles fullscreen. The compiler panel displays compilation success/failure, DXIL byte count and elapsed time, and provides **Compile again**. The light stage offers real-time spatial complexity and orbit controls. The actual OpenGL driver string is visible. A Shader Model 6 compilation success is deliberately kept separate from any claim of hardware shader execution.

The new executable and its GPU output remain **[not verified]** pending a real native BCC64X build and interactive Windows desktop check.

[Build commands](build.md) · [DXC migration](/package/dxc/1.9.2609/migration) · [Microsoft integration retrospective](/news/2026-11-28/)

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes official Dear ImGui combobox and the existing deferred GPU timer for its independent GLSL visualization. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.

## Interactive Softpipe UI and render separation (2026-11-28)

The independent GLSL shader theater uses expensive procedural ray marching.
In the interactive Softpipe mode only, it now renders a **160 x 90 preview**
on a shared, secondary SDL/WGL OpenGL context scheduled by the managed
**oneTBB** task group. The main window can present the ImGui controls while
the software frame is being computed; until the first completed texture
arrives, the viewport reports that it is preparing the image.

The original native HLSL to DXIL compiler check is unchanged. The
`--verify` compiler gate and `--verify-gl` verification workload continue
to use the original direct path rather than the interactive preview.
The new arrangement does not imply that DXIL runs in the GLSL scene.

**[not verified]** Native BCC64X compilation, cross-context texture sharing,
first visible preview and UI responsiveness require desktop validation.
The managed Mesa driver may serialize work between shared contexts, so an
independent worker does not alone guarantee a responsive UI.
