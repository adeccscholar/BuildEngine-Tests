# DXC Shader Foundry — The Language of Light

[TOC|Content]

## Experience

A rotating, iridescent vault of refracted rings illustrates the journey from code to light. Beside the live GLSL stage, an authentic DXC 1.9.2609 compiler compiles a Shader Model 6.0 compute shader **through IDxcCompiler3**, returning DXIL object bytes, a native compiler status and elapsed compilation time.

**There are two explicitly different pipelines:** the real native HLSL → DXIL compiler test and the separate real OpenGL → GLSL animation. The DXIL blob is *not* represented as having been executed by the OpenGL shader. A later pure Direct3D 12 showcase can consume native DXIL through a D3D12 command queue and pipeline-state object; that is not asserted here.

## Mathematical background: compiler experiment versus rendered scene

Shader Foundry has **two intentionally independent mathematical programs**.
The managed DXC compiler translates an embedded HLSL compute shader into
Shader Model 6.0 DXIL. A separately authored GLSL 3.30 fragment shader
creates the animated image using the managed Mesa OpenGL implementation.
The DXIL object is **not dispatched or displayed** by this application.
Consequently, the DXC compiler result and OpenGL visual result must be
evaluated separately.

### HLSL: radial wave texture (DXIL compilation only)

The HLSL source declares `RWTexture2D<float4> Destination : register(u0)`
and a thread-group shape of `[numthreads(8,8,1)]`. Its entry point
receives a global `SV_DispatchThreadID`. For a hypothetical
1024 × 576 output image, each pixel with integer coordinates
\((i,j)\) is evaluated at its center:

\[
u=\frac{i+0.5}{1024},\qquad
v=\frac{j+0.5}{576},\qquad
\rho=\sqrt{(2u-1)^2+(2v-1)^2}.
\]

The radial intensity is a cosine wave whose values remain within
the unit interval:

\[
w(u,v)=0.5+0.5\cos(36\rho),\qquad 0\le w\le1.
\]

Each thread would write the following RGBA result:

\[
\mathrm{Destination}[i,j]=(w(u,v),\ u,\ v,\ 1).
\]

The red channel would form concentric bright and dark rings, while the
green and blue channels would encode the horizontal and vertical
coordinates. The HLSL shader contains no time-dependent animation.
For this image size the theoretical D3D12 dispatch would be
`Dispatch(128, 72, 1)`, as 1024 and 576 are divisible by
the 8 × 8 thread-group dimensions. **Shader Foundry does not create a
D3D12 compute pipeline or perform this dispatch.** The calculation is
specified by HLSL source but not executed in this application.

The native verification loads the managed `dxcompiler.dll`, creates
`IDxcCompiler3`, compiles UTF-8 HLSL using
`-E main -T cs_6_0`, checks the DXC result status, and retrieves
`DXC_OUT_OBJECT`. An object longer than 64 bytes is required.
The displayed compile duration measures only the
`IDxcCompiler3::Compile` invocation with a steady clock.
Neither DXIL numerical output nor GPU execution time is measured.
No generated DXIL file is written by the current implementation.

### GLSL: a periodic illuminated torus and sphere

The actual image is generated pixel by pixel using an OpenGL 3.3
fragment shader. It renders repeated, corrugated torus-like structures,
a central spherical component, spectral colors and luminous halos.
The light effects are procedural: they do not implement physical
refraction or a physically based participating medium.

For the pixel position \((x_f,y_f)\) in an offscreen framebuffer of
width \(W\) and height \(H\), the shader defines the aspect-corrected
ray coordinates and a fixed camera:

\[
\mathbf u=\frac{(x_f,y_f)-(W/2,H/2)}{\max(H,1)},\quad
\mathbf r_o=(0,0,4.9),\quad
\mathbf r_d=\frac{(u_x,u_y,-1.6)}
{\sqrt{u_x^2+u_y^2+1.6^2}}.
\]

