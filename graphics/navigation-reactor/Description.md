# Navigation Reactor — 3D Detour Expedition

## Showcase key visual and runtime replacement

![Original generated concept illustration: Recast and Detour terrain classification and route corridor](/images/showcase/graphics-navigation-reactor/tile.svg)

*Generated concept illustration, not an actual runtime screenshot.* The image depicts the data flow and scientific purpose of this project. Its geometry and display panels are explanatory, not evidence that the application produced those pixels.

**Runtime evidence:** Press **F11** to toggle fullscreen/windowed mode and **F1** for the native About screen where the application's UI supports these shortcuts. The generated illustration can later be replaced by a genuine captured application image in the central `tests/Images` directory; record the replacement's provenance as `runtime-screenshot` and update the manifest's `images.tile` and `images.hero` URLs accordingly.


## Scientific showcase: experience and mechanisms

### What the visitor experiences

Recast builds a real walkable navigation mesh from the very same 3D terrain rendered in the viewer. Detour finds a corridor and path rather than accepting a separately drawn route.

### Demonstration sequence

Rotate source terrain, toggle walkability, polygon and corridor overlays, vary slope and central obstacle. A path must only appear when native Detour finds one.

### Mathematical background

$$\theta=\arccos\!\left(\frac{\mathbf n\cdot (0,1,0)}{\|\mathbf n\|}\right),\qquad \theta\le\theta_{\max}\ \Longrightarrow\ \text{candidate walkable triangle}.$$

The equation describes the relevant mathematical mechanism, rather than independently proving any performance, physical fidelity or runtime success.

### Native pipeline and managed dependencies

```mermaid
flowchart LR
   A0["Source xyz triangles"] --> A1["Recast voxel and slope classification"]
   A1["Recast voxel and slope classification"] --> A2["Polygon navigation mesh"]
   A2["Polygon navigation mesh"] --> A3["Detour corridor and straight path"]
   A3["Detour corridor and straight path"] --> A4["OpenGL 3D and ImGui"]
```

The diagram describes data responsibilities. BuildEngine-managed libraries remain versioned package dependencies; a successful visual display cannot replace the declared headless correctness checks.

---


## Actual 3D terrain, not a coloured flat raster

The primary view renders **the very same 81 x 51 source terrain vertex grid and 8,000 triangles** that the native Recast pipeline classifies and rasterizes. Perspective projection, altitude-aware colouring, triangle lighting and optional wireframes make the landscape spatially legible. Terrain heights are not reconstructed from or approximated by the navigation result: the visualization and Recast both consume exactly the same world-coordinate xyz arrays.

Rotate the camera by dragging the main viewport with either mouse button, zoom with the mouse wheel, or use the explicit azimuth, elevation and camera-distance sliders. Disable **3D terrain** to inspect the previous 2D voxel/walkability raster. Toggle **Mesh wireframe** to inspect the actual terrain triangulation.

## Navigation and route

Recast performs walkability classification, rasterization, compact heightfield construction, erosion, region segmentation, contour extraction, polygon/detail mesh construction and serialization into a native Detour navmesh. Detour `findNearestPoly`, `findPath`, and `findStraightPath` produce the waypoints used by the visualizer. The route, start/goal beacons and animated agent are projected through the **same 3D camera** as the source mesh, including the returned Y elevations. A route is never drawn when Detour cannot establish a complete path.

Sliders for agent slope and terrain relief rebuild the Recast/Detour navigation, while the **Central obstacle** checkbox removes triangle areas from navigation and visualizes the exclusion zone. **Animate agent** controls the route traversal indicator. The overlay is a visualization of returned Detour coordinates, not a separately calculated shortest path.

## Immersive graphics workspace and collapsible controls

Navigation Reactor now opens with the full-height 3D visualization below a
compact top toolbar. A **three-line hamburger button in the top-right
corner** shows or hides the separate **Navigation settings** sidebar.
When the sidebar is hidden, the actual graphics viewport expands to fill
the available application width, excluding only a small outer margin.
The settings and the current scene are preserved when the panel is
hidden and restored. Press **F11** to combine this expanded view with the
existing SDL fullscreen mode; **F1** continues to open the standard
About dialog.

The graphics viewport is represented by exactly **one ImGui
InvisibleButton** for hit-testing. The genuine OpenGL framebuffer image is
drawn *on that rectangle* using `ImDrawList::AddImage`,
rather than introducing a second overlapping image widget.
This design keeps the interface controls, the toolbar and the viewport
in distinct hit-test regions.

