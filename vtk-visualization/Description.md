# VTK Scientific Visualization Laboratory

## Showcase key visual and runtime replacement

![Original generated concept illustration: VTK surface extraction and volumetric representation](/images/showcase/vtk-visualization/tile.svg)

*Generated concept illustration, not an actual runtime screenshot.* The image depicts the data flow and scientific purpose of this project. Its geometry and display panels are explanatory, not evidence that the application produced those pixels.

**Runtime evidence:** Press **F11** to toggle fullscreen/windowed mode and **F1** for the native About screen where the application's UI supports these shortcuts. The generated illustration can later be replaced by a genuine captured application image in the central `tests/Images` directory; record the replacement's provenance as `runtime-screenshot` and update the manifest's `images.tile` and `images.hero` URLs accordingly.


### Preview of the desktop application (concept)

![Conceptual desktop application window for vtk-visualization; generated UI mockup, not an application screenshot](/images/manuals/vtk-visualization/concept/window.svg)

*Generated application-window mockup, not a screenshot.* The panels, colors, graphs and displayed indicators illustrate a possible future interface and are **not** actual runtime measurements. Replace this image with a real capture after the native BCC64X application is built and visually accepted. Keep the original concept in `Images/manuals/vtk-visualization/concept/` and place verified captures under `Images/manuals/vtk-visualization/runtime/`.

## Showcase in action: from invisible scalar fields to illuminated worlds

### Two ways to see the same mathematics

A three-dimensional scalar field is invisible until a visualization method interprets it. This laboratory presents two fundamentally different views side by side: **VTK FlyingEdges3D** extracts a visible triangulated isosurface, while **VTK GPUVolumeRayCastMapper** samples a full volume using transfer functions. Neither panel is a prerecorded illustration: both are constructed through installed VTK modules and the native OpenGL2 rendering path.

### What makes the demonstration dramatic

Rotate and zoom the smooth, illuminated isosurface and its translucent wireframe in the left viewport. Inspect the luminous volumetric representation in the right viewport. Increase sampling resolution to expose the geometric and computational costs of a finer voxel grid. Then perform independent headless correctness tests with Sequential, TBB and OpenMP backends; do not interpret the appearance of a GPU scene as a passed numerical test.

### Geometry that can be checked

A sphere with radius \(r\) has reference area and volume:

$$
A_{\mathrm{sphere}}=4\pi r^2,\qquad
V_{\mathrm{sphere}}=\frac43\pi r^3.
$$

The existing numerical verifier checks measured mesh area and volume relative to these analytic expectations, with a documented 3.5% tolerance. Closing the surface is separately checked through boundary-edge and connectivity conditions. The artistically deformed presentation field must not be confused with the exact sphere used for this reference comparison.

### Volume and surface pipelines

```mermaid
flowchart TD
   SRC["Analytic 3D scalar field"] --> SMP["VTK SMP: Sequential / TBB / OpenMP"]
   SMP --> ISO["vtkFlyingEdges3D extraction"]
   ISO --> MESH["Triangles and normals"]
   MESH --> SURFACE["OpenGL2 isosurface and wireframe"]
   SMP --> RAY["vtkGPUVolumeRayCastMapper"]
   RAY --> TRANSFER["Color and opacity transfer functions"]
   TRANSFER --> VOLUME["GPU volume viewport"]
   ISO --> METRIC["vtkMassProperties and connectivity"]
   METRIC --> CHECK["Area, volume and closed-manifold checks"]
```

**Dependency interpretation:** VTK owns the surface and volume rendering algorithms, oneTBB/LLVM OpenMP supply independently selected CPU parallel backends, and OpenGL supplies the platform graphics interface. Screenshot-based evidence requires an actual desktop and GPU context; the numerical CTests do not.

---



**Test purpose:** Interactive analytical isosurfaces and GPU volume rendering with deterministic VTK geometry and TBB/OpenMP stress checks.

A native **VTK 9.7.2 / BCC64X / Win64** interactive 3D visualization with
two live viewports, analytical isosurface geometry, wireframe detail and
GPU volume ray casting. No fake screenshot, static background image,
OpenGL replacement renderer or fallback canvas.

The left view renders an illuminated, deformed 3D isosurface and translucent
wireframe; the right view runs VTK's actual `vtkGPUVolumeRayCastMapper`
using color/opacity transfer functions. Smooth gradient backgrounds and
interactive trackball navigation are provided by VTK RenderingOpenGL2.

The same executable supports headless, deterministic numerical checks:
`vtkSMPTools` fills a regular voxel field, `vtkFlyingEdges3D` extracts a
known sphere, `vtkMassProperties` checks area/volume, connectivity and
feature-edge filters verify manifold closure, and configurable repeated
runs report timings and triangle counts.

`--backend Sequential|TBB|OpenMP` selects native VTK SMP backends;
one backend is used per process. Numerical results are independent of
desktop graphics. GPU screenshot tests require a real Windows graphics
desktop with OpenGL capability; they are opt-in at CMake configure time.
The GPU path is never silently converted into a CPU rasterizer.

