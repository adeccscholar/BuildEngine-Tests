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
