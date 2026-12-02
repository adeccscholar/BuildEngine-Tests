# Build and native acceptance — OpenMP Galaxy / Living Cosmos

All commands use the BuildEngine-managed BCC64X toolchain and its installed
shared DLL packages. Do not substitute MSVC/MinGW, local Mesa DLL copies or
system OpenGL development headers.

## Build and install Release

From the BuildEngine-Tests root
(`D:\\local\\embarcadero\\test_v3\\tests`):

~~~bat
cmake -S openmp-galaxy -B ../build/Test/openmp-galaxy/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/openmp-galaxy/Release
~~~

Build the configured targets.

~~~bat
cmake --build ../build/Test/openmp-galaxy/Release/cmake --parallel 4
~~~

Run the selected CTest checks and report failures.

~~~bat
ctest --test-dir ../build/Test/openmp-galaxy/Release/cmake --output-on-failure
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/openmp-galaxy/Release/cmake
~~~

There are **four native headless CTests**: three deterministic
serial/OpenMP benchmark variants plus the new real oneTBB
asynchronous producer/reconfiguration test. The latter must report
both:

~~~text
SHOWCASE|CHECK|async-openmp-first|PASS
SHOWCASE|CHECK|async-openmp-reconfigure|PASS
SHOWCASE|RESULT|PASS
~~~

These represent required prefixes of the actual diagnostic lines.
A successful compilation without CTest PASS is not numerical
acceptance, and CTest does not inspect real GL output.

## Run graphical GPU and software modes

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_viewer.exe --mesa-backend=d3d12 --mesa-adapter=nvidia
~~~

Start the application using the d3d12 backend and intel adapter.

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_viewer.exe --mesa-backend=d3d12 --mesa-adapter=intel
~~~

Start the application using the zink backend.

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_viewer.exe --mesa-backend=zink
~~~

Start the application using the softpipe backend.

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_viewer.exe --mesa-backend=softpipe
~~~

Backend availability is conditional. In particular, the separate
DirectX Prism benchmarks previously showed Intel Zink may block
during device startup; do not treat its presence in the selector
as a successful runtime implementation. Confirm the actual
GL_RENDERER in the Galaxy sidebar for each successful run.

## Desktop visual checks

| Feature | Required observation |
| --- | --- |
| Hamburger control | The right-hand panel hides and restores without losing camera, physics or animation |
| Scene mouse | Left-drag orbits, right-drag pans and wheel zooms **only inside the graphic** |
| Galaxy structure | Four preset shapes differ visibly; arms/scatter/bulge controls change actual seeded positions |
| Physics | Gravity/softening/time-step change the real CPU integration; serial/static/dynamic/guided and 1–16 threads are selectable |
| Responsiveness | Physics runs through oneTBB while the SDL/ImGui event thread remains available |
| Softpipe | Genuine OpenGL scene is visible at ≤320×180 output pixels while full CPU star population is retained |
| D3D12/Zink | Real 100%, 150%, 200% FBO render scales; up to 4096 pixels per axis |
| Cinematic effects | Core, glow, nebula, twinkling, warm/cool, exposure and visibly decaying star trails |
| Pause and reset | Pause stops physics steps but not rendering; seeded reset clears history and restores initial positions |
| GPU metrics | Caption shows arithmetic mean of last 64 completed GPU passes, sidebar has independent CPU batch time and actual renderer |
| Shutdown | Closing while OpenMP task is active joins oneTBB safely without a window/context lifetime violation |

The stellar state is calculated on the CPU even when the
renderer uses NVIDIA D3D12 or Zink; do not claim physics GPU
acceleration. For fair comparisons, match star count, FBO pixel
dimensions, effect settings, simulation workload and VSync.
The tiny Softpipe preview is **not** comparable to 200% hardware
GPU output.

## Repeatable numerical benchmark

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_benchmark.exe 2048 12 4
~~~

Run the OpenMP galaxy benchmark with the specified simulation parameters.

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_benchmark.exe 2048 12 4 6 1.35 0.32 0.45 0.09
~~~

Run the OpenMP galaxy benchmark with the specified simulation parameters.

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_benchmark.exe 2048 12 4 5 1.12 0.62 1.40 0.36
~~~

Verify the asynchronous snapshot producer.

~~~bat
..\build\Test\openmp-galaxy\Release\galaxy_async_test.exe
~~~

The benchmark prints CSV rows for serial and each selected
OpenMP scheduling strategy. The asynchronous test explicitly
validates two oneTBB-published immutable OpenMP snapshots
against the serial reference with a finite timeout.

**[not verified]** The source, CMake and test definitions are saved
on main, but neither BCC64X compilation nor desktop tests
are available from this environment. Inspect and report
the native build/test result before marking this showcase PASS.
