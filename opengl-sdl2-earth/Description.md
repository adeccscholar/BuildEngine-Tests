# OpenGL Earth

## Showcase in action: science and architecture

### Why this example matters

Observe the same geometric world under changing viewpoint and illumination: a rotating textured globe, day/night lighting, animated stars and a separate 3D logo. Actual OpenGL textures and transforms provide the effects, not prerendered screenshots.

### The demonstration

Choose Earth Day, Earth Night and Logo. Orbit the camera, change the spotlight and zoom. Watch why a normal-facing surface is bright while the night-facing side becomes dark.

### Mathematical and technical foundations

$$I_{\rm diffuse}=k_d I_L\max(0,\widehat{\mathbf n}\cdot\widehat{\mathbf l}).$$

The equation provides context for the implemented numerical or rendering path. It is not evidence of runtime success or a claim that a simplified model represents every possible physical case.

### Native data flow and dependencies

```mermaid
flowchart LR
   S0["Scene / camera input"] --> S1["SDL2 OpenGL context"]
   S1["SDL2 OpenGL context"] --> S2["GLEW OpenGL functions"]
   S2["GLEW OpenGL functions"] --> S3["SOIL2 texture inputs"]
   S3["SOIL2 texture inputs"] --> S4["Lit globe and 3D logo"]
```

All package/library identities remain those declared in the existing showcase manifest. Existing build and verification instructions below are retained.

---


**Test purpose:** A textured rotating globe, star field and 3D logo demonstrate managed SDL2/OpenGL rendering.

This independent BuildEngine-Tests project exercises **SDL2, GLEW, SOIL2, OpenGL** with native BCC64X/C++23 consumer code. Its source and its runtime dependency closure are defined by this directory's CMake/IDE configuration and the BuildEngine package catalog.

**Programs:** OpenGLSDL2EarthDemo.

See [build.md](build.md), [LICENSE.md](LICENSE.md), [SBOM.md](SBOM.md) and the generated machine-readable CycloneDX declaration for each program. This page is test documentation, not a statement of verified production suitability.

## Applications and interactive operation

**`OpenGLSDL2EarthDemo.exe`** — Native interactive SDL2/OpenGL 3D logo and day/night Earth.

Use on-screen scene buttons for Logo, Earth Day, Earth Night. Logo mode: Left/Right and Up/Down orbit the camera, Home/End adjust spotlight azimuth, PageUp/PageDown change spotlight elevation, +/- or wheel changes camera distance. Earth mode: arrows move the light, Home/End pan the camera, +/- or wheel adjusts distance. Esc exits.

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes native Windows combobox controls over its SDL2 window and a nonblocking GPU timer around Earth/logo scene drawing. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.

## Three native OpenGL experiments: verified source model

This project has **three selectable visual states**, not three separate
rendering engines. All run on the same managed OpenGL 3.3 core SDL window.

| Mode | Real scene and asset | What is demonstrated |
| --- | --- | --- |
| **Logo** | Original OBJ/MTL adecc logo mesh, indexed triangles and vertex normals | 3D camera orbit, movable spotlight, metallic highlights, Fresnel-inspired edge effect, planar ground shadow |
| **Earth (Day)** | 96-slice × 64-stack sphere, `2k_earth_daymap.jpg` | Geographic surface image wrapped onto a rotating globe and illuminated with a movable light |
| **Earth (Night)** | The same geometry with `2k_earth_nightmap.jpg` | Night image and a separate lighting blend, not a procedurally generated city-light dataset |

Both Earth scenes display the separately textured radius-40
star background from `2k_stars_milky_way.jpg`. The Earth
sphere has model-space radius 2.0 and now uses a refined **192-slice × 128-stack** indexed triangle mesh (49,152 surface triangles), improving the silhouette and smoothness of the textured globe. The star sphere retains 96 slices × 64 stacks. SOIL2 reads the supplied JPG textures with mipmaps.
The Logo mode loads the actual OBJ file; it does not
replace the model with a generated procedural icon.

### Earth: light, camera and rotation

A light on a spherical orbit is positioned using azimuth
\(\alpha\), elevation \(\beta\) and radius \(R\):

\[
\mathbf L(\alpha,\beta,R)=
(R\cos\beta\cos\alpha,\,
 R\sin\beta,\,
 R\cos\beta\sin\alpha).
\]

