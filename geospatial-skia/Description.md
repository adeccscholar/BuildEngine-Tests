# GeoSpatial Density Observatory — Mathematics of Address Landscapes

## Scientific purpose and honest data semantics

GeoSpatial turns **address-coordinate records** into an interactive,
Gaussian-smoothed **spatial density** field, rendered either by Skia
or as a three-dimensional Mesa OpenGL surface. This is a spatial
visualization, **not measured terrain elevation**, topographic survey
data, inferred population, household income or a geographical
probability model.

The independent BuildEngine applications are:

| Executable | Real computation and presentation |
| --- | --- |
| `geospatial_benchmark.exe` | Loads the actual external CSV/CompareTest input, compares serial, oneTBB and OpenMP raster pipelines, and validates point ordering and equality |
| `geospatial_viewer.exe` | Existing Win32/Skia 2D points, density and relief display, with native pan/zoom and genuine Skia raster drawing |
| `geospatial_terrain.exe` | **Revised:** SDL2/Dear ImGui/Mesa OpenGL 3.3 scientific 3D workspace, real Gaussian terrain, interactive shader effects and on-demand input selection |
| `geospatial_async_test.exe` | New headless oneTBB/OpenMP data-pipeline verification using a clearly marked deterministic synthetic test dataset |

The native **2D Skia viewer remains unchanged**. Its file, hierarchy
and keyboard controls are deliberately retained rather than
replacing Skia by a custom OpenGL renderer.

## Actual input and geographic coordinates

The original `GeoData.cpp` reads user-supplied
semicolon-separated CompareTest records through managed
`fast_float::from_chars`. It requires finite latitude
and longitude values within \([-90,90]\) and \([-180,180]\).
A flat file uses the source record's latitude/longitude
columns 8 and 9 (zero-based 7 and 8); a hierarchical
street file uses columns 4 and 5 (zero-based 3 and 4).
Invalid rows are counted as rejected.

Parsing can use oneTBB independent-line parallelism while
retaining the deterministic order of accepted rows.
Hierarchy loading likewise processes files in sorted order,
then merges results in that same order.

For a local planar visualization of longitude \(\lambda\)
and latitude \(\varphi\), the actual source uses an
equirectangular-style horizontal correction centered at
the dataset's middle latitude \(\varphi_0\):

\[
x=\lambda\cos\left(\frac{\pi\varphi_0}{180}\right),
\qquad y=\varphi.
\]

The projected dataset bounds are fitted to the viewport
with a 94% margin. **This is a local display projection**,
not ellipsoidal geodesy: it does not preserve area,
distance and shape globally.

### Address histogram and Gaussian smoothing

The real 3D source discretizes projected points onto a
\(256\times192\) grid. For projected point
\((x_k,y_k)\), the cell-count field is

\[
n_{ij}=\sum_{k=1}^{N}
\mathbf 1_{\{\operatorname{cell}(x_k,y_k)=(i,j)\}}.
\]

No synthetic population weights are assigned to a
genuine address. The smooth density uses a truncated,
normalized, one-dimensional Gaussian kernel

\[
g_\sigma(t)=
\frac{\exp[-t^2/(2\sigma^2)]}
{\sum_{q=-R}^{R}\exp[-q^2/(2\sigma^2)]},
\qquad
R=\lceil 3\sigma\rceil.
\]

The implementation performs **separable convolution**:

\[
\begin{aligned}
n^x_{ij}&=\sum_{u=-R}^{R}g_\sigma(u)n_{i+u,j},\\
D_{ij}&=\sum_{v=-R}^{R}g_\sigma(v)n^x_{i,j+v}.
\end{aligned}
\]

Raster coordinates outside the grid are clamped to the
nearest edge cell. The GUI controls \(\sigma\) between
0.7 and 9.0 *raster cells*. The original
`BuildTerrain` uses the same Gaussian, bounds,
point set, 256 × 192 grid and parallel implementation
irrespective of which GPU is selected.

The corresponding three-dimensional height is

\[
h_{ij}=5\sqrt{\frac{D_{ij}}{\max(D)}},
\quad \max(D)>0,
\]

and zero when the peak is absent. The square root
compresses the dynamic range of highly concentrated
address clusters; the **Visual height** shader control
further multiplies \(h\) for presentation only.
Neither operation represents meters above sea level.

### Normals, illumination and contour extraction

The numerical worker generates vertex normals using
centered differences of actual neighboring height
samples in world coordinates. With horizontal spacing
\(\Delta x=16/(255)\), \(\Delta y=12/(191)\),

\[
\mathbf n=
\frac{(-\partial_x h,-\partial_y h,1)}
{\sqrt{(\partial_x h)^2+(\partial_y h)^2+1}}.
\]

At grid boundaries, neighboring indices are clamped.
The OpenGL vertex shader corrects the normal when
visual elevation is scaled. The fragment shader computes
diffuse illumination

\[
L=a+(1-a)\max(0,\mathbf n\cdot\mathbf l),
\]

