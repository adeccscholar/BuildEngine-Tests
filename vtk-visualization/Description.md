# VTK Scientific Theater | Architecture

## The showcase, not a static illustration

Four synthetically generated 3D scalar-field scenes use real
`vtkImageData` volumes. Every voxel is deterministically evaluated from
mathematical equations. A native three-panel VTK window demonstrates
distinct scientific-visualization methods on the same field:

| Pipeline | Native VTK implementation | Scientific capability |
| --- | --- | --- |
| Implicit surface | `vtkFlyingEdges3D` + `vtkPolyDataNormals` | Real triangle extraction, geometry normals and wireframe |
| Direct volumetrics | `vtkGPUVolumeRayCastMapper` + transfer functions | Actual OpenGL2/GPU volume sampling |
| Vector flow | `vtkStreamTracer` with fourth-order Runge-Kutta + `vtkTubeFilter` | Numerical integration of a true velocity field |
| Interactive slice | `vtkCutter` + `vtkPlane` | A movable 2D cross-section of 3D data |
| Spatial context | `vtkCubeAxesActor`, `vtkOrientationMarkerWidget` | Coordinate axes and orientation control |

**Not a synthetic benchmark:** all colored geometry and volume pixels are
outputs of installed VTK processing pipelines. Only the source mathematical
fields are synthetic.

## Mathematical foundations: what is actually being visualized

### Coordinates, phase and discretization

**All four datasets are synthetic, dimensionless analytical scalar fields.**
They are not measured medical images, material scans, simulated plasma,
magnetic fields, earthquake predictions, or solutions of governing physical
equations. The real computations being demonstrated are the VTK
visualization and geometry algorithms applied to these invented fields.

For `(x,y,z)` in the cube `[-1.5,1.5]^3`, define

$$
r=\sqrt{x^2+y^2},\qquad R=\sqrt{x^2+y^2+z^2},\qquad
\theta=\operatorname{atan2}(y,x),\qquad \tau=\text{animation phase}.
$$

Every field is mapped to the same range by

$$
C(u)=\min(1,\max(0,u)),\qquad
f_s(x,y,z;\tau)=C(F_s(x,y,z;\tau)).
$$

This clamping is implemented in `vtkstudio::Evaluate` and can discard
information about amplitudes beyond the range. The phase `\tau` is a
display parameter, **not calibrated physical time**. The GUI increments
it by `0.24` per scheduled update (nominally at least `0.65` seconds
apart), rather than integrating a time-dependent physical system.

The image data is sampled by `vtkstudio::MakeField` onto a Cartesian grid:

$$
\Delta=\frac{3}{N-1},\quad
\mathbf{x}_{ijk}=
(-1.5+i\Delta,-1.5+j\Delta,-1.5+k\Delta),\quad
0\leq i,j,k<N,
\quad s_{ijk}=f_s(\mathbf{x}_{ijk};\tau).
$$

The default is `N=129`, yielding `2,146,689` points and
`\Delta=0.0234375` dimensionless units. The application accepts
`33 <= N <= 321`. Scalar and vector attributes use single-precision
floats. Surface geometry is reconstructed from discrete samples:
its detail, connectivity, and numerical accuracy depend on grid spacing,
threshold, interpolation, and finite floating-point precision.

### 1. Plasma Reactor: a warped toroidal Gaussian

Define an angle-dependent ring radius, an axial displacement, and
distance to the warped ring:

$$
a=0.78+0.095\sin(7\theta+\tau),\quad
h=z-0.19\sin(3\theta-0.7\tau),\quad
d^2=(r-a)^2+h^2.
$$

The exact implemented scalar intensity is

$$
\boxed{
f_{\mathrm{reactor}}=
C\left(
0.83e^{-19d^2}
+0.46e^{-8R^2}
+0.07e^{-1.8R^2}\sin(11\theta+5z+\tau)
\right).
}
$$

The first Gaussian creates the bright distorted torus; the second
creates a central peak; the sinusoidal term adds visual modulation.
The terms can overlap and are clamped. **This is not a fusion-reactor
model:** it solves no energy balance, electromagnetic equations,
material transport, or magnetohydrodynamic system.