| Pointer operation | Scope | Result |
| --- | --- | --- |
| Left-button drag | Only while pressed **and hovered inside the 3D viewport** | Changes orbit azimuth and elevation |
| Right-button drag | Only while pressed **and hovered inside the 3D viewport** | Changes the same orbit controls |
| Mouse wheel | Only when the 3D viewport is hovered | Adjusts camera distance |
| Click the top-right three-line icon | Toolbar only | Toggles the separate settings panel |
| Click or scroll a settings control | Settings panel only | Changes its selected setting; does not rotate or zoom the scene |
| F1 / F11 | Application-level shortcuts | Opens About / toggles fullscreen |

The camera remains defined by `TerrainCamera` and is shared by
the renderers. Its values do not reset when the settings sidebar is
hidden. The 2D Recast walkability view still uses the same enlarged
viewport and does not interpret mouse dragging as a 3D camera action.

### Real hardware rendering resolution

The **Hardware scale** combobox is available for the GPU-capable
D3D12 and Zink paths. It controls the *actual offscreen color/depth
framebuffer dimensions*, not merely the CSS-like size or ImGui
scaling of an already rendered image.

Let \(V_x,V_y\) be the viewport extent in ImGui coordinates,
\(D_x,D_y\) the corresponding positive framebuffer scale factors,
and \(s\in\{1,1.5,2\}\) the user-selected scale. The requested
render target dimensions are

\[
W=\operatorname{clamp}\!
  \left(\left\lceil V_x\max(1,D_x)s\right\rceil,1,4096\right),
\quad
H=\operatorname{clamp}\!
  \left(\left\lceil V_y\max(1,D_y)s\right\rceil,1,4096\right).
\]

The source caps each dimension at **4096 pixels** in
`TerrainGL::EnsureFramebuffer`. Its `GL_RGBA8`
color texture and `GL_DEPTH_COMPONENT24` depth
renderbuffer are recreated only when the requested resolution
changes. ImGui then scales the completed texture into the scene
rectangle. Choosing 200% instead of 100% can generate about
**four times as many render-target pixels** in the absence of
the per-axis cap. It is therefore a deliberate quality/performance
tradeoff, not a free GPU acceleration.

The resolution selector is deliberately not offered for Softpipe:
its oneTBB shared-context CPU-rendering preview remains capped at
**320 × 180 pixels**. The Recast input triangulation, Detour
polygon/detail meshes and calculated path retain their full
native geometrical precision across every rendering scale.

The GPU pass indicator reports the mean of up to 64 completed
OpenGL timestamp-query durations, not full frame latency.
A higher selected output resolution changes the GPU shader and
depth-test workload. The actual `GL_RENDERER` identity is
displayed in the sidebar so the user can verify whether the
requested D3D12/Intel, D3D12/NVIDIA or Zink driver was actually
selected. The same hardware and output resolution must be used
for fair comparisons.

### Libraries, exact responsibility and modular runtime

The showcase deliberately consumes BuildEngine-managed package
artifacts, not system-discovered substitute headers or libraries:

| Installed library | Version | Responsibility in Navigation Reactor |
| --- | --- | --- |
| Recast Navigation | 1.6.0 | `Recast` classifies walkable triangles, rasterizes heightfields and constructs polygons; `Detour` computes the native corridor and surface-following route |
| oneTBB | 2023.2.0 | Schedules the independent Recast/Detour CPU worker and interactive Softpipe GL-worker tasks |
| Mesa OpenGL | 26.2.1 | Supplies the managed OpenGL/WGL runtime with selectable Softpipe, D3D12 or Zink translation |
| GLEW | 2.3.1 | Loads OpenGL extension entry points for framebuffer, shader, timer and buffer operations |
| SDL2 | 2.32.10 | Creates the native window and WGL contexts; delivers window and input events |
| Dear ImGui | 1.93.0 | Produces the toolbar, hamburger button, optional settings sidebar and GPU-image draw list using the official SDL2/OpenGL3 backends |
| Vulkan Loader | 1.4.368 | Managed runtime dependency for Zink/Vulkan device discovery |
| DirectX-Headers | 1.619.1 | Managed graphics interoperability and D3D12 header dependency |
| DXIL Validator | 1.9.2609 | Shared DXIL validation runtime for the Mesa D3D12 dependency closure |

The program is built as native **C++23** with Embarcadero
**BCC64X/Clang 20.1.7** and uses managed, dynamically linked
libraries. A real Direct3D 12 or Vulkan renderer does *not* turn
Recast or Detour into a GPU-compute task. Native pathfinding
continues on the CPU; the graphics backend accelerates triangle
transformation, rasterization, shading and depth-buffer work.

