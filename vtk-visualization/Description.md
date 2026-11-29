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

## Scientific mathematical models

- **Plasma Reactor:** perturbed toroidal Gaussian intensity,
  phase-modulated structure and central source
- **Magnetic Storm:** paired helically displaced Gaussian channels,
  rotating in the analytical scalar field
- **Quantum Gyroid:** triply periodic implicit gyroid function built from
  products of trigonometric coordinate terms
- **Seismic Rift:** oscillatory strata displaced by a smooth fault
  function and spatial folds

The overlaid flow data is independently defined, not a derivative or
validated solution of a fluid or electromagnetic PDE. It is a smooth
mathematical vector field whose **real VTK streamlines** make vector-flow
integration visible. It must not be represented as a true plasma,
climate, geology or fluid dynamics prediction.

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