### 2. Magnetic Storm: paired helically displaced intensities

Introduce the angular twist and variable channel radius:

$$
\omega(z,\tau)=5z+\tau,\qquad
a(z,\tau)=0.53+0.13\cos(2.5z-0.5\tau),
$$

$$
d_\pm^2=
\left(x\mp a\cos\omega\right)^2+
\left(y\mp a\sin\omega\right)^2.
$$

The exact scalar field is

$$
\boxed{
f_{\mathrm{storm}}=
C\left(
0.94e^{-26d_+^2}
+0.92e^{-26d_-^2}
+0.22e^{-8r^2}
+0.08\sin(8z+2\theta)
\right).
}
$$

These are two intertwined high-intensity channels with a central
contribution and an oscillation. The word *magnetic* is artistic:
this is not a magnetic flux-density vector `\mathbf B` and no
Maxwell, plasma, or force model is solved. The streamlines in the
third panel **do not come from this scalar field**.

### 3. Quantum Gyroid: modulated triply periodic geometry

The gyroid-inspired analytical expression is

$$
\begin{aligned}
g(x,y,z;\tau)={}&
\sin(5.6x+\tau)\cos(5.6y)\\
&+\sin(5.6y)\cos(5.6z+\tau)\\
&+\sin(5.6z)\cos(5.6x).
\end{aligned}
$$

The radial envelope and displayed intensity are

$$
E(R)=0.5+0.5e^{-0.38R^2},\qquad
\boxed{f_{\mathrm{gyroid}}=
C\left(0.5+0.29E(R)\,g(x,y,z;\tau)\right).}
$$

The unmodified gyroid is a classical triply periodic implicit
geometric construction. This **modified**, radially enveloped,
phase-shifted and clipped field is *not* an exact triply periodic
minimal surface, and it has no quantum-mechanical content. It
demonstrates convoluted implicit geometry relevant to visualization
of porous structures, not measured porosity or material strength.

### 4. Seismic Rift: fault-shifted analytical strata

Construct a smooth fault displacement, a folded layer coordinate,
and a localized ridge envelope:

$$
\begin{aligned}
q &= x+0.08\sin\tau,\\
u &= 0.26\tanh(15q),\\
b &= 0.18\sin(3.4x+\tau)\cos(3.8y),\\
\ell &= z-u-b,\\
w &= e^{-22q^2}e^{-0.33y^2}.
\end{aligned}
$$

The intensity is

$$
\boxed{
f_{\mathrm{rift}}=
C\left(
0.49+0.35\sin(8.5\ell)
+0.15w\cos(6y+\tau)
\right).
}
$$

The sinusoid produces repeated layers, the hyperbolic tangent
produces a steep but smooth displacement across a fault-like
surface, and the envelope accentuates a ridge. This does **not**
solve seismic-wave propagation, solid mechanics, or geological
stratigraphy from observations. The axes have synthetic coordinates,
not geographical distance or depth units.

## How VTK turns the data into the three views

### View 01: FlyingEdges3D isosurfaces

For a scene `s` and fixed phase `\tau`, the mathematical
isovalue surface is

$$
S_c(\tau)=\{\mathbf x:f_s(\mathbf x;\tau)=c\}.
$$

`vtkFlyingEdges3D` extracts actual polygonal isosurfaces from
`vtkImageData`. `vtkPolyDataNormals` computes shading normals
for the primary cyan surface. The initial value is `c=0.52`;
`[` and `]` adjust it in steps of `0.025`, restricted to
`[0.36,0.68]`. A separate magenta wireframe is extracted at

$$
c_{\mathrm{wire}}=\min(0.94,c+0.16).
$$

The HUD's `FlyingEdges triangles` count **adds the polygon counts
of both surfaces**. These represent equal-value contours, not
physically validated boundaries. The term *topology* in the panel
title describes visually inspectable structures; the four
artistic scenes do not calculate homology, genus or Betti numbers.

### View 02: GPU volume ray casting and transfer functions

