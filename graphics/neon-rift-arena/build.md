# Neon Rift Arena — BCC64X / Direct3D 12 build

From `D:/local/embarcadero/test_v3/tests`:

```bat
cmake -S graphics/neon-rift-arena -B ../build/Test/neon-rift-arena/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/neon-rift-arena/Release
cmake --build ../build/Test/neon-rift-arena/Release/cmake --parallel 4
ctest --test-dir ../build/Test/neon-rift-arena/Release/cmake --output-on-failure
cmake --install ../build/Test/neon-rift-arena/Release/cmake
..\build\Test\neon-rift-arena\Release\neon-rift-arena.exe
..\build\Test\neon-rift-arena\Release\neon-rift-arena-cli.exe --verify
```

The build requires the BuildEngine-packaged DXC executable in the
active `dxc` package. The source explicitly checks supported
package-internal paths and fails if the producer did not publish the
compiler. The shader is compiled twice via native CMake/Ninja rules,
producing `rift.vs.dxil` and `rift.ps.dxil`. No shader blob, tool,
binary or SDK from PATH may substitute for the managed artifact.

Gameplay input: left click activates a shockwave; Space pauses; Up
and Down adjust energy; Esc closes the application. A desktop with
a native D3D12 device and supported display driver is required.
The headless test checks only shader-artifact presence and nonzero
size; it does not establish interactive GPU rendering correctness.

**[not verified]** Run BCC64X compilation and capture an actual image
from the NVIDIA and Intel desktops before accepting the presentation.
