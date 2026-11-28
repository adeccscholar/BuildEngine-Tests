# OpenMP Galaxy — Living Cosmos

## Scientific purpose and the actual implementation

OpenMP Galaxy is a configurable, reproducible spiral-galaxy experiment. Three
distinct workloads operate together: **LLVM OpenMP** integrates CPU stellar
orbits, **oneTBB** schedules bounded physics batches away from SDL/ImGui,
and **Mesa OpenGL 3.3** renders the completed stellar positions with new
cinematic effects. The simulation describes independent stars in a *fixed
analytic softened central potential*, **not** self-gravitating N-body physics.
The arms, bulge and colors are visualization-friendly initial conditions,
not measured stellar populations or a physical density-wave solution.

## Real galaxy structure variants

| Preset | Stars | Arms | Twist | Scatter | Thickness | Bulge |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Grand design / four arms | 35,000 | 4 | 0.82 | 0.65 | 1.00 | 0.14 |
| Andromeda / broad disk | 65,000 | 3 | 0.57 | 0.90 | 0.75 | 0.27 |
| Starburst / luminous core | 90,000 | 5 | 1.12 | 0.62 | 1.40 | 0.36 |
| Delicate spiral / six arms | 45,000 | 6 | 1.35 | 0.32 | 0.45 | 0.09 |

The parameters may also be edited individually: 5,000–150,000 stars,
2–8 spiral arms, arm twist/scatter, disk thickness, central bulge
fraction, softened gravity, fixed time step, simulation speed,
OpenMP schedule and worker count. The seed is deterministic.

For disk star \(i\), random variates \(u,v,w\in[0,1)\), arm index
\(j=i\bmod A\), arm count \(A\), arm twist \(k_s\), scatter
\(\sigma_s\), and thickness \(h\), the real source uses

\[
\begin{aligned}
r&=0.35+8\sqrt{u},\\
\theta&=\frac{2\pi j}{A}+k_sr+(v-0.5)\sigma_s,\\
(x,y)&=(r\cos\theta,r\sin\theta),\\
z&=(w-0.5)(0.12+0.07r)h.
\end{aligned}
\]

Bulge stars are selected with probability \(b\), assigned
\(r_b=0.15+1.90\sqrt{u_b}\) and a random angle \(2\pi v\),
with 2.5 times the vertical spread. These are *initial positions*,
not a dynamically calculated equilibrium bulge.

### Central gravitational potential

With dimensionless gravity parameter \(\mu\), softening
\(\varepsilon>0\), and location \(\mathbf r\), the actual model is

\[
\Phi(\mathbf r)=-\frac{\mu}{\sqrt{\|\mathbf r\|^2+\varepsilon^2}},
\qquad
\mathbf a(\mathbf r)=
-\frac{\mu\mathbf r}{(\|\mathbf r\|^2+\varepsilon^2)^{3/2}}.
\]

The near-circular seeded velocity uses

\[
v_c(r)=\sqrt{\frac{\mu r^2}
{(r^2+\varepsilon^2)^{3/2}}}.
\]

A fixed-step *kick–drift symplectic Euler* integrator evolves each
star independently:

\[
\mathbf v_{n+1}=\mathbf v_n+\Delta t\,\mathbf a(\mathbf r_n),
\qquad
\mathbf r_{n+1}=\mathbf r_n+\Delta t\,\mathbf v_{n+1}.
\]

The reported *energy* is an unnormalized sum of specific
unit-mass orbital energies:

\[
E=\sum_i\left(
\frac{\|\mathbf v_i\|^2}{2}-
\frac{\mu}{\sqrt{\|\mathbf r_i\|^2+\varepsilon^2}}
\right).
\]

It is not photometric or GPU energy, and does not establish physical
realism. Future direct N-body gravity or Barnes–Hut remain distinct
planned algorithms, not features of this implementation.

## Cinematic GPU effects

All visible stars come from **real, completed OpenMP numerical
snapshots**, uploaded to a dynamic vertex buffer. The GLSL star
shader projects each point through a user-controlled orbit,
tilt, perspective, pan and point size. The fragment shader
calculates a narrow bright core, a soft Gaussian-style halo,
and a narrow spark component within each point sprite.

For centered sprite coordinate \(\mathbf q=2\mathbf{uv}-1\),
\(r^2=\mathbf q\cdot\mathbf q\), and glow setting \(G\),

\[
L_{\rm sprite}=
1.6e^{-24r^2}
+0.35G e^{-5.6r^2}
+0.12(1-|q_xq_y|)^{22}e^{-15r^2}.
\]

Outside the unit disc fragments are discarded. **Twinkling**
applies a deterministic time modulation using the actual
stellar coordinates as phase inputs. **Exposure** and
**Warm/cool color** alter the GL appearance but not the
stellar orbits. A separate GLSL pass adds procedural
spiral-shaped cloud radiance, dust bands and a luminous
galactic center; it is an artistic nebula, not a simulation
of interstellar gas.

