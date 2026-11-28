# OpenMP Galaxy — architecture, math and managed graphics

> **Status:** Interactive native C++23 source implemented; BCC64X desktop
> validation of the new version is **[not verified]**. The numerical
> benchmark and GUI have distinct acceptance gates.
>
> **Important:** the simulation is an analytic softened central potential,
> **not** direct gravitational interactions between all stars.

## 1. Single source of truth

The BuildEngine test consumes only the active packages from the catalog.
The compiler is BCC64X/Clang 20.1.7, targeting dynamically linked
native Windows 64-bit code with managed Mesa OpenGL 26.2.1.
Both user-facing targets share the same native Galaxy.cpp numerical
implementation; the GUI adds no separate gravitational algorithm.

| Component | Target/source | Responsibility |
| --- | --- | --- |
| Physics | Galaxy.cpp / Galaxy.h | Fixed-seed initial conditions and symplectic Euler under the external potential |
| Parallel numerical kernel | LLVM OpenMP | Serial, static, dynamic, guided scheduling over independent star indices |
| Scheduler | AsyncGalaxy.h / oneTBB task_group | Enqueue one bounded CPU batch, publish a completed immutable FrameSnapshot |
| Rendering | GalaxyRenderer.h / Mesa GL3.3 | VBO, point-sprite glow, procedural nebula, double RGBA16F trailing framebuffers |
| UI | viewer.cpp / OpenGLShowcase.h | SDL2 events, official Dear ImGui platform/render backends, settings, hover-only camera interaction |
| Backend | ManagedMesaControls.h | Softpipe, D3D12 Intel/NVIDIA or Zink and process-restart selection |
| Numerical acceptance | benchmark.cpp / async_test.cpp | Equal-seed OpenMP schedule reproducibility and actual TBB snapshot handoff |

### Runtime data flow

~~~mermaid
flowchart TD
   UI[SDL2 / Dear ImGui UI] --> Q[OneTBB bounded task request]
   Q --> PH[LLVM OpenMP physics in Galaxy.cpp]
   PH --> SNAP[Immutable stellar CPU snapshot]
   SNAP --> UP[UI-owned dynamic OpenGL VBO]
   UP --> STAR[GLSL point-sprite galaxy]
   PREV[Previous RGBA16F FBO] --> MIX[GLSL nebula / trail feedback]
   MIX --> STAR
   STAR --> DONE[Completed RGBA16F texture]
   DONE --> UI
~~~

OneTBB calls no OpenGL functions, and OpenMP integration does not touch
SDL, ImGui or GL resources. The UI thread alone owns the GL context,
timer queries, FBOs and live parameter widgets. The software
Softpipe GL pass remains on the UI context but renders at no more than
320×180. Thus the numerical CPU simulation is asynchronous; we do
**not** claim a separate offscreen WGL worker for this Galaxy renderer.

The worker alone modifies its Galaxy object. Once a batch has ended,
it publishes a shared immutable vector of packed star positions,
colors and brightness together with the physics revision, number of
completed steps, CPU duration and diagnostic energy. The GUI accepts
that snapshot without waiting for a running OpenMP job.

The CPU step time explicitly excludes VBO upload, GL shading and
SDL swap. The reported GPU pass uses at most 64 completed timer
queries and excludes CPU integration or end-to-end frame latency.

## 2. Physical mathematics

The dimensionaless potential, softened acceleration and seeded
circular velocity are

\[
\Phi(\mathbf r)=-\frac{\mu}{\sqrt{r^2+\varepsilon^2}},\qquad
\mathbf a(\mathbf r)=-\frac{\mu\mathbf r}
{(r^2+\varepsilon^2)^{3/2}},\qquad
v_c(r)=\sqrt{\frac{\mu r^2}{(r^2+\varepsilon^2)^{3/2}}}.
\]

The integrator updates velocity first and position second:

\[
\mathbf v_{n+1}=\mathbf v_n+\Delta t\,\mathbf a(\mathbf r_n),
\quad
\mathbf r_{n+1}=\mathbf r_n+\Delta t\,\mathbf v_{n+1}.
\]

Because there is no inter-star gravity, each star can be integrated
independently, and OpenMP avoids shared writable state.
The deterministic Xorshift initializer selects a tunable number
of arms, twist, scatter, thickness and bulge fraction. Preset
parameters and initial-position formulas are recorded in
[Description.md](Description.md).

The serial implementation is the numeric reference. Static,
dynamic and guided OpenMP schedules must reproduce equivalent
star positions and velocities from the same seed and step count,
with maximum component deviation at most 1e-6 in the CLI benchmark.
A future full N-body force has quadratic direct complexity
\(O(N^2)\), with Barnes–Hut an optional \(O(N\log N)\)
approximation. Neither is part of the current source.

## 3. Actual GPU workload and effects

The GalaxyRenderer GLSL 330 vertex shader rotates every completed
OpenMP star, projects it according to camera zoom and aspect ratio
and assigns a point size based on distance and brightness.
The fragment shader produces an exponential star core and halo,
a small sparkle term and artistic color-temperature control.
The backdrop uses time-dependent analytic trigonometric cloud
patterns and an exponential central glow.

Two alternating GL_RGBA16F framebuffer textures store persistent
trails without reading and writing one texture simultaneously.
The feedback rule is

\[
\mathbf C_{n+1} =
\lambda\mathbf C_n+(1-\lambda)\mathbf B(t)+
\mathbf S_{n+1}, \qquad 0\le\lambda\le0.98.
\]

The application may increase *render target* resolution from
100 to 150 or 200 percent on D3D12/Zink, while maintaining the
same 3D star positions. Softpipe's lower pixel resolution is not
a meaningful performance baseline against a higher-resolution GPU
viewport: a fair benchmark requires a matched workload.
The GPU does not execute the OpenMP gravitational kernel.

## 4. Native interaction and architecture contracts

The full-window stage contains exactly one ImGui
InvisibleButton for image hit-testing. Its draw list displays
the completed FBO texture using vertically flipped UVs.
The upper-right menu opens a separate scrollable settings panel.
This prevents menu sliders and backend selectors from also
activating orbit/zoom gestures. F1 and F11 remain provided
by the common OpenGLShowcase wrapper.

The presets and generation parameters may require a deterministic
reset of the analytic initial positions. Pure color, halo, camera
or exposure changes only alter the OpenGL shader uniforms,
not the CPU state. Gravity/softening/timestep settings can be
updated on the next bounded producer batch.

All third-party dependencies remain in the managed DLL closure:
LLVM OpenMP, oneTBB 2023.2.0, Dear ImGui 1.93.0,
SDL2 2.32.10, GLEW 2.3.1, Mesa OpenGL 26.2.1,
Vulkan Loader 1.4.368, DirectX-Headers 1.619.1 and
DXIL Validator 1.9.2609. Neither MSVC nor MinGW is used.
A requested backend is not evidence of actual hardware;
always inspect GL_RENDERER.

## 5. Testing and acceptance

CTest contains deterministic OpenMP comparisons for the default
galaxy, six-arm low-scatter disk and high-bulge five-arm disk.
An additional headless test performs **real asynchronous
oneTBB/OpenMP batches** and checks two successive independent
snapshots against direct serial reference positions, including
reinitialization after changing the structural parameters.

Interactive Windows acceptance separately requires: visible
stellar disk, nebula and persistent trails, responsive mouse
orbit/pan/zoom, working collapsible panel, preset changes and
pause/resume, GPU backend identity, and valid 100/150/200 percent
output for hardware. Close while the OpenMP worker is active
and ensure bounded shutdown; inspect both Release and Debug
builds if supported by the current managed packages.

**[not verified]** This document records implemented code and
expected acceptance. It does not assert measured frame rate,
working hardware backend selection, successful BCC64X build
or numerical test PASS until the operator supplies native output.
