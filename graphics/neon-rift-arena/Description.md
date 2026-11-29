# Neon Rift Arena — Direct3D 12 Gaming Visual Laboratory

## Technical goal

An original animated neon-space scene rendered using **real Microsoft
Direct3D 12**, **DXGI**, a D3D12 command queue, command allocator,
graphics command list, back-buffer barriers, double-buffered flip
swapchain, RTV descriptors, root signature, graphics PSO, and fences.
It is **not** a Mesa / WGL / OpenGL visualization with a DirectX label.

The HLSL `rift.hlsl` is compiled to separate Shader Model 6.0 vertex
and pixel DXIL artifacts through an isolated native BCC64X
`IDxcCompiler3` consumer, using the same COM API pattern as the
existing DXC Shader Foundry. The consumer loads the managed
`dxcompiler.dll` from its staged runtime directory.
The program reads precisely those build artifacts, creates a native
D3D12 hardware pipeline and renders an original procedural scene:

- Raymarched, illuminated twisting energy torus and dynamic center core
- Twelve orbiting emissive satellites and changing luminous trails
- Procedural stars, spatial grid and cinematic exposure
- Interactive shockwave rings at the mouse cursor
- Adjustable energy and time controls

Left click launches a shockwave, Space pauses the simulation,
Up/Down control energy, F1 opens the controls dialog, F11 toggles borderless fullscreen, and Esc exits. The title bar reports a rolling 64-frame *wall-clock frame* average including Present and fence waits, not a calibrated GPU timestamp. The scene is authored entirely
as native HLSL, not a texture, model download or video.

## Design and performance contracts

GPU throughput is determined by the actual D3D12 device. This is a
full-screen pixel-shader raymarch and therefore deliberately
performance-intensive. The first version uses an explicit per-frame
fence wait for safe allocator reuse; this sacrifices throughput for
deterministic correctness. A multi-frame allocator/fence pipeline,
separate gameplay physics, full GPU timestamp calibration and a
HUD/benchmark overlay remain **future engineering work**, not
implemented claims.

Window creation uses Win32 and a native DXGI flip-model swapchain.
The OS-supplied `d3d12.dll` and `dxgi.dll` are loaded explicitly;
headers come exclusively from the managed
`directx-headers@1.619.1` package. It never downloads Microsoft's
SDK nor uses ATL, WRL or VS compiler flags.

DXIL is produced only through the managed `dxc@1.9.2609`
`dxcompiler.dll` and `IDxcCompiler3::Compile` API. The helper is built
as a normal native BCC64X executable and uses exact managed runtime
staging before generating shader artifacts. No `dxc.exe`, SDK compiler,
PATH fallback or unmanaged DLL is used. The installed DXC and
DirectX-Headers package contracts remain authoritative.

## Validation scope

`neon-rift-arena-cli --verify` verifies that non-empty Shader Model 6
artifacts were generated and staged. Interactive acceptance separately
requires successful D3D12 device/command queue/PSO initialization,
actual displayed frames, usable input, no GPU fence timeouts and a
native screenshot.

**[not verified]** Full BCC64X compilation, managed DXC publication,
native GPU image, driver compatibility, fidelity and frame performance
have not been validated in this session. The earlier cinematic
GeoSpatial mockup is not a screenshot of this program.

## Native NVIDIA adapter selection and interactive Jolt collisions

A native DXGI enumeration now selects the actual D3D12 hardware
adapter. Automatic selection **prefers NVIDIA** (PCI vendor `0x10DE`),
but falls back to the first other non-software adapter when NVIDIA is
not present. Explicit `--adapter=nvidia` and `--adapter=intel` requests
are strict and fail rather than silently rendering on another GPU.
The selected adapter name, vendor and device IDs are written to
`neon-rift-arena-diagnostic.log`. Actual adapter use should be
confirmed from this record, not inferred from the machine's GPU list.

The 12 original shader-only orbiting points have been replaced by 12
**real Jolt Physics 5.7 dynamic spheres**. A fixed 120 Hz simulation
computes their positions, 3D sphere contacts, velocities and impulses;
the native D3D12 HLSL pixel shader receives the live world-space
positions/radii using 56 inline 32-bit root constants. The GPU draws
analytic ray/sphere intersections, highlights the selected object and
keeps the original energy torus and cinematic shock ring.

Clicking a sphere uses a ray from the actual HLSL camera to select
its real collision volume; clicking elsewhere uses the ray's local
z=0 plane intersection. Either interaction applies a real radial
impulse with distance attenuation to nearby bodies, so effects on
other spheres arise from the Jolt solver rather than predefined
shader trajectories. The caption shows the most recently selected
body and the number affected by the impulse.

Ray picking normalizes its camera direction with the pinned
Microsoft DirectXMath SIMD `XMVector3Normalize`; Jolt provides the
3D rigid-body contacts and impulse integration. This gives both
libraries a concrete, independently testable role.

The solver uses the same release DLL and ABI flags as the existing
`neon-physics-arena/JoltDifferential.cpp` test. The fixed-step
simulation uses the Jolt single-threaded job adapter; no additional
thread pool or external physics distribution is introduced.
The display is intentionally still single-threaded; this change
does not claim oneTBB-based parallel physics, GPU compute physics
or physically simulated energy-torus contacts.

**[not verified]** Native Jolt linkage, live GPU adapter selection,
shader constants, correct 3D picking, collisions and visual appearance
require execution and screenshot capture on the BCC64X Windows host.
