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
