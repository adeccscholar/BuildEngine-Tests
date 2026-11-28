# OpenMP galaxy

## Showcase in action: science and architecture

### Why this example matters

Explore a stylized star galaxy whose particles move in a seeded analytic central potential. OpenMP parallelizes updates, while SDL2/OpenGL renders star motion. The experiment is about deterministic numerical workloads and scheduling, not a gravitational N-body solver.

### The demonstration

Rotate the galaxy, pause, switch serial/static/dynamic/guided scheduling and compare CPU time, steps per second and effective threads on the same simulation state.

### Mathematical and technical foundations

$$\mathbf a(\mathbf r)=-\frac{GM\,\mathbf r}{\left(\|\mathbf r\|^2+\varepsilon^2\right)^{3/2}}.$$

The equation provides context for the implemented numerical or rendering path. It is not evidence of runtime success or a claim that a simplified model represents every possible physical case.

### Native data flow and dependencies

```mermaid
flowchart LR
   S0["Seeded star positions"] --> S1["Analytic central-force update"]
   S1["Analytic central-force update"] --> S2["LLVM OpenMP scheduling"]
   S2["LLVM OpenMP scheduling"] --> S3["CPU star trajectory buffer"]
   S3["CPU star trajectory buffer"] --> S4["SDL2 OpenGL starfield"]
```

All package/library identities remain those declared in the existing showcase manifest. Existing build and verification instructions below are retained.

---


**Test purpose:** Visualizes a particle galaxy and benchmarks native OpenMP simulations through an SDL2/OpenGL viewer.

This independent BuildEngine-Tests project exercises **llvm-openmp, SDL2, GLEW** with native BCC64X/C++23 consumer code. Its source and its runtime dependency closure are defined by this directory's CMake/IDE configuration and the BuildEngine package catalog.

**Programs:** galaxy_benchmark, galaxy_viewer.

See [build.md](build.md), [LICENSE.md](LICENSE.md), [SBOM.md](SBOM.md) and the generated machine-readable CycloneDX declaration for each program. This page is test documentation, not a statement of verified production suitability.

## Applications and interactive operation

**`galaxy_benchmark.exe`** — Deterministic galaxy-simulation benchmark.

**`galaxy_viewer.exe`** — Interactive SDL2/OpenGL 3.3 star galaxy with CPU OpenMP updates.

Left-drag rotates, right-drag or arrows pan, wheel zooms. F1/F2/F3 select top/edge/oblique cameras; C resets camera; Space pauses; R resets seeded stars; 1/2/3/4 select serial/static/dynamic/guided; +/- changes threads; [ and ] change simulation speed; Esc exits. Window title reports FPS, simulation steps/s, CPU timing and GPU. The star dynamics model an analytic central potential, not N-body gravity.

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes native Windows combobox controls and a GPU timer for the OpenMP-generated point-cloud draw; its CPU simulation benchmarks remain independent. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.