where \(a\) is **Ambient light** and the unit vector
\(\mathbf l\) is calculated from editable light azimuth
and elevation. This is an artistic directional light
model, not a measurement of local solar incidence.

**Iso-density contours** are extracted in the actual
GLSL 3.30 fragment shader from the interpolated,
normalized density \(d\in[0,1]\). For the selected
interval \(\Delta\), contour candidates occur near

\[
\operatorname{fract}\left(\frac{d}{\Delta}+\frac12\right)
=\frac12.
\]

`fwidth` and `smoothstep` provide
antialiasing of the visible isolines. The visitor can
edit contour spacing and intensity without rerunning
the CPU Gaussian kernel. A haze term uses
exponentially increasing attenuation with view depth,
and the final colors use exponential tone mapping
and a display gamma-like curve.

Three true GPU color palettes are available:
**Ocean/jade/amber**, **Ocean/aurora** and
**Plasma/topaz**. They color the same measured
input-density field. **Wireframe overlay** switches
the terrain's actual indexed triangles to polygon
line mode; it is not a separate simulated graph.

### Geometry and GPU resolution

The source constructs \(256\times192=49,152\)
vertices and

\[
(256-1)(192-1)\times2=97,410
\]

triangles. Each vertex carries a real height,
density and normal from the CPU. The OpenGL
shader applies orbit and pitch transformations,
perspective projection, Z-buffer visibility,
lighting, contours, palette, fog and tone mapping
to the resulting triangle mesh.

For D3D12 and Zink, the **Hardware render resolution**
setting chooses 100%, 150% or 200% of the
DPI-adjusted window viewport, with a 4096-pixel
cap on each axis. The GL renderer uses a real
`GL_RGBA8` color texture and a
`GL_DEPTH_COMPONENT24` attachment.
The user sees that offscreen texture through the
official ImGui OpenGL3 backend. At 200% scale,
the pixel cost can reach four times that of
100% with the same geometry.

Interactive Softpipe instead uses a bounded
\(320\times180\) preview rendered by the CPU
software rasterizer. This is a smaller *graphics*
workload; it does not decrease the source point
count, grid, Gaussian width or triangle count.
A slow shared GL driver can still serialize
UI and software drawing because this particular
showcase has **one UI-owned GL context**.
No unverified claim of a separate WGL rendering
worker is made for GeoSpatial.

## Luminous GPU density surface (29 November 2026)

The native OpenGL 3.3 terrain shader now transforms positive density
heights upward in screen space. The previous pitch rotation projected
positive world-space Z toward the bottom of the viewport, making
density hills appear as inverted cones. The revised transform keeps
the CPU height field and its normalized density unchanged.

The visualization adds an optional world-space graticule-style grid
(which is **not** a geographic latitude/longitude grid), bright
cyan-to-amber highlights, iso-density contours, and a GPU point
overlay sampled from the existing density mesh. The overlay is
explicitly **not** a rendering of the original address records.
A compact in-viewport legend shows unitless normalized density 0–1.
All effects are toggled from the existing ImGui sidebar and operate
on the completed immutable numerical snapshot. Mesa Gallium D3D12,
Zink, and Softpipe continue to use the same OpenGL application path;
the currently selected Mesa backend determines the actual GPU/CPU
execution path. There is no fabricated basemap, real-world
coordinate ruler, or geographic scale bar.

The startup camera is closer and pitched to show the density hills,
while left-drag orbit, right-drag pan and wheel zoom stay available.
The shader uses indexed triangles from the existing 256 × 192 field,
so neither the Gaussian smoother nor its oneTBB/OpenMP scheduling
is changed.

**[not verified]** Native BCC64X compilation, GLSL compilation on
each Mesa backend, rendering screenshots, and GPU timings require
execution on the Windows development machine. This documentation
does not claim the concept illustration was reproduced pixel-for-pixel.

## Extended density observatory rendering

The second iteration adds a dedicated source-point VBO/VAO. Up to
12,000 deterministic samples are selected from the actual parsed
input, projected using the same local projected bounds as the density
histogram, and positioned slightly above the corresponding surface
vertex. They are **source-coordinate samples**, unlike the earlier
mesh-vertex overlay, but the overlay is a visual sampling rather than
an exact one-point-per-record plot when the source exceeds 12,000
records.

The OpenGL stage now draws a separate perspective floor grid below
the positive height field, with independent configurable visibility.
Grid lines use local visualization units and must not be labeled as
geographic degrees or physical kilometers.

An optional GPU fragment postprocessing stage adds highlight halo
and vignette from the actually rendered offscreen texture. Its
additional draw is included in the GL pass timer when enabled.
It starts disabled for the Softpipe software-rendering backend and
may be switched on from the sidebar. The mean/minimum normalized
density values displayed in the sidebar are computed from the
immutable density mesh; the sample count is taken from the actual
input-coordinate buffer.

**[not verified]** The updated project requires native BCC64X
compilation, GLSL 3.30 shader checks and screenshots on the
development workstation before visual acceptance. The earlier
concept render remains a design target, not evidence of achieved
pixel-level equivalence.