`vtkGPUVolumeRayCastMapper` samples the same scalar volume using
VTK's OpenGL2 rendering backend. The color transfer function
maps scalar values from dark blue (near `0`), via cyan (near `0.4`)
and magenta (near `0.6`), to amber (near `0.82`) and warm white
(near `1`). The coded opacity control points are

$$
(s,\alpha)=
(0,0),(0.18,0),(0.38,0.045),
(0.60,0.18),(0.85,0.42),(1,0.75).
$$

An idealized front-to-back compositing model is

$$
\mathbf C_{\mathrm{pixel}}\approx
\sum_{i=1}^{m}\mathbf c(s_i)\alpha_i
\prod_{j=1}^{i-1}(1-\alpha_j).
$$

Here `\mathbf c` is the scalar-to-color mapping, and
`\alpha_i` an effective sampling opacity. **This is an
explanatory approximation, not a transcription of VTK's
GPU shader.** Actual interpolation, sample distance, opacity
correction and lighting change the output. Colors and opacity
are presentation choices; they do **not** represent calibrated
temperature, radiation, magnetic intensity, tissue type or density.

### View 03: actual stream tracing of an independent vector field

The synthetic vector field attached to *every* scene is

$$
\boxed{
\mathbf v(x,y,z;\tau)=
\begin{pmatrix}
-y+0.32\sin(2.8z+\tau)\\
x+0.25\cos(3z-\tau)\\
0.35+0.19\sin(2.7x+2.1y+\tau)
\end{pmatrix}.
}
$$

The base component `(-y,x,0)` generates rotation about the vertical
axis, and the other terms add a spatially modulated helical drift.
A mathematical property of this *particular expression* is

$$
\nabla\cdot\mathbf v=
\frac{\partial v_x}{\partial x}+
\frac{\partial v_y}{\partial y}+
\frac{\partial v_z}{\partial z}=0.
$$

Being divergence-free is **not sufficient** to make it a
Navier-Stokes, magnetohydrodynamic, or electromagnetic solution.
There is no coupling to the chosen scalar `f_s`, no pressure,
viscosity, force balance, or physical boundary conditions.

`vtkStreamTracer` integrates **instantaneous streamlines** for
a frozen phase `\tau_0`:

$$
\frac{d\mathbf X}{ds}=\mathbf v(\mathbf X(s);\tau_0),
\qquad \mathbf X(0)=\mathbf x_{\mathrm{seed}}.
$$

The selected solver is fourth-order Runge-Kutta. Its conceptual
one-step formula for a generic integration step `h` is

$$
\begin{aligned}
\mathbf k_1&=\mathbf v(\mathbf X_n;\tau_0),\\
\mathbf k_2&=\mathbf v(\mathbf X_n+\tfrac{h}{2}\mathbf k_1;\tau_0),\\
\mathbf k_3&=\mathbf v(\mathbf X_n+\tfrac{h}{2}\mathbf k_2;\tau_0),\\
\mathbf k_4&=\mathbf v(\mathbf X_n+h\mathbf k_3;\tau_0),\\
\mathbf X_{n+1}&=\mathbf X_n+
\tfrac{h}{6}(\mathbf k_1+2\mathbf k_2+2\mathbf k_3+\mathbf k_4).
\end{aligned}
$$

The code requests `220` seed points in a ball of radius
`0.65` centered on `(0,0,-0.85)`, traces in both directions,
sets VTK's initial integration step parameter to `0.035` and
maximum propagation to `8.0`. VTK controls the effective
interpolation and step interpretation; `0.035` is **not a
physical time step**. `vtkTubeFilter` draws each computed
polyline as a six-sided tube of radius `0.009` for visibility,
not as a material object or pipe of known dimensions.
Streamlines of a *frozen* field are **not particle pathlines
through a time-varying flow**.

The adjacent slice uses `vtkCutter` to evaluate a horizontal
cross-section of the *scalar* field:

$$
P_{z_s}=\{(x,y,z):z=z_s\},\qquad
f_{\mathrm{slice}}(x,y)=f_s(x,y,z_s;\tau).
$$