The GLSL fragment shader uses the normalized interpolated normal
\(\mathbf n\) and light direction
\(\mathbf l=(\mathbf L-\mathbf p)/\|\mathbf L-\mathbf p\|\):

\[
d=\max(0,\mathbf n\cdot\mathbf l).
\]

The original illumination constants above are historical. The revised
fragment shader instead uses a smoothed day-night terminator, diffuse
day lighting, a stronger visible night map on the dark hemisphere and
an atmosphere-inspired edge rim. It is artistic rendering, not an
atmospheric optical simulation or physically calibrated astronomy.

Let (d=\max(0,\mathbf n\cdot\mathbf l)),
(h=\mathbf n\cdot\mathbf l), (\mathbf v) be the
normalized view direction and (\mathbf c_T) the selected day/night
texture color. The revised shader computes

\[
\begin{aligned}
\tau&=\operatorname{smoothstep}(-0.13,0.13,h),\\
L_{\rm day}&=0.065+0.935d,\\
\mathbf c_{\rm day}&=L_{\rm day}\mathbf c_T,\\
\mathbf c_{\rm night}&=(0.08+0.12d+0.90(1-\tau))\mathbf c_T,\\
r&=(1-\max(0,\mathbf n\cdot\mathbf v))^{3.2}.
\end{aligned}
\]

The mode selects the day or night expression. A blue rim color
interpolated by (\tau) adds atmosphere-like edge illumination
proportional to (r(0.22+0.42\tau)). In day mode a narrow
Phong-style reflection term using
\(\max(0,\operatorname{reflect}(-\mathbf l,\mathbf n)
\cdot\mathbf v)^{70}\) gives a restrained sunlit ocean-like
highlight. None of these terms alters the source map contents.

`uNightMode` selects which factor modulates the sampled day
or night surface color. The program does **not** model
solar ephemerides, atmospheric scattering, a physically
accurate terminator, or real-time astronomical night lights.
The Earth model matrix rotates slowly about the world Y axis;
`Update(dt)` advances this rotation independently of FPS.

### Logo: spotlight, metallic shading and ground projection

The original logo shader implements an artistically tuned
spotlight with a smooth transition between inner and outer
cutoffs (38° and 50°). The lit surface uses a normal-light
dot product, a Blinn-like half-vector reflection and a
Fresnel-inspired term:

\[
\mathbf h=\frac{\mathbf l+\mathbf v}
{\|\mathbf l+\mathbf v\|},\quad
s=\max(0,\mathbf n\cdot\mathbf h)^{p},\quad
F=(1-\max(0,\mathbf n\cdot\mathbf v))^5.
\]

The source's Logo material requests shininess \(p=112\),
metallic coefficient \(m=0.82\), and specular strength
\(1.90\). These are artistic shader controls, not a
calibrated physically based material model.

The flat ground shadow is generated by a homogeneous
projection matrix using the light vector and the ground
plane, rather than a shadow map or real-time ray tracing.
In compact matrix form,

\[
S=(\boldsymbol{\pi}\cdot\mathbf L)\,I
-\mathbf L\,\boldsymbol{\pi}^{\mathsf T},
\]

where \(\boldsymbol{\pi}\) is the homogeneous plane equation
and \(\mathbf L\) is the homogeneous light position. This
is a planar projected shadow, not a general 3D shadow
solution.

## Immersive scene and hardware supersampling (28 November 2026)

The native UI uses the original custom C++23/GLSL vertex-list
renderer, not Dear ImGui. A permanent **hamburger menu (three
horizontal strokes)** appears in the upper-right corner.
Clicking it hides or restores the original Logo/Earth mode
buttons and the managed **native Win32 Mesa backend and
adapter comboboxes**. The 3D scene already fills the SDL
backbuffer; hiding controls therefore removes visual
overlays rather than changing the 3D camera projection.
The current scene selection, camera, light and orbit
state are retained. The selector is placed below the
hamburger button to avoid control overlap.

**Mouse interaction is now scene-scoped**: the initial
left-button press must be on the rendered scene to capture
camera dragging; right-button dragging moves the scene's
light source. Left/right drags are ignored when they start in
the hamburger menu, visible scene-button panel or native
Win32 backend selector. They also do not continue rotating
the scene when the pointer enters those areas. Releasing the
button or losing window focus ends the gesture. The mouse
wheel continues to zoom only when hovered outside the UI
regions. Original keyboard shortcuts and controls remain
available.