## Interactive experience and scene controls

The 3D application now has a narrow top toolbar
with a permanent three-line **hamburger button**.
Clicking it hides/shows a separate scrollable
settings panel on the right. With controls
hidden, the genuine 3D viewport expands across
the remaining application width. This does not
discard input data, completed density, camera,
graphics effects or selected Mesa backend.

| Interaction | Actual effect |
| --- | --- |
| Left drag inside scene | Orbit terrain yaw and pitch |
| Right drag inside scene | Pan terrain view |
| Wheel over scene | Zoom toward/away from density mountains |
| Hamburger icon | Hide/show complete sidebar |
| File / Hierarchy buttons | Open a real Windows file/folder chooser and trigger async reprocessing |
| Synthetic test button | Return to the unmistakably labeled deterministic demo data |
| Gaussian sigma | Rebuild the actual CPU density and its 3D normals |
| Parallel method | Select serial, oneTBB or LLVM OpenMP smoothing |
| Light, palette, contours, visual height | Shader-only changes; original scientific coordinates stay unchanged |
| F1 / F11 | About / fullscreen from the shared OpenGLShowcase wrapper |

The scene owns exactly **one ImGui interactive
viewport surface**; the OpenGL texture is drawn
onto its rectangle without a second overlapping
image widget. Camera interaction therefore
does not originate from menu buttons or numeric
sliders.

### Starting without a file

When no input file is specified, the
viewer generates a deterministic 48,000-point,
five-cluster **synthetic test dataset**. The
label explicitly reads **SYNTHETIC EXAMPLE /
NOT REAL GEOGRAPHIC ADDRESSES**. These
coordinates are intentionally artificial and
must never be interpreted as a real city's
address distribution. The application never
automatically downloads or invents real address
data. Loading a user-selected file or hierarchy
replaces the synthetic input.

The data worker coalesces settings changes
through oneTBB and publishes only a complete,
immutable terrain snapshot; SDL/ImGui and GL
remain on the UI thread. Older requested
revisions are not presented after a newer
request has been submitted.

## Libraries and precise ownership

| Managed package | Responsibility |
| --- | --- |
| Skia | Genuine 2D Skia raster and presentation in `geospatial_viewer.exe`, not the 3D terrain shader |
| fast_float | Numeric decoding of actual latitude and longitude source records |
| oneTBB 2023.2.0 | Parallel parsing, bounds, Gaussian convolution and bounded asynchronous worker scheduling |
| LLVM OpenMP 20.1.7 | Independent row-parallel Gaussian density convolution |
| SDL2 2.32.10 | Window/input and OpenGL/WGL context lifecycle for 3D terrain |
| Dear ImGui 1.93.0 | Native controls, menu, panels and official SDL2/OpenGL3 presentation |
| GLEW 2.3.1 | GL3.3 extension API and shader/VAO/FBO functions |
| Mesa OpenGL 26.2.1 | Managed Softpipe, Gallium D3D12 and Zink/WGL rendering |
| Vulkan Loader 1.4.368 | Loader in the Zink runtime closure |
| DirectX-Headers 1.619.1 | Mesa Gallium D3D12 integration dependency |
| DXIL Validator 1.9.2609 | One managed DXIL validator runtime in the Mesa closure |
| zlib, bzip2, brotli, libjpeg-turbo, libpng, HarfBuzz, FreeType | Transitive managed dependencies required by the separate Skia distribution |

The BuildEngine's CMake consumer uses dynamic
library packaging, BCC64X/Clang 20 and
the existing Ninja toolchain. There is no
system OpenGL fallback or second graphics
implementation in the new 3D viewer.

The GPU accelerates rendering, lighting,
contours and triangles. It does **not**
compute the Gaussian histogram convolution:
serial, TBB and OpenMP are all CPU paths.
The rolling GPU timer is a mean of up to
64 completed GL passes, excluding the CPU
Gaussian kernel, DLL load, SDL swap and
end-to-end latency. Comparisons must use
identical geometry, renderer, resolution
and effects, especially because Softpipe
uses a much smaller preview.

## Verification and evidence

`geospatial_async_test` starts
without external data or an OpenGL
context, requests the fixed synthetic
dataset, and compares actual serial
and OpenMP generated 3D heights and
normalized density to within \(10^{-5}\).
It also checks 48,000 input points,
256 × 192 vertices, finite/unit-length
normals and snapshot revision IDs.
The existing `geospatial_benchmark`
continues to compare real user-input
data, serial/parallel load and raster
results. Neither is a replacement for
an actual native GPU image.

**[not verified]** The new 3D UI,
Shaders, async test and native BCC64X
compile have not been run on the
operator's Windows workstation.
Code-level definitions are checked,
not falsely reported as runtime PASS.

Related references: [build.md](build.md),
[README.md](README.md), [SBOM.md](SBOM.md)
and [showcase.json](showcase.json).