Each sampled scene point undergoes two coordinate-plane rotations,
exactly as implemented by `p.xz *= turn(uOrbit + 0.2*uTime)`
and `p.xy *= turn(0.12*uTime)`. With \(\mathbf p'\)
denoting the rotated point, the shader applies periodic wrapping:

\[
\mathbf q=\operatorname{mod}(\mathbf p'+2.6,\ 5.2)-2.6.
\]

The `mod` operation is componentwise. The local torus has major
radius 1.15 and tube radius 0.13, with signed-distance approximation

\[
d_T(\mathbf q)=
\sqrt{\left(\sqrt{q_x^2+q_y^2}-1.15\right)^2+q_z^2}-0.13.
\]

Its angular ripples have amplitude 0.045 and a 12-fold frequency.
A sphere with radius 0.35 is combined with the torus using the
minimum of their distances:

\[
\begin{aligned}
d_R(\mathbf q,t)&=
0.045\sin\left(12\operatorname{atan2}(q_y,q_x)+t\right),\\
d_S(\mathbf q)&=\|\mathbf q\|-0.35,\\
d_{\mathrm{world}}(\mathbf q,t)&=
\min\left(d_T(\mathbf q)+d_R(\mathbf q,t),\ d_S(\mathbf q)\right).
\end{aligned}
\]

This is not a globally exact signed-distance field after the ripples
and periodic wrapping. It is a **distance approximation** used for
the visual ray marcher.

### Ray marching, visible geometry and lighting

For each pixel the shader starts at \(\ell_0=0\), evaluates
\(\mathbf p_k=\mathbf r_o+\ell_k\mathbf r_d\), and advances by

\[
\ell_{k+1}=\ell_k+
\max\left(0.025,\ 0.70\left|
d_{\mathrm{world}}(\mathbf p_k,t)\right|\right).
\]

The loop performs **at most 82 iterations**. It stops on a surface hit
when \(\left|d_{\mathrm{world}}\right|<0.008\), or when the
accumulated ray distance exceeds 13. The 0.70 scaling and minimum
0.025 step are implementation details; they are not an analytical
guarantee of perfect intersection for a modified distance function.

At a hit the surface normal is approximated by central differences
with \(\varepsilon=0.003\). For the x component:

\[
(\nabla_\varepsilon d)_x =
d(\mathbf p+\varepsilon\mathbf e_x)-
d(\mathbf p-\varepsilon\mathbf e_x),\qquad
\mathbf n=\frac{\nabla_\varepsilon d}
{\|\nabla_\varepsilon d\|}.
\]

The analogous y and z differences form the other components.
The common factor \(1/(2\varepsilon)\) is omitted because the
result is normalized. Diffuse-style light intensity is

\[
L=0.28+0.72\left|
\mathbf n\cdot
\frac{(-0.7,\,0.5,\,1)}{\|(-0.7,\,0.5,\,1)\|}
\right|.
\]

The absolute value intentionally produces two-sided artistic
illumination, not one-sided physical Lambertian lighting.

### Spectral color, halo and tone mapping

Each ray-marching sample accumulates an exponentially weighted glow.
For the source's three-channel phase vector
\(\boldsymbol\phi=(0.4,2.0,4.5)\) and the user-selected
energy \(E=\texttt{uComplexity}\), the exact contribution is

\[
\begin{aligned}
\mathbf s(\ell,t)&=
0.5+0.5\cos(\boldsymbol\phi+0.3\ell+0.23t),\\
\Delta\mathbf c_{\mathrm{glow}}&=
e^{-18|d_{\mathrm{world}}|}
\,\mathbf s(\ell,t)\,(0.007+0.013E).
\end{aligned}
\]

Cosine operates componentwise, producing separate red, green and blue
phases. At a detected surface, another spectral term is added:

\[
\Delta\mathbf c_{\mathrm{surface}}=
L\left[0.5+0.5\cos\left(
(0.4,2.4,4.5)+0.35\ell+0.3t\right)\right].
\]

The shader starts with a dark-blue background
\(\mathbf c_0=(0.002,0.006,0.03)\) and applies componentwise tone
mapping after accumulating the samples:

\[
\mathbf c_{\mathrm{display}}=
\left(1-e^{-1.5\mathbf c}\right)^{0.87},
\qquad \alpha=1.
\]

The result should be an animated field of luminous, ribbed rings and
small spherical forms against a mostly dark background. The halo is
artistic distance-weighted light accumulation, not a simulation
of transparent optical glass.

### Interactive controls and what they actually change

| User interface | GLSL uniform | Mathematical effect |
| --- | --- | --- |
| **Geometry energy** (0.2 to 1.0) | `uComplexity` | Increases the coefficient of accumulated halo radiance; it does **not** change torus radius, ripple count or ray-march iterations |
| **Orbit angle** (-3.14 to 3.14) | `uOrbit` | Rotates scene sampling in the XZ plane; the camera origin itself remains fixed |
| **Animation** | `uTime` | Alters scene rotations, corrugation phase and spectral color phases |
| **Mesa backend** | Selected before WGL creation | Changes how the independent GLSL image is rendered, without changing the HLSL source or DXC compiler output |

The GLSL program runs up to 82 distance evaluations per visible pixel
and may evaluate the scene again for surface normals. This makes
software ray marching costly at large resolutions. The interactive
Softpipe adaptation uses a oneTBB-scheduled shared WGL context and a
**160 × 90** preview; D3D12/Zink and `--verify-gl` retain
their original rendering path. The window caption shows the arithmetic
mean of up to 64 *completed* OpenGL timer-query passes, not compilation
latency or a complete CPU-plus-GPU frame time.

**Visual acceptance:** a persistently black scene is not expected.
The HLSL compile test, correct OpenGL image, measured GL renderer
identity and responsive interactive Softpipe controls are distinct
acceptance criteria. **[not verified]** BCC64X runtime execution
and cross-context image visibility remain to be verified on Windows.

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
