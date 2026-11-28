# OpenMP Galaxy — Living Cosmos

A native C++23 interactive spiral-galaxy laboratory. The numerical model
uses a deterministic analytic softened central potential, integrated
with LLVM OpenMP. oneTBB schedules complete CPU snapshot updates outside
the SDL2/ImGui event thread. The managed Mesa OpenGL 3.3 pipeline renders
actual stars with adjustable Gaussian halos, twinkling, a procedural
nebula and double-buffered persistent trails.

**The model is not a self-gravitating N-body solver.** GPU acceleration
currently applies to visualization, not the gravitational physics.

See [Description.md](Description.md) for all equations, parameters,
presets, dependencies, and mathematical/graphics distinctions.
See [architecture.md](architecture.md) for reproducibility and
work-ownership details. See [build.md](build.md) for exact BuildEngine
configure, build, CTest and acceptance commands.

## Applications

- **galaxy_benchmark.exe**: fixed-seed serial/static/dynamic/guided
  OpenMP numerical comparison, including two new parameterized test
  cases with six arms and a larger luminous bulge
- **galaxy_viewer.exe**: interactive, hardware-aware graphical laboratory
  with an ImGui side panel and a fullscreen-like immersive view

## Controls

| Input | Action |
| --- | --- |
| Left mouse drag in image | Orbit galaxy camera |
| Right mouse drag in image | Pan galaxy camera |
| Mouse wheel in image | Zoom |
| Upper-right three-line icon | Hide or restore parameter sidebar |
| F1 | About |
| F11 | Windowed / fullscreen |
| Sidebar: four presets | Grand design, broad disk, starburst, six arms |
| Sidebar: Structure | Stars, arms, twist, scattering, thickness, bulge |
| Sidebar: Physics | Gravity, softening, step, speed, threads and schedule |
| Sidebar: Light | Star size/glow, nebula, twinkle, trail decay, exposure, color |
| Sidebar: GPU | Softpipe, D3D12 Intel/NVIDIA, Zink and output scale |
| Sidebar: Diagnostics | CPU batch, energy, steps, actual renderer, GPU rolling mean |

A backend change starts a new process because WGL/Gallium driver selection
must occur before the OpenGL context is created. Softpipe retains a
320x180 CPU-software preview, while hardware D3D12/Zink can render at
100%, 150%, or 200% of the DPI-adjusted viewport resolution, capped
at 4096 pixels per axis.

## Runtime requirements

The managed packages are **llvm-openmp**, **oneTBB 2023.2.0**,
**SDL2 2.32.10**, **Dear ImGui 1.93.0**, **GLEW 2.3.1**,
**Mesa OpenGL 26.2.1**, with the declared Vulkan/DirectX/DXIL
dependency closure. No MSVC/MinGW or uncontrolled DLL lookup is
introduced. GPU device names are never inferred from selection alone:
check the reported GL_RENDERER.

The default CTest and two additional parameterized CTests verify the
serial/parallel numerical state independently of the GL viewer.
**[not verified]** The new GUI and these additional tests still require
native BCC64X compilation and desktop acceptance.
