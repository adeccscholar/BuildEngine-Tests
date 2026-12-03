# CompareTest — Native geographic data processing with BuildEngine

## From parsing benchmark to complete high-performance I/O workflow

CompareTest demonstrates how independently managed native C++ libraries can be
combined in a realistic consumer, rather than merely passing isolated library
smoke tests. The historical comparison program remains available; the optimized
`compare-test-blocks` executable runs the same complete geographic processing
workflow with block-based input, parallel filesystem operations and reusable
Boost.Iostreams devices. Both are built with C++Builder 13 / BCC64X, C++23 and
the managed BuildEngine package stack.

## Workload and correctness

The recorded development-system workload contains 384,860 address records in
a 36,533,626-byte input file. It calculates geographic distances and bearings,
sorts and writes the full report, deletes and recreates the generated directory
hierarchy, writes 10,853 street files, releases and reloads the records,
partitions and sorts the selected records, then writes a final report with
1,653 records. Street-file output alone comprises 23,643,884 bytes (about
2,179 bytes per file), with 109 directory creation requests.

This is primarily a small-file and metadata workload, not a sequential SSD
bandwidth benchmark. The optimized consumer checks both input files and the
complete output reports, directory names, file sets and file bytes against the
historical reference in E:\Test_Reference. It fails on a mismatch. Reference
checking is outside the measured operation total.

## Managed libraries and reusable architecture

| Component | Catalog version (3 December 2026) | Role |
| --- | --- | --- |
| fast_float | 8.3.3 | Decimal parsing of geographic coordinates and numeric fields |
| oneTBB | 2023.2.0 | Parallel parsing, sorting, file ranges, task groups, bounded directory-operation arena and worker-local state |
| Boost.Filesystem | 1.92.0 | Native paths, directory discovery, creation and removal |
| Boost.Iostreams | 1.92.0 | Memory-mapped full-report output and binary file_descriptor devices |
| adecc-core-lib | Submodule revision | Whole-file views, line-block partitioning, direct grouped formatting and reusable managed-library adapters |
| zlib | 1.4 | Managed transitive dependency of Boost.Iostreams; no compression is performed by this workload |

The versions are active catalog selections or the Boost CMake version contract;
they are not an assertion that every installed runtime file has been independently
audited. The historical baseline and optional tuning executable use fast_float
and oneTBB without the new Boost integration.

Standard-only utilities live in `adecc/cpp_domain`; reusable package-dependent
utilities live in `adecc/cpp_buildengine_libs`. In particular,
`parallel_filesystem_boost_tbb.h`, `mapped_file_boost.h` and
`file_descriptor_boost.h` keep the Boost integration outside the application
domain model. The optimized application does not implement its own direct
Windows I/O calls; operating-system abstraction is supplied by the libraries.

```mermaid
flowchart LR
    A["Input / CP1252"] --> B["Line blocks + fast_float"]
    B --> C["oneTBB calculation and sort"]
    C --> D["Boost.Iostreams mapped full report"]
    D --> E["Boost.Filesystem directory operations"]
    E --> F["Worker-local descriptor output"]
    F --> G["Worker-local descriptor input"]
    G --> H["Partition / sort / descriptor final report"]
    H --> I["Exact reference comparison"]
```

## Why reusable devices matter

A street-file worker owns a reusable serialization buffer and a public
`boost::iostreams::file_descriptor`. Readers likewise reuse a worker-local
device. Each independent file is opened in explicit binary input or output
mode, processed and closed. Reads determine the length by seeking on the open
device and rewinding. Checked transfers handle short reads/writes; lack of
progress or premature EOF fails the operation. Native Boost paths are preserved.
The full report uses a memory mapping with disjoint parallel buffer copies;
the smaller final report uses ordered descriptor writes.

The public bidirectional descriptor avoids the missing definition of the
templated `file_descriptor_source::open(Path, mode)` overload encountered in
the Boost 1.92 integration. Device reuse does not mean retaining open handles
across files or guaranteeing reuse of internal allocations.