**Persistent star trails** use *two alternating
GL_RGBA16F framebuffers*. The completed previous frame
is attenuated by an adjustable factor \(\lambda\),
the procedural background is refreshed and the newly
rendered real stars are added:

\[
\mathbf C_{n+1}=\lambda\mathbf C_n+
(1-\lambda)\mathbf B(t)+\mathbf S_{n+1},
\quad 0\le\lambda\le0.98.
\]

The feedback is retained in high-dynamic-range GL_RGBA16F textures, but
the final screen image uses a **separate RGBA8 presentation framebuffer**.
A GLSL tone-mapping stage prevents bright overlapping trails from simply
being clipped:

\[
\mathbf C_{\rm screen}=
\left(1-\exp(-0.88\,\max(\mathbf C_{\rm HDR},0))\right)^{1/2.2}.
\]

A gentle radial vignette darkens the extreme screen corners. This is
an artistic exponential exposure curve, not a spectral/radiometric
calibration. The point-sprite pixel size is adjusted for hardware
supersampling so it retains a consistent apparent size on the
displayed viewport.

The controls **Star size**, **Stellar glow**, **Twinkling**,
**Nebula intensity**, **Persistent star trails**,
**Exposure** and **Warm/cool color** apply exclusively
to rendering. **Clear trails** invalidates the prior
framebuffer history. **Animated visual effects** can
be frozen while the CPU galaxy continues integrating.

## Direct graphical controls and parameters

A small three-stroke hamburger icon is always visible
at the top-right. It opens/closes a scrollable right
sidebar. Closing the panel gives the rendered galaxy
essentially the full application width, retaining the
numerical state, camera and GPU backend.

| Mouse/key | Actual action |
| --- | --- |
| Left mouse drag **inside image** | Orbit galaxy azimuth and elevation |
| Right mouse drag **inside image** | Pan camera |
| Mouse wheel **inside image** | Zoom |
| Hamburger icon | Hide/show all options |
| Preset selection | Deterministically reinitialize a different spiral configuration |
| Pause / Resume | Stop/start CPU timesteps, keep UI and GPU display available |
| Reset seeded stars | Rebuild initial stars and clear persistent trails |
| F1 / F11 | Showcase information / fullscreen |

The viewport is exactly one Dear ImGui interaction item;
the completed OpenGL image is drawn onto its rectangle.
Controls are separately hit-tested. On the managed GPU
backends, **100/150/200% render resolution** uses actual
DPI-aware offscreen pixel dimensions, each capped at 4096.
Softpipe uses a smaller interactive 320×180-pixel
CPU software preview but does not lower the physical
stellar population or its OpenMP work.

## Managed libraries and their responsibilities

| Package | Version | Role |
| --- | --- | --- |
| llvm-openmp | active BuildEngine version | CPU numerical integration; serial/static/dynamic/guided execution |
| oneTBB | 2023.2.0 | Asynchronous short work scheduling and immutable snapshot handoff |
| SDL2 | 2.32.10 | Windows GL window, events and application lifecycle |
| Dear ImGui | 1.93.0 | Editable scientific controls, hamburger sidebar and official SDL2/OpenGL3 rendering |
| GLEW | 2.3.1 | OpenGL shaders, VBOs, framebuffer textures and timer queries |
| Mesa OpenGL | 26.2.1 | Managed WGL path with Softpipe, Gallium D3D12 and Zink |
| Vulkan Loader | 1.4.368 | Zink/Vulkan runtime |
| DirectX-Headers | 1.619.1 | Mesa D3D12 dependency |
| DXIL Validator | 1.9.2609 | Shared DXIL validation runtime for Mesa D3D12 |

The viewer **does not** implement CUDA, HLSL compute, OpenGL compute
or GPU-accelerated gravitational dynamics. The GPU renders
a completed CPU-generated array of particle positions.

The display reports current star count, OpenMP workers, numerical
time per completed CPU batch, number of physics steps,
the energy diagnostic, actual GL_RENDERER and the rolling
mean of up to 64 **completed GPU pass measurements**.
The CPU timing excludes OpenGL upload/draw; GPU timing excludes
OpenMP simulation and whole-frame presentation.

The separate *galaxy_benchmark* executable compares identical
seeded inputs under serial, static, dynamic and guided scheduling.
It rejects a maximum velocity or position deviation above
\(10^{-6}\). The default CTest and two additional
parameterized six-arm and high-bulge CTests exercise
the native producer independently of the desktop.

**[not verified]** These modifications are committed
but have not yet been compiled or run on BCC64X Windows.
The mathematical models and API calls are source-inspected;
live rendering, GPU identity, shader compilation,
software responsiveness and new CTest passes remain
subject to native acceptance.

Related documentation: [architecture.md](architecture.md),
[build.md](build.md), [README.md](README.md),
[LICENSE.md](LICENSE.md).
