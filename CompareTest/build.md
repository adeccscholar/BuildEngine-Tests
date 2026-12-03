# Build — CompareTest

Run from the BuildEngine-Tests root in the RAD Studio 13 Developer Command Prompt:

```bat
cmake -P bootstrap/Bootstrap.cmake
```

```bat
cmake -S CompareTest -B ../build/Test/CompareTest/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/CompareTest/Release
```

```bat
cmake --build ../build/Test/CompareTest/Release/cmake
```

```bat
cmake --install ../build/Test/CompareTest/Release/cmake
```

```bat
ctest --test-dir ../build/Test/CompareTest/Release/cmake --output-on-failure
```

Use independent Debug paths and switch both configuration settings to Debug. Ensure the BuildEngine package catalog and DLL staging are available; CTest may report zero tests when only an interactive viewer is defined.

## Current recommended configuration

The completed optimized workflow is `compare-test-blocks`, not the optional
`compare-tune` or the isolated reader. Its Boost dependencies resolve from the
managed package root; both Boost::filesystem and Boost::iostreams must be shared
libraries. The source uses the active fast_float and oneTBB packages.

| CMake setting | Final default |
| --- | --- |
| COMPARE_BUILD_READ_BLOCKS | ON |
| COMPARE_BLOCK_BYTES | 1048576 |
| COMPARE_FILESYSTEM_CONCURRENCY | 8 |
| COMPARE_FILE_GRAIN | 16 |
| COMPARE_IO_DIAGNOSTICS | OFF |
| COMPARE_BUILD_TUNE | OFF |

From the Tests root, after updating the repository and submodule:

```bat
git pull --ff-only
git submodule update --init --recursive
cmake -S CompareTest -B ../build/Test/CompareTest/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/CompareTest/Release -DCOMPARE_BUILD_READ_BLOCKS=ON -DCOMPARE_BLOCK_BYTES=1048576 -DCOMPARE_FILESYSTEM_CONCURRENCY=8 -DCOMPARE_FILE_GRAIN=16 -DCOMPARE_IO_DIAGNOSTICS=OFF
cmake --build ../build/Test/CompareTest/Release/cmake --parallel 4
ctest --test-dir ../build/Test/CompareTest/Release/cmake --output-on-failure
cmake --install ../build/Test/CompareTest/Release/cmake
..\build\Test\CompareTest\Release\compare-test.exe 5 E:\Test
..\build\Test\CompareTest\Release\compare-test-blocks.exe 25 E:\Test
```

**Safety:** E:\Test is a disposable working directory, distinct from
E:\Test_Reference. The workflow removes and recreates its generated directories
and files. Use a controlled tree without junctions, mount points or nonstandard
reparse points. CTest verifies the isolated reader; the full workflow requires
the actual working and reference datasets.

The optimized statistics use the prefix `boosttuned_1048576_g16_d0_` with
the default settings. The final 25-run five-second-cooldown series achieved a
mean of 979.355 ms, median 890.731 ms and 25/25 exact reference checks.
See [Description.md](Description.md) for the full development comparison.

## Historical development notes

The sections below describe intermediate experimental revisions in chronological
order, not additional selectable modes of the current executable. Statements
about pending native execution refer to those historical revisions.

## Independent block reader comparison

The existing compare-test and compare-tune paths remain unchanged.
The new compare-read-blocks executable compares Reading with a block-based reader
using the same CP1252 bytes and the same TDataNew conversion methods.
It checks each record in original order and reports separate phase timings.
The historical reader requires a final LF; the new line abstraction supports both forms.

```bat
git submodule update --init --recursive
cmake --build ../build/Test/CompareTest/Release/cmake --target buildengine-stage-compare-read-blocks
cmake --install ../build/Test/CompareTest/Release/cmake
..\build\Test\CompareTest\Release\compare-read-blocks.exe D:\Test\berlin_infos.dat
```

The initial timings are single observations, with a warmed filesystem cache
after a preflight read. No speedup is claimed before measurement. The test
keeps both result vectors alive for exact equality checking.

## Full workflow comparison

The original compare-test remains the baseline. compare-test-blocks builds the
same Test.cpp and MyProcess.cpp workflow, changing only the first Reading call.
Both use the same reference directory E:\Test_Reference, calculation, sorting,
file output, directory write/read, partitioning and final output checks.
Run sequentially on the same working directory (not the reference directory);
the workflow deletes and recreates its usual generated output files/directories.

```bat
cmake --build ../build/Test/CompareTest/Release/cmake --parallel 4
cmake --install ../build/Test/CompareTest/Release/cmake
..\build\Test\CompareTest\Release\compare-test.exe 5 E:\Test
..\build\Test\CompareTest\Release\compare-test-blocks.exe 5 E:\Test
```

The candidate uses 1 MiB blocks by default. Change the CMake cache setting
COMPARE_BLOCK_BYTES to test other sizes. Candidate protocol/overview filenames
include blocks_<size>_ so the historical files are distinguishable.
The legacy workflow's timing and checking semantics are retained. The isolated
compare-read-blocks executable remains available.

## High-performance I/O revision

The existing compare-test remains unchanged. compare-test-blocks now uses
parallel ordered Windows writes for both reports, direct per-file serialization
and writes for street files, prefix offsets for directory input, and bottom-up
parallel directory deletion. Both report formats and CP1252/CRLF bytes are retained.
Reference verification now requires exact bytes and identical tree contents;
failures terminate the optimized run. Reference checking is outside the operation total.
The candidate's protocol and overview names use the fastio_ prefix.
Native BCC64X execution of this revision is pending.