The actual navigation stages remain
`rcMarkWalkableTriangles`,
`rcRasterizeTriangles`,
`rcBuildCompactHeightfield`,
`rcErodeWalkableArea`,
`rcBuildRegionsMonotone`,
`rcBuildContours`,
`rcBuildPolyMesh`, and
`rcBuildPolyMeshDetail`. Detour's nearest-polygon,
corridor and straight-path functions use the generated native
navigation mesh. The floating-point terrain model and
slope/obstacle equations below describe **those same vertex
coordinates**, not a decorative substitute.

**[not verified]** Native BCC64X compilation and interactive
acceptance of the hamburger menu, viewport-only mouse behavior,
hardware 150/200% render targets, the Softpipe context handoff
and per-backend response times remain pending. The existing
`--verify` and `--verify-gl` modes are unchanged by
this layout enhancement.

## Revised architecture: responsive Recast, Detour and Mesa presentation

The original interactive implementation called `BuildField` and
`BuildNavigationRoute` directly from the SDL/ImGui event loop every
time the visitor changed walkable slope, terrain relief or the central
obstacle. Each rebuild performs native Recast voxelization,
walkable-region analysis, polygon/detail-mesh generation and Detour
routing. This was genuine navigation computation, but synchronous
execution could freeze camera interaction, sliders and window redraw.

The current revision splits these duties into three stages:

| Stage | Owner | Work performed |
| --- | --- | --- |
| Native navigation calculation | Managed oneTBB task group | Recast heightfield, walkability, compact mesh, Detour corridor and sampled surface path |
| OpenGL 3D drawing (Softpipe) | Separate shared SDL/WGL context scheduled by oneTBB | Owns the GL terrain resources, depth-tested triangles and genuine Detour geometry |
| SDL2 / Dear ImGui | UI event thread | Handles backend selection, F1/F11, camera input and presentation of the last completed native OpenGL texture |

Rebuild requests have monotonically increasing revision IDs. Rapid
control changes replace any pending request that has not yet started.
The calculator publishes a complete immutable `RecastField`
snapshot, and the UI updates the displayed geometry only after the
result is available. While a later revision is calculated, the last
valid route and terrain remain visible. No second pathfinding
algorithm or graphic substitute is introduced.

In the **interactive Softpipe 3D mode**, a second WGL context shares
OpenGL textures with ImGui. Two independent `TerrainGL`
instances alternate framebuffer targets: the worker never modifies
the texture currently being displayed. The presented software image
is limited to **320 × 180 pixels**, preserving aspect ratio. This
reduces the fragment workload but **does not** change the source
terrain geometry (81 × 51 vertices, 8,000 triangles), native
Recast/Detour computation or the returned path.

The **2D walkability raster** remains an SDL/ImGui presentation
derived from the real native Recast heightfield. The separate
D3D12 and Zink GL render paths remain unchanged. The normal
`--verify` and `--verify-gl` procedures continue to
test actual native Recast/Detour and GPU functionality, respectively.

### Exact terrain model and adjustable inputs

The world-coordinate source grid uses \(81\times51\) vertices,
cell spacing \(h=0.2\), and the domain \(x\in[0,16]\),
\(z\in[0,10]\). With \(\lambda\) denoting the slider
**Terrain relief**, the actual code generates the height

\[
\begin{aligned}
r(x,z)&=\sqrt{(x-8)^2+(z-5)^2},\\
y(x,z)&=\lambda\left(
1.7\sin(1.35r)e^{-0.17r}
+0.38\cos(2.2x)\sin(1.9z)\right).
\end{aligned}
\]

Each rectangular cell produces two source triangles. The
**Agent maximum slope** slider supplies the angle threshold to
`rcMarkWalkableTriangles`. Recast then performs the
full navigation-mesh construction. If **Central obstacle**
is enabled, input triangles whose centroid falls inside
\(\sqrt{(x-8)^2+(z-5)^2}<1.8\) are marked as non-walkable.
This obstacle exclusion is a navigation filter, not a geometric
hole cut out of the displayed 3D terrain.

Detour's nearest-polygon, corridor and straight-path queries
find the genuine route. Its funnel corners are additionally
sampled at a maximum horizontal interval of approximately
\(0.1\) model units; each sample is snapped to the surface
**within the actual polygon corridor**. The animated gold
route follows these measured mesh heights, rather than straight
3D chords that could cross a hill or obstacle.

### Why GPU acceleration matters, and what remains CPU work