`Up` and `Down` move `z_s` in steps of `0.1` within
`[-1.3,1.3]`. These are synthetic coordinates with no
distance or measurement-unit conversion.

## Analytical verification: what does and does not pass as evidence

The existing headless `--verify` path is a **different test
field**: `F(x,y,z)=x^2+y^2+z^2` on `[-1.4,1.4]^3`, sampled
in double precision. Its level set at `F=0.64` is an exact
sphere of radius `r_0=0.8` with known measures

$$
V_{\mathrm{exact}}=\frac{4\pi r_0^3}{3},\qquad
A_{\mathrm{exact}}=4\pi r_0^2.
$$

The test compares VTK's approximated triangle-mesh volume
and surface area using

$$
\frac{|V_{\mathrm{VTK}}-V_{\mathrm{exact}}|}{V_{\mathrm{exact}}}
<0.035,\qquad
\frac{|A_{\mathrm{VTK}}-A_{\mathrm{exact}}|}{A_{\mathrm{exact}}}
<0.035.
$$

It additionally requires one connected mesh region, zero
detected boundary/non-manifold edges, and more than `500`
triangles. **It is not a general proof of arbitrary mesh
topology**; no Euler characteristic or higher homology is
computed. The `--verify-scenes` route tests the four
synthetic fields at phase `0.5` and threshold `0.52`, requiring
bounded nontrivial scalar ranges, more than `100` extracted
polygons, and more than `20` StreamTracer tube cells.
These tests confirm specified numerical outputs; they do not
verify physical correctness or interactive rendering quality.

## Measurement, simulation and visualization limitations

Field samples and velocity vectors are generated by
`vtkSMPTools::For` under the selected VTK SMP backend.
An independent BuildEngine oneTBB task computes complete
volumes, isosurfaces, normals, traced flow and tubes, then
publishes them to the VTK interactor. **The interactor still
calls OpenGL rendering synchronously**, so a slow GPU driver
or software rasterizer can affect user-interface responsiveness.

The HUD separates CPU scalar generation, CPU filter processing,
and the rolling average of the last 64 entire
`vtkRenderWindow::Render()` wall-clock calls. The last
measurement may include CPU work and driver synchronization;
it is **not a GPU timestamp**, nor directly comparable to
device-only Vulkan or Direct3D timing. Rendering speed is
resolution-, driver-, transfer-function- and scene-dependent.

The three views are representations of the *same sampled
scalar field* plus a deliberately **independent** vector
field. No real-world units, source provenance, calibrated
legend, confidence intervals, measurement uncertainty,
conservation laws, validated PDE solver, spatial orientation
metadata or boundary/initial conditions exist in the artistic
scenes. The effects of color, lighting, transparency,
surface smoothing and camera perspective must not be
misinterpreted as physical features.

A potential **real scientific application** would replace
`MakeField` with appropriately calibrated and attributed
measurements or independently validated numerical fields
and supply a physically corresponding velocity field.
Coordinates, units, data provenance, uncertainty, physical
assumptions and convergence would have to be verified first.
The VTK rendering/analysis pipelines could then be adapted;
**this is not an existing data-import or simulation feature**.

## Threading and determinism

The oneTBB task group computes a complete immutable `SceneFrame`:
scalar values and velocity vectors via `vtkSMPTools`, both isosurfaces,
normals, and streamline tubes. A mutex-protected completed frame crosses
back to the interactor thread, which alone updates volume and surface
mappers and performs `Render()`. Scene generations supersede stale frames;
only one CPU producer is active. Pausing does not remove VTK camera
interactivity.

## Measurements

The native HUD displays completed field-generation CPU time,
VTK geometric/streamline filter CPU time, mesh triangle and streamline
cell counts, and the rolling mean of the last 64 complete
`vtkRenderWindow::Render()` calls. That last measurement includes host
submission, VTK processing and potential synchronization; it is **not**
a calibrated hardware GPU timing metric. The active OpenGL version and
capability report are emitted from the real VTK context, not inferred
from the selected driver name.