## Portable high-performance revision

compare-test-blocks now writes ordered report buffers through a binary C++ stream.
Independent street files still use parallel oneTBB writers. Direct grouped decimal
formatting, worker-local buffer reuse, cached district paths and parallel street-file
enumeration reduce overhead. Deletion uses std::filesystem only and requires a
controlled working tree without junctions, mount points or nonstandard reparse points.
The original CP1252/CRLF bytes and strict reference check remain mandatory.
Protocol and overview names use portableio_. Native execution pending.

## Boost mapped output revision

The full report uses Boost.Iostreams mapped_file_sink and oneTBB disjoint
buffer copies. Small partial reports and independent street files retain binary
standard streams. Directory removal uses dynamic oneTBB subtree tasks and
std::filesystem::remove; files are enumerated before removal, with batches
for large leaf directories. The controlled-tree precondition remains unchanged.
The existing 250 ms inter-operation pauses and 20 x 200 ms inter-run cooldown
remain unchanged. Strict byte and tree comparison remains mandatory. Protocol
and overview names use boostio_. Mapped output has buffered filesystem semantics,
not a physical durability guarantee. Native BCC64X execution is pending.

## Boost.Filesystem revision

The optimized full workflow uses managed shared Boost.Filesystem for directory
iteration, file sizes, directory creation, and recursive task-based deletion.
Native path representations are preserved at the standard stream boundary.
Filesystem operations execute in a dedicated oneTBB task_arena, default 8
execution slots (COMPARE_FILESYSTEM_CONCURRENCY). CPU sorting, parsing and
serialization retain the default scheduler. Directory output sorts a size_t
index vector rather than moving address records. Text is serialized in bounded
batches of 256 files, then written by the I/O arena. Original output formats,
strict reference comparison, operation order and cooldowns are unchanged.
Statistics use boostfs_. Native BCC64X execution pending.

## Continuous Boost.Filesystem pipeline

Retains Boost.Filesystem and the bounded deletion and directory creation arena.
Street-file discovery, reading and counting use the unrestricted oneTBB scheduler;
line counts are computed in the same task as the read. The second sort again
moves address records directly. Output uses parallel_pipeline with at most four
live tokens per default concurrency slot, bounded by file count. Formatting and
independent binary writes overlap without batch barriers. Full report mapping,
byte-exact checks, CP1252/CRLF and cooldowns are unchanged. Statistics use boostpipe_.
Native BCC64X execution pending.

## Direct parallel Boost.Filesystem output

The pipeline is replaced by one parallel_for over independent street files.
Each worker serializes and writes in the same task, reusing its own string
buffer via enumerable_thread_specific. Boost.Filesystem, mapped report output,
direct record sorting, unrestricted reads, bounded directory creation/deletion,
reference checks and cooldowns are unchanged. Each run prints wall-clock phase
measurements and summed per-worker serialization/open/write/close durations
outside the measured operation. Instrumentation overhead is included in the
operation time. Directory counts are creation requests, not successful creates.
Statistics use boostdirect_. Native BCC64X execution pending.

## Reusable Boost.Iostreams devices

Street files use worker-local file_descriptor_source and file_descriptor_sink
objects. Each file is opened, read or written in binary mode, and explicitly
closed before the device is reused. Short transfers are checked and retried;
premature EOF or lack of progress fails the run. The existing per-worker string
buffer, filesystem operations, mapped full report, small partial report stream,
parallel scheduling, timing instrumentation, reference checks and cooldowns
remain unchanged. Device reuse does not retain open handles across files or
promise reuse of Boost's internal allocations. The input file size is still
obtained with Boost.Filesystem. Statistics use boostdevice_.
Native BCC64X execution pending.

### Boost 1.92 descriptor path compatibility

The upstream file_descriptor_source::open(Path, mode) template is declared
but not defined. Use the public bidirectional file_descriptor device with
explicit input-only/output-only modes for both worker-local objects. Its
inline path overload preserves the native Boost path, including Windows wide
paths. No package rebuild, narrow path conversion or platform API is needed.
Transfers are limited to 16 MiB per device call to respect underlying size
limits. Benchmark configuration and output naming are unchanged.

## Tuned descriptor revision

The verified descriptor baseline (commit 48636de) achieved 0.887077 s mean,
0.870981 s minimum and 0.886694 s median over five complete runs; all exact
reference comparisons passed. The new revision sizes each street file using
seek on its already open device and rewinds before reading. Independent file
reads and writes use a blocked_range grain of 16 by default; the automatic
partitioner may subdivide ranges further according to oneTBB scheduling.
The partial report uses a binary descriptor with ordered buffers. The full
report remains memory mapped. Per-file worker timings are optional and off
by default; wall-clock phases and byte/file counts remain available. Configure
with -DCOMPARE_IO_DIAGNOSTICS=ON to restore detailed diagnostics. The report
and protocol identify grain and diagnostic mode. Cooldowns, exact comparison,
deletion arena and input block size are unchanged. The subsequent extended native measurements are recorded below; seek versus metadata-query cost was not independently isolated.

## Final benchmark presentation

The tuned revision passed all 25 byte-exact reference checks in the extended
native benchmark (mean 0.971489 s, median 0.884626 s, minimum 0.819738 s).
Routine output now contains only the historical operation lines, reference
checks and final statistics. Additional directory I/O diagnostic lines are
removed from the console; the existing internal instrumentation configuration
is unchanged. Both full-workflow executables use 25 x 200 ms inter-run cooldown
(5 seconds), with the original 250 ms inter-operation pauses unchanged.
Cooldowns and reference checks remain outside the measured operation total.