Earlier experiments with native Windows I/O, standard streams, indirect index
sorting, synchronized file batches and a continuous oneTBB pipeline were
evaluated. The final implementation keeps Boost.Filesystem, direct record
sorting and direct parallel file tasks. Directory creation and recursive
deletion use a bounded arena; file reads and writes use the default scheduler.
The very small files made extra pipeline handoffs and barriers unattractive
in the observed workload.

## Measured development progress

Successive five-run experiments on the development system:

| Revision | Mean operation time |
| --- | ---: |
| Historical reference | 1,185.613 ms |
| Block reader | 1,104.709 ms |
| Native Windows I/O | 1,000.193 ms |
| Standard C++ streams | 1,042.729 ms |
| Boost.Iostreams mapped output | 990.449 ms |
| Boost.Filesystem with batched output | 1,312.376 ms |
| Boost.Filesystem with pipeline | 1,209.767 ms |
| Direct parallel standard-stream output | 1,037.574 ms |
| Boost.Filesystem + reusable descriptors | 887.077 ms |

The five-run descriptor experiment achieved a 25.18% lower mean runtime than
the historical reference, or 33.65% higher workflow throughput. All five runs
were below one second and passed the exact reference comparisons. These are
successive end-to-end experiments, not isolated causal measurements of individual
libraries.

The subsequent tuned descriptor revision was validated in two independent
25-run series, with 1 MiB input blocks, file grain 16 and per-file diagnostics
disabled. The final presentation uses a five-second inter-run cooldown.

| Statistic | Tuned, 4 s cooldown | Tuned, 5 s cooldown |
| --- | ---: | ---: |
| Runs | 25 | 25 |
| Minimum | 819.738 ms | 824.859 ms |
| Median | 884.626 ms | 890.731 ms |
| Mean | 971.489 ms | 979.355 ms |
| Maximum | 1,384.136 ms | 1,375.250 ms |
| Standard deviation | 187.003 ms | 188.450 ms |
| Below one second | 19/25 | 15/25 |
| Exact reference checks | 25/25 | 25/25 |

Across both extended series the mean is 975.422 ms, 17.73% below the historical
five-run mean; 34 of 50 runs are below one second and all 50 reference checks
pass. No outliers are discarded. The five-second series does not establish a
performance improvement over the four-second series. Intermittent slower
directory output and deletion remain observable, and their cause has not been
established. The earlier five-run result must not be presented as the final
tuned revision's mean.

The timed total is the sum of twelve operation durations. The 250 ms pauses
between operations, inter-run cooldown and reference checks are excluded.
Normal filesystem caching applies; mapped output is not a guarantee of
physical write durability. Results are not a hard real-time guarantee or an
independent measurement on another system.

## Programs and reproduction

- `compare-test`: original full-workflow baseline.
- `compare-test-blocks`: final optimized full workflow with Boost.Filesystem
  and Boost.Iostreams; enabled by default via COMPARE_BUILD_READ_BLOCKS.
- `compare-read-blocks`: independent block-reader comparison and verification.
- `compare-tune`: optional historical tuning workload.

See [build.md](build.md) for reproduction commands and settings,
[LICENSE.md](LICENSE.md) for license notices, and [SBOM.md](SBOM.md) for declared
dependency evidence. The native measurements are reported development-system
observations, not a new binary or license audit. See also the
[3 December BuildEngine news](https://buildengine.adecc-systemhaus.de/news/2026-12-03/).

## Character encoding contract

CompareTest deliberately processes Windows-1252 (ANSI) data as eight-bit bytes. Input, sorting keys, output and historical reference files must remain CP1252. Source files may be UTF-8; non-ASCII runtime literals use fixed-width octal byte escapes to avoid compiler execution-charset dependencies. Compile-time assertions guard the byte contract. Console output uses code page 1252. Do not transcode the reference data or change global compiler settings to accommodate this project.
