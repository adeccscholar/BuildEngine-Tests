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

## Distinct direct impacts, bounded attraction and 3D camera (29 November 2026)

The original physics interaction used nearly the same radial impulse
for a directly clicked sphere and the rest of the objects, and the
very small center attraction did not reliably retain objects in view.
This was changed to two physically distinct effects:

- **Direct hit**: native Jolt ray/sphere selection through the actual
  camera, followed by a strong directional impulse into the selected
  body, recorded as `direct` in the diagnostic log.
- **Shock ring**: a much weaker distance-squared falloff Jolt impulse
  applied to bodies within 2.15 local world units, recorded as `wave`.
- **Central attraction**: an independent mass-neutral, damped,
  center-directed velocity update at 120 Hz, with an additional
  nonlinear inward acceleration past radius 2.2 and a safety speed
  cap. Bodies remain true collidable Jolt spheres; there is no
  artificial trajectory replacement.
- **Visible contacts**: genuine `Jolt::ContactListener::OnContactAdded`
  events select one participating body for a short amber/orange
  HLSL flash and produce `SHOWCASE|CONTACT|Jolt` records.

The real camera is now shared between CPU picking and the HLSL
projection. Left **click** selects/impacts a sphere; left **drag**
orbits; right **drag** pans; mouse **wheel** zooms; C resets the view.
F1 shows controls, Space pauses, F11 toggles fullscreen, Up/Down
adjust energy, Esc exits. Orbit/pan/zoom do not alter the physical
Jolt scene. After a window resize, native DXGI swapchain buffers are
recreated to match the actual client viewport dimensions.

The shader receives the twelve true Jolt sphere transforms plus the
camera's yaw, pitch, distance, target, and a recent contact flash.
Its 64 root constants exactly fill the maximum permitted D3D12
32-bit root-constant signature. If the design expands further,
switch to a managed constant-buffer resource instead of increasing
the root signature size.

**[not verified]** This change has not been compiled or run on the
BCC64X Windows workstation. Validate CMake, Jolt, DXC, native D3D12
rendering and interactive picking before treating visuals as accepted.

## Orbit stabilization and collision recovery (29 November 2026)

The old center-attracting, velocity-damping field gradually removed
the satellites' angular momentum, so bodies converged into the
middle. The Jolt model now begins with three slightly different
annular radii (`1.35`, `1.51`, `1.67` local units). Each
satellite has a tangential circular velocity
`v = sqrt(mu/r)` for gravitational parameter `mu = 3.2`.

The fixed 120 Hz solver combines inverse-square inward acceleration,
radial orbit-restoration and radial damping, while separately
restoring tangential velocity toward the correct circular speed.
This is **assisted orbit dynamics** rather than an unmodified
Kepler two-body simulation: the ring-restoration controller is
intentional to make a stable, interactive gaming showcase.
Impulses and collision contacts still modify real Jolt velocities
and positions; bodies are never teleported onto scripted paths.

Twelve dynamic satellites now use explicit Jolt mass `1.0`,
low contact friction, restitution `0.94` and linear-cast
motion quality. A physically static, highly elastic central
Jolt sphere at radius `0.52` collides with satellites; its
visual HLSL sphere was aligned to the same world-space center
and radius. The torus remains a separate decorative energy field.

A direct mouse hit applies a much larger native impulse
(`2.4 * energy`) to the selected body, whereas the regional
shock applies `0.09 * energy * falloff` to nearby bodies.
After a hit, the body's radial excursion and orbital eccentricity
are damped progressively by the orbit controller. Real
satellite/satellite and satellite/core contacts produce Jolt
restitution, not a color-only animation. The existing
`ContactListener` flash simply makes these real contacts visible.

These numerical constants are **initial tuning parameters**, not
measured results. Actual responsiveness, stable orbits, and
contact rebound are **[not verified]** until native execution.


## Sound design: miniaudio 0.11.26 (29 November 2026)

Neon Rift reuses the exact managed miniaudio package from Pulse Engine.
There are no external sound assets, sample packs, audio downloads,
additional audio runtimes or SDK installations. All sounds are original
procedural stereo PCM synthesized from actual gameplay events:

| Event | Sound effect |
| --- | --- |
| Direct satellite hit | Strong descending transient with a clear attack |
| Physical area shockwave | Lower, longer sweeping energy pulse |
| Genuine Jolt contact | Short high-frequency metallic collision pulse |

A native Windows selection box in the upper-right corner offers
**Off**, **Neon**, **Arcade**, and **Cinematic**. Off is the initial
state and does not open the operating system's sound device.
Neon produces bright electronic harmonics, Arcade offers harder
waveshaped game sounds, and Cinematic produces lower and longer tones.
An adjacent slider adjusts the master level from 0 to 100 percent
(default 55 percent). On audio-device failure, the selection reverts
to Off and displays a clear unavailable-device status.

Playback starts only after explicit profile selection, and selecting
Off stops the device. A lock-free bounded single-producer/single-
consumer queue passes game events to the miniaudio callback without
allocating, waiting or touching Win32 UI. Up to 24 sounds can overlap;
excess events may be dropped to keep rendering responsive.
Stereo pan follows the mouse click or the camera-projected position
of the actual colliding Jolt body. Rapid collision sounds are throttled.

The device-free headless regression validates 3 profiles by 3 event
types for finite, bounded, nonzero PCM, stereo panning and distinct
synthesis profiles. Tests do not require speaker hardware.

**[not verified]** Native BCC64X compilation, speaker playback and
toolbar layout across Windows DPI settings still require actual
execution on the development workstation.


## Native always-visible control bar (29 November 2026)

The original native Windows audio selectors shared the same top-level
window client area with the D3D12 flip swapchain. Present overwrote or
obscured the controls. In addition, GPU selection was command-line-only
and there was no actual graphics adapter dropdown.

The window now has two physically separate native Win32 regions:
a fixed-height **90-pixel top control bar** and a dedicated
child `BuildEngineNeonRiftViewport` window below it. Only the child
HWND is supplied to `IDXGIFactory4::CreateSwapChainForHwnd`.
The parent has `WS_CLIPCHILDREN` and paints its toolbar with
`COLOR_BTNFACE`; it never presents D3D12 frames to the toolbar.
The controls persist across normal and F11 fullscreen operation.
The viewport has its own mouse coordinates for Jolt picking,
camera orbit/pan/zoom, shader aspect ratio, and real DXGI resize.

The toolbar contains a **Graphics** dropdown with
`Automatic (prefer NVIDIA)` and every hardware adapter enumerated
by Windows DXGI, shown by its real description. The active adapter
is also displayed next to the selector. Unlike earlier vendor-only
options, explicit in-GUI selection uses `DXGI_ADAPTER_DESC1.AdapterLuid`
to identify a specific physical adapter, even if the system has
multiple NVIDIA or Intel GPUs.

When selection changes, the renderer releases its old D3D12 device,
command queue and swapchain after the last frame fence; a replacement
is then created on the chosen adapter. On failure it recreates the
prior known-good adapter and restores the dropdown. Physics, camera,
simulation time, audio playback and selected audio profile remain
unmodified. The rolling 64-frame wall-time benchmark is reset on GPU
change, and the log records a `SHOWCASE|GPU|switch` PASS/FAIL entry.

The **Sound** dropdown and **Volume** slider are permanently visible
in the toolbar's second row. Sound is still Off by default and
speaker device creation remains explicit via user selection.

**[not verified]** Native window layout, D3D12 child-window
swapchain creation, GPU switching, adapter rollback and audio
controls have not been tested on the Windows desktop. A successful
compile or CLI shader test alone is insufficient to accept this UI.