Both scenes use the same sensitivities:
\(\Delta\alpha=0.007\,\Delta x\) radians for horizontal
mouse motion and \(\Delta\beta=-0.005\,\Delta y\) radians
for vertical motion, with elevation clamped to each camera
or light's permitted range. The Earth now has independent
camera orbit azimuth/elevation, rather than only an X-axis
camera offset. The globe's steady self-rotation continues
independently of these controls.

**F8** cycles through 100%, 150% and 200% scene resolution
on GPU-capable D3D12 or Zink backends. A separate RAII
`EarthHighResolutionBuffer` allocates a genuine
`GL_RGBA8` color texture and
`GL_DEPTH_COMPONENT24` depth renderbuffer.
The existing original Logo/Earth shaders render at the
larger dimensions before `glBlitFramebuffer`
downsamples the scene to the visible SDL backbuffer.
The mode buttons and menu are drawn **after** this
downsampling at the native display size, retaining
readable UI text.

For base drawable size \(W_0\times H_0\), the requested
scene resolution is

\[
W=\min(4096,\lceil sW_0\rceil),\qquad
H=\min(4096,\lceil sH_0\rceil),\qquad
s\in\{1,1.5,2\}.
\]

A 200% scale implies up to four times the scene pixel
work before the 4096-per-axis cap. Supersampling
affects rendered image quality and GPU processing
cost, **not** the number of source OBJ triangles
or Earth sphere vertices. **Softpipe** deliberately
retains direct native-resolution rendering and ignores
F8 supersampling to avoid unnecessary CPU software
fragment overhead. The existing **F1** About,
**F11** fullscreen and **F9** VSync controls remain
available.

### Higher-quality type and lighting

The original self-contained 5×7 bitmap UI now includes **distinct
lowercase glyphs** rather than converting all words to uppercase.
Labels are shortened and organized into a higher-contrast translucent
panel with a cyan accent strip. Each character is drawn with a small
dark drop shadow and bright foreground, using the existing native
OpenGL triangles and GLSL UI shader; **no external fonts, Dear ImGui
dependency or additional DLLs** are introduced. This is still
pixel typography, not vector-font antialiasing.

The 3D adecc logo now uses smooth exponential highlight compression
followed by a gamma-like power curve,

\[
\mathbf c_{\rm final}=
\left(1-e^{-1.08\max(\mathbf c,0)}\right)^{1/2.2},
\]

instead of abruptly clipping bright components to 1.0. The
metallic Fresnel and spotlight shader calculations remain the
same, and the projected ground shadow is retained.

The Earth lighting adjustments and its more finely tessellated
mesh preserve the actual day/night textures, normals, star
background, and managed Mesa backend; they do not substitute
procedural city data or claim physical atmosphere simulation.

### Managed libraries and evidence boundaries

| Managed dependency | Responsibility |
| --- | --- |
| SDL2 2.32.10 | Window, keyboard/mouse events and GL context lifecycle |
| GLEW 2.3.1 | OpenGL 3.3 extension functions and state |
| SOIL2 | Genuine JPG texture loading and mipmap creation |
| Mesa OpenGL 26.2.1 | Shared managed WGL runtime, Softpipe/D3D12/Zink selection |
| Vulkan Loader 1.4.368 | Vulkan runtime for Mesa Zink |
| DirectX-Headers 1.619.1 | Package dependency of Mesa D3D12 integration |
| DXIL Validator 1.9.2609 | Mesa D3D12 validation runtime dependency |

The original asset files in `graphics/` are installed
as declared CMake assets rather than silently replaced.
The day/night/star images are credited in the original
demo to Solar System Scope under CC BY 4.0; asset
provenance should remain visible with the scene.

The GL timer is taken around actual scene rendering, but
its rolling 64-sample mean is **not a complete swap or
UI frame-time metric**. This showcase contains no GPU
compute shader for physical models: its light calculations,
vertex transforms and image sampling are standard graphics
pipeline shader work. D3D12 and Zink may offer hardware
acceleration, but actual `GL_RENDERER` and controlled
same-resolution results are required before attributing
performance differences to the GPU.

**[not verified]** Native BCC64X compilation of the updated
hamburger, selector visibility, offscreen FBO creation,
100/150/200% downsampling, and window responsiveness still
require an operator's Windows test. The source modifications
are not themselves benchmark measurements.
