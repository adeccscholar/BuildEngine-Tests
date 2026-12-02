# Geometry Cathedral — The Shape of Space

![Original geometric cathedral concept](/images/showcase/graphics-geometry-cathedral/tile.svg)

*Generated concept illustration, not native output.*

## Four live geometry chambers

Geometry Cathedral is an interactive computational geometry laboratory built on actual CGAL predicates and constructions, Assimp model import, oneTBB and managed Mesa OpenGL.

- **Delaunay lattice:** triangular primal mesh from independently generated sites, with clipped dual edges.
- **Voronoi cathedral:** dual circumcenter segments and unbounded rays clipped to the display domain.
- **Crystal hull:** a sculpted Fibonacci sphere, with a genuine CGAL 3D convex hull, illuminated translucent projected triangular faces and topology measurements.
- **Assimp model explorer:** a procedural ribbed architectural OBJ or a user-supplied model, actually imported and triangulated by Assimp. CGAL analyzes the accepted oriented triangle surface; the original imported triangles are rendered even if some faces cannot enter the manifold mesh.

## Mathematics

The Delaunay triangulation has empty circumcircles; the Voronoi cell of site \(p_i\) is

$$V_i=\{x\mid \|x-p_i\|\leq\|x-p_j\|\ \forall j\}.$$

For a finite set \(P\), the convex hull is

$$\operatorname{conv}(P)=\left\{\sum_i\lambda_i p_i\mid\lambda_i\geq0,\ \sum_i\lambda_i=1\right\}.$$

The spatial scene exposes \(V-E+F\), surface area and enclosed volume only for closed accepted meshes. A connected convex polyhedron has Euler characteristic two. The kernel uses exact predicates and inexact constructions; floating-point measurements are not claimed to be exact. Model areas refer to faces accepted by CGAL, not necessarily every imported face.

## Interaction and architecture

Choose a chamber, site count, distribution and deformation. Enable or disable faces, edges and points; adjust glow, orbit, pan and zoom. Geometry is rebuilt asynchronously only after a parameter change. oneTBB generates independent sites and projects triangle vertices; individual CGAL data structures are not concurrently mutated. The GUI retains the latest completed geometry snapshot while the worker computes a replacement.

The common SDL2 / ImGui OpenGL3 adapter renders projected geometry; this is a painter-sorted presentation, not a depth-buffered mesh engine. The shared Mesa selector offers D3D12 with Intel/NVIDIA/automatic adapter, Softpipe and experimental Zink with automatic device selection. Actual GL renderer evidence and a rolling GPU draw measurement appear in the UI and caption. Switching backend starts a new process. F1 About and F11 fullscreen remain available.

## Verification

The headless doctest checks validate planar topology, Voronoi dual existence, squared distance, closed 3D convex hull topology, surface measures, real tetrahedral OBJ import and the architectural mesh. The CTest path does not create an OpenGL context.

**[not verified]** Native BCC64X compilation, actual renderer behavior, visual acceptance and CTest execution are pending.
