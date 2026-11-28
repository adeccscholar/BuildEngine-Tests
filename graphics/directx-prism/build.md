# Build directx-prism

Run the following commands from the root of BuildEngine-Tests in the managed C++Builder 13 BCC64X shell. No alternate compiler and no automatic system SDK/library search are used.

**Bootstrap**

```bat
cmake -P bootstrap/Bootstrap.cmake
```

**Configure Release**

```bat
cmake -S graphics/directx-prism -B ../build/Test/directx-prism/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/directx-prism/Release
```

**Compile**

```bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
```

**Run native headless CTest**

```bat
ctest --test-dir ../build/Test/directx-prism/Release/cmake --output-on-failure
```

**Install exact runtime dependency closure**

```bat
cmake --install ../build/Test/directx-prism/Release/cmake
```

**Launch the showcase**

```bat
..\build\Test\directx-prism\Release\directx-prism.exe
```

**Optional native desktop OpenGL check**

```bat
..\build\Test\directx-prism\Release\directx-prism.exe --verify-gl
```

Use a separate Debug directory and configuration-specific package imports; do not mix Release and Debug artifacts. The headless test is safe without a graphics desktop, while `--verify-gl` requires an interactive OpenGL-capable Windows session.

**[not verified]** Native BCC64X compile and interactive GPU acceptance pending.

## Matched backend benchmark (Release)

Run after the pinned Vulkan Loader, Mesa Zink and showcase DLL closure are staged:

~~~bat
..\build\Test\directx-prism\Release\directx-prism.exe --probe-vulkan
..\build\Test\directx-prism\Release\directx-prism.exe --benchmark-gl --mesa-backend=softpipe
..\build\Test\directx-prism\Release\directx-prism.exe --benchmark-gl --mesa-backend=d3d12 --mesa-adapter=nvidia
..\build\Test\directx-prism\Release\directx-prism.exe --benchmark-gl --mesa-backend=zink --mesa-adapter=auto
~~~

The protocol fixes 640 x 360, initial shader parameters, 30 warm-up frames,
200 completed GPU draw-pass samples, and a 2400-frame cap. The final result
prints actual renderer, median and P95; caption displays average(64).
Vulkan devices are enumerated separately; a Zink PASS requires a matching
physical Vulkan GPU name in the actual Zink OpenGL renderer.

**[not verified]** Vulkan/Zink runtime and benchmark pending native BCC64X tests.


## Diagnose: Vulkan Loader startup error 126

Windows error 126 during LoadLibraryExW does **not** prove whether vulkan-1.dll
itself is missing or whether one of its PE imports cannot be resolved.
The application now checks the **exact executable directory** first and prints
its expected loader path. If the file exists but loading fails, the diagnostic
explicitly identifies the dependency-closure investigation, preserving the
actual Win32 error. No PATH, unrelated SDK or system Vulkan DLL is substituted.

Build and install the current native executable from the BuildEngine-Tests root
using the already configured Release tree. Do not run an old installed EXE
before the install step has completed:

~~~bat
cmake --build ../build/Test/directx-prism/Release/cmake --parallel 4
cmake --install ../build/Test/directx-prism/Release/cmake
~~~

Verify that the installed application and its managed loader are side by side:

~~~bat
dir ..\build\Test\directx-prism\Release\directx-prism.exe
dir ..\build\Test\directx-prism\Release\vulkan-1.dll
~~~

The closure manifest is generated in the **build-tree runtime output**, not
necessarily in the installed directory; absence beside the installed EXE is
not itself a failure. For the authoritative manifest, use the location
reported by the stage target below the Release CMake build tree.

The install now validates the presence of directx-prism.exe, vulkan-1.dll,
opengl32.dll, libgallium_wgl.dll and dxil.dll in the install prefix.
If staging cannot find vulkan-1.dll in the active package, rebuild and
verify vulkan-loader@1.4.368 in BuildEngine first; never copy an arbitrary
Windows SDK or system Vulkan runtime as a workaround.

Only after installation succeeds, run:

~~~bat
..\build\Test\directx-prism\Release\directx-prism.exe --probe-vulkan
~~~

**[not verified]** Requires a BCC64X Release build/install and actual
Windows Vulkan ICD execution on the development machine.
