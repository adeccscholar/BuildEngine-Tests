# Build Geometry Cathedral
Run from BuildEngine-Tests root in the configured C++Builder 13 BCC64X shell. Only exact managed packages and version-specific CGAL/Assimp CMake exports are permitted.
**Bootstrap and validate the managed toolchain:**

```bat
cmake -P bootstrap/Bootstrap.cmake
```

**Configure Release with Ninja and the BuildEngine initial cache:**

```bat
cmake -S graphics/geometry-cathedral -B ../build/Test/geometry-cathedral/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/geometry-cathedral/Release
```

**Compile the native application:**

```bat
cmake --build ../build/Test/geometry-cathedral/Release/cmake --parallel 4
```

**Execute the registered CTest checks:**

```bat
ctest --test-dir ../build/Test/geometry-cathedral/Release/cmake --output-on-failure
```

**Install the executable and exact runtime closure:**

```bat
cmake --install ../build/Test/geometry-cathedral/Release/cmake
```

**Launch the interactive showcase:**

```bat
..\build\Test\geometry-cathedral\Release\geometry-cathedral.exe
```
Debug requires its own configured directory and managed Debug DLL closure. Native GUI F11 and F1 follow the common showcase policy.
**[not verified]** Awaiting genuine BCC64X application execution.

## Graphics backend and interaction

Launch using the managed Mesa D3D12 path and NVIDIA preference.

```bat
..\build\Test\geometry-cathedral\Release\geometry-cathedral.exe --mesa-backend=d3d12 --mesa-adapter=nvidia
```

Launch using the Intel preference.

```bat
..\build\Test\geometry-cathedral\Release\geometry-cathedral.exe --mesa-backend=d3d12 --mesa-adapter=intel
```

Use the CPU reference backend.

```bat
..\build\Test\geometry-cathedral\Release\geometry-cathedral.exe --mesa-backend=softpipe
```

Use experimental Zink with automatic Vulkan device selection.

```bat
..\build\Test\geometry-cathedral\Release\geometry-cathedral.exe --mesa-backend=zink --mesa-adapter=auto
```

Select the geometry chamber in the left panel. Drag left to orbit, right to pan and use the mouse wheel to zoom. For Assimp import, enter a local model path and select Import model. The actual renderer is reported in the backend panel.