The terrain's real navigation data structures, Recast
rasterization, polygon generation, Detour routing and
path-height sampling **remain CPU operations**. oneTBB prevents
those native operations from blocking the SDL UI but does
not make them GPU computations.

The OpenGL stage performs 3D transformation, lighting,
triangle rasterization, depth testing and compositing of the
Recast/Detour overlays. A hardware-backed D3D12 or Zink
renderer can accelerate these pixel and geometry tasks.
Softpipe computes the same visual workload in software on
the CPU; the reduced interactive preview and separate
worker protect the UI from unnecessary synchronous
software drawing. No measured GPU-vs-CPU speedup is
claimed for this showcase without a controlled equal-
resolution benchmark.

A future GPU-compute route would require a separate
Recast-equivalent algorithm or compute-shader implementation,
identical geometry inputs, numerical/corridor validation and
explicit timing of data transfer, compute and synchronization.
That is a possible extension, **not** a function currently
implemented in Navigation Reactor.

### Visual and runtime acceptance

The corrected UI should show a preparation status first,
then a genuine native scene with terrain, walkable regions
and Detour route. The route must change only after native
Recast/Detour finishes the requested rebuild. Softpipe's
first completed 3D frame must appear in the shared view
without blocking the navigation controls, and the
window title must display the rolling mean of at most
64 completed OpenGL timer-query results.

**[not verified]** The new oneTBB CPU worker and shared-context
Softpipe renderer have not yet passed a native BCC64X desktop
build or visual acceptance. WGL sharing, GPU resource lifetime
and responsiveness must be checked on a real Windows session.

## Capability boundaries

This is perspective 3D rendering through the existing native ImGui/SDL2 geometry path, without a new renderer library or graphics API dependency. It demonstrates geometry and pathfinding, **not** physically-based lighting, shadows, collision simulation, dynamic obstacles, multiple agents, DetourCrowd, DetourTileCache or user-selectable route endpoints. The reference 2D layer remains a separate voxel diagnostic.

## Verification

`navigation-reactor.exe --verify` checks the original Recast slope response, triangle count and rasterization, plus a complete Detour path on a deterministic terrain. It does not inspect pixels or mouse behaviour. Windows BCC64X compilation, screenshot/visual acceptance and real runtime execution are **[not verified]** until performed on the host.

## Dependency decisions

The installed Recast Navigation 1.6.0 package builds separate DLLs, with upstream demo, examples and tests disabled. The showcase links managed Recast/Detour, Mesa OpenGL 26.2.1, GLEW 2.3.1, Dear ImGui 1.93.0 with its **official SDL2/OpenGL3 backend DLL**, and SDL2 2.32.10. The core ImGui library remains independent of the backend and the backend sources are compiled by the ImGui producer, not bundled with or reimplemented by this showcase. No additional rendering framework, physics engine or SDK DLL sweep is added.

## Official backend integration and GPU acceptance

The custom ImGui draw-command adapter has been removed. `OpenGLShowcase.h` is only SDL2/WGL context lifecycle and calls `ImGui_ImplSDL2_InitForOpenGL`, `ImGui_ImplOpenGL3_Init`, `ImGui_ImplSDL2_ProcessEvent`, both official `NewFrame` functions and `ImGui_ImplOpenGL3_RenderDrawData`. These symbols are exported by the extended, managed ImGui backend DLL. `TerrainGL.h` retains the showcase-specific GPU scene renderer for the genuine Recast vertex mesh and native Detour path: custom scene shaders are appropriate here, unlike replacing Dear ImGui's upstream renderer.

The GPU renderer uses a dedicated FBO with depth attachment, GPU vertex buffers and GLSL 330 core shaders. On startup it requests an OpenGL 3.3 core profile, initializes the existing managed GLEW and displays the actual context version. Mesa 26.2.1 is installed in its configured Windows Gallium softpipe profile, so hardware acceleration and frame rate are not asserted. The optional higher OpenGL profiles are not disabled by the code; the 3.3 requirement is the chosen minimum API.

`NavigationReactorMesaOpenGL` invokes `--verify-gl`, requiring a real SDL2/OpenGL context and successful terrain renderer execution, whereas the original CTest covers Recast/Detour without opening a window. Neither is considered PASS until the Windows host reports it. All producer and showcase reports remain **[not verified]** until executed.

## Detour route surface reconstruction (20 November 2026)

Detour `findStraightPath` returns a small set of funnel corners that form an efficient navigation corridor; these are not a dense terrain-following polyline. Drawing them as long, straight 3D segments can create visually floating chords through mountainous relief. The Navigation Reactor now samples each Detour segment at half the Recast heightfield cell size and uses `dtNavMeshQuery::findNearestPoly` on every sample to retrieve a navigable surface coordinate and elevation. Points that cannot be mapped within the horizontal clearance threshold cause an **incomplete route**, never a fabricated visual path. The same surface samples drive the GPU path and animated agent, as well as the raster view.

