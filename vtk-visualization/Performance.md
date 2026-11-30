# VTK Scientific Theater | Parallel execution and measured performance

30 November 2026 — native BCC64X Release, VTK 9.7.2, oneTBB 2023.2.0, LLVM OpenMP 20.1.7.

## Experimental design

The four synthetic fields are sampled on a 129³ Cartesian grid (2,146,689 points).
The headless V1 comparison evaluates each scene once at phase 0.5 and isovalue
0.52, with 220 seeds, bidirectional RK4 integration, six-sided tubes and
unchanged spatial resolution. CPU total = field generation + pipeline wall
time. Rendering is excluded. Individual concurrent stage durations must not
be added to obtain wall time.

V1 partitions completed streamlines for tube generation. V2 partitions seeds
before tracing, disables unused vorticity calculations in all modes, and
generates tubes independently per seed partition. V2 uses separate trace and
tube synchronization boundaries. Its interactive evidence identifies Mesa
26.2.1 / OpenGL 4.6 / D3D12 NVIDIA RTX 4000 Ada Generation Laptop GPU, with
32 estimated SMP threads and 32 trace/tube partitions. Estimated threads
are not a measurement of CPU utilization.

## V1 controlled headless comparison

![Measured V1 CPU strategies](../Images/manuals/vtk-visualization/architecture/benchmark-strategies-v1.svg)

| Strategy | Mean field (ms) | Mean filters (ms) | Mean total (ms) | Speedup |
| --- | ---: | ---: | ---: | ---: |
| Sequential | 154.946 | 732.518 | 887.464 | 1.000 |
| Procedures | 154.883 | 706.550 | 861.433 | 1.030 |
| Optimized TBB | 14.117 | 466.015 | 480.132 | 1.848 |
| Optimized OpenMP | 16.817 | 502.543 | 519.360 | 1.709 |

| Scene | Sequential | Procedures | TBB | OpenMP |
| --- | ---: | ---: | ---: | ---: |
| Reactor | 884.069 | 873.995 | 466.372 | 612.283 |
| Storm | 877.074 | 863.379 | 457.637 | 441.274 |
| Gyroid | 859.664 | 827.079 | 573.000 | 610.177 |
| Rift | 929.050 | 881.280 | 423.520 | 413.710 |

All times in milliseconds. One observation per scene and strategy; these are
descriptive results, not a statistical ranking of the runtimes.

| Stage mean (ms) | Sequential | Procedures | TBB | OpenMP |
| --- | ---: | ---: | ---: | ---: |
| Field | 154.946 | 154.883 | 14.117 | 16.817 |
| Outer | 10.002 | 9.947 | 48.570 | 3.821 |
| Inner | 8.888 | 9.329 | 36.152 | 3.144 |
| Vector | 68.134 | 68.289 | 6.131 | 6.723 |
| Trace | 434.817 | 428.988 | 327.004 | 350.513 |
| Tube | 208.630 | 207.012 | 111.356 | 118.184 |
| Merge | 0 | 0 | 10.513 | 10.639 |

![Measured V1 per-stage speedup](../Images/manuals/vtk-visualization/architecture/benchmark-stage-speedup.svg)

Procedure-level concurrency alone yields little benefit because the flow
branch dominates the critical path. TBB overlaps contour and flow branches;
OpenMP processes branches in order with internal parallelism. Contention is
a possible explanation for the TBB contour outliers, not a verified cause.

All 16 V1 scene checks passed. Scalar ranges and triangle/tube cell counts
agree across all four strategies: Reactor 51,084; Storm 110,322; Gyroid
761,049; Rift 889,008 triangles; 2,640 tube cells for each scene.

## V2 interactive comparison: matched observations

![Measured V1 to V2 speedup](../Images/manuals/vtk-visualization/architecture/benchmark-matched-v2.svg)

The V1 interactive log contains 97 completed frames; V2 contains 94.
Join the logs on the reported scene and phase, yielding 81 matched pairs.
Every matched pair has identical triangle and tube-cell counts. This is
structural evidence, not pointwise coordinate equivalence. Actual seed
coordinates were not logged.

| Mean duration (ms), matched pairs | V1 | V2 | V1 / V2 |
| --- | ---: | ---: | ---: |
| Field | 15.031 | 15.308 | 0.982 |
| Trace | 410.188 | 86.478 | 4.743 |
| Tube | 111.784 | 123.892 | 0.902 |
| Merge | 12.558 | 14.849 | 0.846 |
| Pipeline wall | 554.989 | 242.115 | 2.292 |

Trace improvement reflects both seed partitioning and disabling unused
vorticity calculations; this experiment does not isolate their individual
contributions. Tube and merge durations increased. Pipeline wall time
decreased by 56.37%. These are matched interactive CPU observations,
not GPU FPS and not a comparison against the V1 headless sequential run.

### V2 complete interactive sample

| Scene | Frames | Field mean | Pipeline mean | Trace mean | Tube mean | Merge mean |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Reactor | 32 | 13.285 | 247.794 | 85.967 | 128.689 | 17.195 |
| Storm | 22 | 16.848 | 269.802 | 90.945 | 148.782 | 13.320 |
| Gyroid | 25 | 13.505 | 226.480 | 85.076 | 109.464 | 13.609 |
| Rift | 15 | 20.396 | 215.237 | 80.232 | 105.554 | 12.558 |
| All | 94 | 15.312 | 242.081 | 85.980 | 124.587 | 14.594 |

Pipeline range 187.400–388.630 ms; trace range 72.316–120.047 ms.
Every V2 frame reports 32 trace partitions, 32 tube partitions and 2,640
tube cells. The actual renderer is confirmed by the native log. The
TubeFilter is again the largest mean flow-stage cost.

![V2 seed partition architecture](../Images/manuals/vtk-visualization/architecture/seed-partition-v2.svg)

## Reproduction and limits

See [build.md](build.md) for executable switches and repeatable commands.
The four V1 headless runs are historical evidence. Running the same commands
on V2 measures V2, not V1. Repeat all four V2 strategies with identical
inputs before claiming a V2 sequential-relative speedup; V2 OpenMP and
pointwise geometry equivalence remain not verified. Multiple repetitions
and controlled CPU frequency/load are recommended for statistical analysis.