See [Build commands](build.md), [License](LICENSE.md) and [SBOM](SBOM.md).

## Applications, execution modes and controls

**`vtk-visualization.exe`** — Interactive dual-viewport VTK scientific isosurface and volume renderer.

The viewer shows side-by-side VTK OpenGL2 isosurface and GPU volume rendering, with native VTK interactor camera controls. Use mouse drag to rotate, wheel to zoom and the VTK interaction gestures to inspect geometry. `--resolution` sets sample density, `--backend` chooses Sequential, TBB or OpenMP. `--verify` performs headless geometric checks, `--stress` repeats computational loads, and `--screenshot` saves a rendered PNG.

## Mesa provider boundary — 28 November 2026

This application's `--backend` flag selects **VTK's CPU/SMP execution backend** (Sequential, TBB, OpenMP), **not** an OpenGL driver or Vulkan backend. VTK 9.7.2 uses its own `RenderingOpenGL2` infrastructure, and this BuildEngine consumer intentionally runs with the system OpenGL driver; its packaging excludes a local Mesa `opengl32.dll`. A correctly functioning D3D12 dropdown cannot be added without separately validating a Mesa-based VTK runtime closure and its imported OpenGL DLL identities. No fake GPU driver choice or DirectX Prism benchmark is displayed in this VTK viewer. The Intel/NVIDIA DirectX Prism results are relevant background but do not establish VTK performance.

**Status:** System OpenGL remains the effective provider, and interactive Mesa D3D12/Zink selection is **not implemented** in VTK. Mesa Zink is not built in the active package and no Vulkan benchmark exists. An opt-in managed Mesa consumer is now implemented and must be natively verified before exposing a GPU driver combobox.

## BuildEngine-managed Mesa acceptance mode

The VTK 9.7.2 package **already links against** `opengl@26.2.1`'s managed BCC64X import library. Previously, the showcase consumer excluded the managed `opengl32.dll` and kept the Windows system ICD, making the interactive VTK renderer different from the rest of the showcase stack. The CMake option `VTK_ENABLE_MANAGED_MESA=ON` now provides a **separate, opt-in** runtime-closure acceptance mode. It stages the exact active Mesa WGL pair plus DirectX-Guids, DXIL validator and Vulkan loader, while the existing system-OpenGL mode remains the unchanged default.

The acceptance path must establish (1) which `opengl32.dll` the VTK executable and its `RenderingOpenGL2` module actually load, (2) Mesa dependency closure in Release and Debug, (3) offscreen screenshots and successful `vtkGPUVolumeRayCastMapper` execution, (4) `GL_VENDOR`, `GL_RENDERER`, GPU adapter and OpenGL version, and (5) benchmark results independent of VTK's TBB/OpenMP CPU workload. No user-facing GPU backend selector is claimed for VTK before that acceptance passes. The new CMake option is **[not verified]** by a native BCC64X test.

### Migration without rebuilding VTK first

The existing VTK package already depends on managed Mesa and resolves `OPENGL_gl_LIBRARY` to its import library. Therefore, stage-only validation is the first gate; a VTK library rebuild is required **only if** the runtime demonstrates an OpenGL ABI, WGL entrypoint, driver-selection or shader compatibility problem. Keep separate build/install directories for Windows system OpenGL and managed Mesa, and never mix the two `opengl32.dll` copies. Use one Mesa backend per process, selected before the VTK render context is created. The managed Vulkan loader does not by itself establish a functioning NVIDIA Vulkan ICD or a successful Zink rendering path.

### Proposed showcase evolution (design, not yet implemented)

1. **Scientific multiview theater:** synchronized cameras linking isosurface, wireframe and volume ray casting; detachable or split 3D panels with identical field data.
2. **Interactive transfer-function studio:** real-time color/opacity curves and iso-value controls, including preset landscapes and animated field perturbations.
3. **Topology and numerical integrity overlay:** surface area, enclosed volume, number of components, manifold boundary edges and analytical error versus the reference sphere.
4. **Hybrid CPU/GPU scheduler:** oneTBB or managed OpenMP computes and caches immutable next-generation voxel fields; the VTK/OpenGL presentation context stays on its owning thread, consuming completed snapshots without blocking input.
5. **Live performance lab:** separate gauges for CPU `FlyingEdges3D`, CPU field generation, GPU volume pass and whole-frame/presentation timing; display rolling means of completed operations rather than instantaneous spikes.
6. **Cross-backend demonstration:** run *the same dataset and quality settings* under the Windows OpenGL baseline, managed Mesa D3D12 and, after acceptance, Zink/Vulkan; capture actual renderer identity and pixel-equivalence evidence before comparing GPU times.

The first highly visible upgrade should combine synchronized cameras, animated topology changes, multi-hued transfer functions and a clear numerical correctness overlay. That would demonstrate the real value of VTK beyond a static mesh display without inventing performance evidence.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.