The headless `--verify` mode now checks for dense route samples and bounded horizontal sample distances, instead of treating any two-point route as an adequate demonstration. Full corridor-topology validation and a richer visible navigation-mesh overlay remain further acceptance steps; neither is claimed by this change. **[not verified]** until native BCC64X execution.

## Native Detour mesh and corridor overlay (20 November 2026)

The showcase now exports triangles from the **actual Detour detail mesh** (`dtMeshTile::detailMeshes`, `detailTris`, `verts`, and `detailVerts`) instead of deriving a visualization from unrelated heightfield geometry. The polygon references returned by `dtNavMeshQuery::findPath` determine corridor membership; each tile's polygon references are matched against that exact result. The Mesa OpenGL GPU overlay can independently display all navigable triangles in translucent teal and the route corridor in translucent orange. The native shaded terrain remains visible underneath both overlays.

Surface samples are no longer projected to arbitrary nearby polygons: every sample is evaluated against the **returned path-corridor polygon references only**, using `dtNavMeshQuery::closestPointOnPoly`. If a point cannot be placed within the horizontal clearance, the route is incomplete. Route and moving agent use that same validated sequence. This establishes geometric corridor membership; more advanced agent-radius clearance and dynamic-obstacle avoidance are not claimed.

The UI includes independent `NavMesh polygons` and `Detour corridor` checkboxes. Both `--verify` and `--verify-gl` include native detail triangle/corridor consistency evidence. GPU test requires a real SDL2/Mesa display context. **[not verified]** until native Windows BCC64X execution.

### Preview of the desktop application (concept)

![Conceptual desktop application window for graphics/navigation-reactor; generated UI mockup, not an application screenshot](/images/manuals/graphics-navigation-reactor/concept/window.svg)

*Generated application-window mockup, not a screenshot.* The panels, colors, graphs and displayed indicators illustrate a possible future interface and are **not** actual runtime measurements. Replace this image with a real capture after the native BCC64X application is built and visually accepted. Keep the original concept in `Images/manuals/graphics-navigation-reactor/concept/` and place verified captures under `Images/manuals/graphics-navigation-reactor/runtime/`.


## Managed GPU backend controls (28 November 2026)

The OpenGL application now includes official Dear ImGui combobox and a nonblocking OpenGL timer around the Recast terrain draw. The selectable managed Gallium paths are **Softpipe (CPU reference)** and **D3D12** with automatic, Intel or NVIDIA device preference. The active renderer must still be confirmed using the actual GL renderer string; a requested GPU name by itself is not evidence. Changing a backend starts a new process because existing SDL/WGL contexts cannot safely change Gallium drivers in place. The native window caption displays the most recently *completed GPU draw-pass duration* in milliseconds, or an explicit pending indication before the first sample. This is neither CPU simulation time nor full frame presentation time.

The updated Mesa 26.2.1 build contract now requests `softpipe,d3d12,zink` and includes the version-pinned Vulkan Loader 1.4.368. Zink can be requested as an **experimental** backend, but its BCC64X native build, working Vulkan ICD, rendered output and performance are **[not verified]**. Explicit DXGI device selection works only with D3D12; Zink currently supports automatic Vulkan device selection. The measured DirectX Prism comparison (Intel UHD: 5.062 ms median / 5.524 ms P95, 105 samples; NVIDIA RTX 4000 Ada: 0.157 ms median / 0.162 ms P95, 210 samples) belongs solely to the DirectX Prism shader workload. It must not be attributed to this application.

The updated selector, timing instrumentation and managed DXIL/DirectX-Guids staging remain **[not verified] on native BCC64X** for this showcase until a Windows build and interactive check complete. This does not change the already recorded DirectX Prism benchmark PASS.


### Latest GPU caption and backend contracts

The live caption is a **rolling arithmetic mean of the last 64 completed GPU draw operations**, resetting with the new process after a backend change. This is not the historical median/P95 benchmark nor complete CPU-plus-GPU frame time. The Mesa Zink source contract now includes the managed Vulkan Loader, but successful Vulkan execution and a native benchmark are **[not verified]**. Full separation of UI event processing from a Softpipe OpenGL render context requires separate shared WGL contexts with nonblocking completed-frame synchronization; oneTBB owns any asynchronous scheduling, not `std::thread` or `std::async`.
