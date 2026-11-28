# Geospatial and Skia

## Scientific showcase: experience and mechanisms

### What the visitor experiences

Address records become navigable density landscapes. Show the same points as a Skia map, Gaussian density map and artificially elevated SDL2/OpenGL terrain. Switch between serial, oneTBB and OpenMP implementations, and compare timing on identical data.

### Demonstration sequence

Open the viewer; use 1/2/3 for points, density and relief, S/T/P for execution backends. Pan, zoom and rotate the synthetic terrain. The altitude is a visualization of address density, not measured geography.

### Mathematical background

$$D(i,j)=\sum_{u,v}G_\sigma(i-u)G_\sigma(j-v)n(u,v),\qquad G_\sigma(t)\propto e^{-t^2/(2\sigma^2)}.$$

The equation describes the relevant mathematical mechanism, rather than independently proving any performance, physical fidelity or runtime success.

### Native pipeline and managed dependencies

```mermaid
flowchart LR
   A0["Address coordinates"] --> A1["fast_float numeric parsing"]
   A1["fast_float numeric parsing"] --> A2["Grid density and Gaussian smoothing"]
   A2["Grid density and Gaussian smoothing"] --> A3["oneTBB or OpenMP scheduling"]
   A3["oneTBB or OpenMP scheduling"] --> A4["Skia map and SDL2/OpenGL terrain"]
```

The diagram describes data responsibilities. BuildEngine-managed libraries remain versioned package dependencies; a successful visual display cannot replace the declared headless correctness checks.

---


**Test purpose:** Renders terrain and geographic data while comparing OpenMP and oneTBB processing.

This independent BuildEngine-Tests project exercises **Skia, oneTBB, llvm-openmp, fast_float, SDL2, GLEW, zlib, bzip2, brotli, JPEG, libpng, HarfBuzz, FreeType** with native BCC64X/C++23 consumer code. Its source and its runtime dependency closure are defined by this directory's CMake/IDE configuration and the BuildEngine package catalog.

**Programs:** geospatial_benchmark, geospatial_viewer, geospatial_terrain.

See [build.md](build.md), [LICENSE.md](LICENSE.md), [SBOM.md](SBOM.md) and the generated machine-readable CycloneDX declaration for each program. This page is test documentation, not a statement of verified production suitability.

## Applications and interactive operation

**`geospatial_benchmark.exe`** — Geospatial calculation and raster benchmark.

**`geospatial_viewer.exe`** — Interactive native Win32/Skia 2D address-point, density and relief view.

**`geospatial_terrain.exe`** — Interactive SDL2/OpenGL synthetic address-density terrain.

2D Skia viewer: Ctrl+O opens flat address data, Ctrl+D opens street data/hierarchy, 1/2/3 selects point/density/relief view; S/T/P selects serial/oneTBB/OpenMP; +/- changes cell size; wheel zooms around pointer, left-drag pans, 0 resets extent. 3D terrain viewer: F opens file, D opens directory, L reloads, drag-and-drop changes source, left-drag rotates, wheel zooms, 1/2/3 selects top/side/oblique view and Esc exits. Synthetic elevations describe address density, not physical terrain.

## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes native Windows combobox controls and a GPU timer in the GeoSpatial **terrain** executable; the separate Skia/GDI viewer is unchanged. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.
