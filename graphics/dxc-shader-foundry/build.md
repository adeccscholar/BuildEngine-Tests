# Build dxc-shader-foundry

Run the following commands from the root of BuildEngine-Tests in the managed C++Builder 13 BCC64X shell. No alternate compiler and no automatic system SDK/library search are used.

**Bootstrap**

```bat
cmake -P bootstrap/Bootstrap.cmake
```

**Configure Release**

```bat
cmake -S graphics/dxc-shader-foundry -B ../build/Test/dxc-shader-foundry/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/dxc-shader-foundry/Release
```

**Compile**

```bat
cmake --build ../build/Test/dxc-shader-foundry/Release/cmake --parallel 4
```

**Run native headless CTest**

```bat
ctest --test-dir ../build/Test/dxc-shader-foundry/Release/cmake --output-on-failure
```

**Install exact runtime dependency closure**

```bat
cmake --install ../build/Test/dxc-shader-foundry/Release/cmake
```

**Launch the showcase**

```bat
..\build\Test\dxc-shader-foundry\Release\dxc-shader-foundry.exe
```

**Optional native desktop OpenGL check**

```bat
..\build\Test\dxc-shader-foundry\Release\dxc-shader-foundry.exe --verify-gl
```

Use a separate Debug directory and configuration-specific package imports; do not mix Release and Debug artifacts. The headless test is safe without a graphics desktop, while `--verify-gl` requires an interactive OpenGL-capable Windows session.

**[not verified]** Native BCC64X compile and interactive GPU acceptance pending.

## Softpipe interactive regression

The updated GUI consumes the managed oneTBB DLL and uses a shared SDL/WGL
context for the interactive 160 x 90 software preview. From this repository
root, build and install after synchronizing `main`:

~~~bat
cmake -S graphics/dxc-shader-foundry -B ../build/Test/dxc-shader-foundry/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/dxc-shader-foundry/Release
~~~

Build the configured targets.

~~~bat
cmake --build ../build/Test/dxc-shader-foundry/Release/cmake --parallel 4
~~~

Run the selected CTest checks and report failures.

~~~bat
ctest --test-dir ../build/Test/dxc-shader-foundry/Release/cmake --output-on-failure
~~~

Install the executables and their managed runtime dependencies.

~~~bat
cmake --install ../build/Test/dxc-shader-foundry/Release/cmake
~~~

Start the application using the softpipe backend.

~~~bat
..\build\Test\dxc-shader-foundry\Release\dxc-shader-foundry.exe --mesa-backend=softpipe
~~~

Verify that the controls appear before the slow first software frame,
the final image is visible and the controls remain usable. Confirm that
`Compile again` still compiles real DXIL and that backend restart/F1/F11
continue to work. The Direct3D/Vulkan paths retain their original rendering
workloads. The headless compiler CTest is not a substitute for this visual
desktop acceptance.

**[not verified]** The new shared-context Softpipe GUI has not yet passed
native BCC64X compilation and interactive execution.