Existing analytic sphere verification continues to check topological
closure, one component, volume and area against a reference sphere
to within 3.5%. The separate `--verify-scenes` regression checks the
four presentation fields for bounded scalar ranges, nonempty
`FlyingEdges3D` triangles and nonempty `vtkStreamTracer` tubes
without requiring a GPU.

## BuildEngine module expansion

The preexisting VTK 9.7.2 build omitted several important capabilities.
The **BuildEngine-Admin** VTK package definition now explicitly enables
`FiltersGeneral`, `FiltersFlowPaths`, `FiltersModeling`,
`InteractionWidgets`, and `RenderingContext2D`; it also declares
their matching Release/Debug dynamic artifacts. No static fallback,
MSVC, uncontrolled package search, Python build glue or additional
SDK installation is introduced. Build definitions have an updated UTC
timestamp to invalidate the relevant library build state.

The current package on disk cannot provide these new targets until
the VTK package build and installation have completed on the target
environment. Keep the existing Mesa/system-OpenGL choice and isolate
any managed Mesa acceptance to its separate install root.

**[not verified]** Native source compilation, expanded VTK package,
rendering and performance must be verified with BCC64X and CTest.


## Win32 fullscreen fix (29 November 2026)

VTK 9.7.2's mapped-window `vtkWin32OpenGLRenderWindow::SetFullScreen()`
calls `WindowRemap()`, finalizing and recreating the OpenGL context
and HWND. The previous showcase performed this operation inside a
KeyPressEvent callback and immediately rendered again, risking a
stuck Win32 interactor. The fullscreen transition now uses native
borderless styles on the *same* VTK HWND via `SetWindowLongPtrW`
and `SetWindowPos`, without destroying the graphics context.
The active monitor's true `rcMonitor` bounds determine the
fullscreen rectangle; the saved normal `WINDOWPLACEMENT` and
window styles are restored on F11 or Esc. The initial normal window
fits 88% of the primary monitor's `rcWork`, capped at 1800x980.

Key callbacks now only set pending flags, and the TimerEvent
performs the state change before drawing. A second Render() is
never invoked synchronously inside KeyPressEvent.

### Interactive acceptance

1. Check the initial title and entire window fit the desktop.
2. Press F11, then F11 again, verifying normal placement restores.
3. Enter fullscreen again; Esc must exit it.
4. Move the window to another monitor; repeat F11 / Esc.
5. Verify the four scenes, camera trackball and keyboard controls
   continue to work across the transitions.

**[not verified]** BCC64X build, Windows monitor transitions and
driver behavior require testing on the native development machine.

## Live graphics provider evidence and performance interpretation

VTK's `vtkOpenGLRenderWindow::ReportCapabilities()` queries the
actual initialized GL context via `glGetString(GL_VENDOR)`,
`GL_RENDERER`, and `GL_VERSION`. The showcase now extracts and
logs these three values and the loaded `opengl32.dll` path, rather
than inferring renderer identity from the VTK import library or
a software-sounding DLL name.

The independent `--diagnose-gl` mode creates an extremely small
VTK window, renders once, reports the actual provider, and exits
without creating or processing a scientific dataset. The
interactive HUD shows the renderer identity, marking known
software-OpenGL signatures. That marker is heuristic and does
not certify hardware acceleration for unrecognized drivers.

The keyboard's **V** switch disables the real
`vtkGPUVolumeRayCastMapper` actor and resets the complete
Render-duration rolling mean. Because all scientific CPU
pipelines remain intact, this helps identify expensive volume
rendering separately from field and filter computation.
The same performance analysis must account for three
simultaneous renderers, scalar sampling, two FlyingEdges
surfaces, a Runge-Kutta StreamTracer and a Cutter.

The bundled `libvtkpng`, `libvtklz4`, `libvtklzma`,
`libvtkpugixml`, `libvtkjsoncpp`, `libvtkkissfft`,
and `libvtkloguru` DLLs originate in VTK's third-party
modules. Several may ultimately be built against the
existing BuildEngine-managed packages using upstream's
`VTK_MODULE_USE_EXTERNAL_*` switches and compatible
imported CMake targets, but none indicates software OpenGL.
Externalizing them requires a separate pinned dependency
migration and native ABI/consumer acceptance.
