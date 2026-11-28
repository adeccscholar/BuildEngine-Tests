# Build — OpenGL Earth

Run from the BuildEngine-Tests root in the RAD Studio 13 Developer Command Prompt:

```bat
cmake -P bootstrap/Bootstrap.cmake
```

```bat
cmake -S opengl-sdl2-earth -B ../build/Test/opengl-sdl2-earth/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/opengl-sdl2-earth/Release
```

```bat
cmake --build ../build/Test/opengl-sdl2-earth/Release/cmake
```

```bat
cmake --install ../build/Test/opengl-sdl2-earth/Release/cmake
```

```bat
ctest --test-dir ../build/Test/opengl-sdl2-earth/Release/cmake --output-on-failure
```

Use independent Debug paths and switch both configuration settings to Debug. Ensure the BuildEngine package catalog and DLL staging are available; CTest may report zero tests when only an interactive viewer is defined.

## Applications and operator instructions

**OpenGLSDL2EarthDemo:** Native interactive SDL2/OpenGL 3D logo and day/night Earth.

```bat
..\build\Test\opengl-sdl2-earth\Release\OpenGLSDL2EarthDemo.exe
```

### Controls

Use on-screen scene buttons for Logo, Earth Day, Earth Night. Logo mode: Left/Right and Up/Down orbit the camera, Home/End adjust spotlight azimuth, PageUp/PageDown change spotlight elevation, +/- or wheel changes camera distance. Earth mode: arrows move the light, Home/End pan the camera, +/- or wheel adjusts distance. Esc exits.

## Immersive Earth / Logo and GPU rendering acceptance (28 November 2026)

The original custom SDL2/OpenGL UI now has a persistent **three-line menu**
in the upper-right. Click it to hide or restore the large original scene
controls **and** the separately windowed Win32 Mesa backend controls.
The menu itself remains visible while the Earth or logo animation fills
the SDL viewport. Current mode, camera and spotlight settings survive
hiding/showing the HUD. The native Mesa comboboxes are docked below the
menu, not over it.

Keyboard shortcuts: **F1** About, **F11** fullscreen, **F9**
VSync toggle, **F8** hardware render scale and **Esc** quit.
For D3D12 and Zink only, F8 cycles 100%, 150%, 200%.
This changes the actual OpenGL scene framebuffer before downsampling,
not just SDL presentation size. Offscreen width/height are capped at
4096 pixels each. The HUD renders separately at native resolution.
Softpipe remains at native resolution without supersampling.

The scene's mouse wheel zoom is suppressed while the pointer is
inside the menu or a visible control area. No new mouse-drag orbit
behavior is claimed; the original scene-specific keyboard controls
remain authoritative.

The updated source uses the existing managed SDL2, GLEW, SOIL2 and
Mesa OpenGL libraries with an in-project RAII color/depth FBO.
No Dear ImGui, system OpenGL library or undocumented runtime is added.

After synchronizing `main`, from the tests repository root:

~~~bat
cmake -S opengl-sdl2-earth -B ../build/Test/opengl-sdl2-earth/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/opengl-sdl2-earth/Release
cmake --build ../build/Test/opengl-sdl2-earth/Release/cmake --parallel 4
ctest --test-dir ../build/Test/opengl-sdl2-earth/Release/cmake --output-on-failure
cmake --install ../build/Test/opengl-sdl2-earth/Release/cmake
..\build\Test\opengl-sdl2-earth\Release\OpenGLSDL2EarthDemo.exe --mesa-backend=d3d12 --mesa-adapter=nvidia
~~~

The program has no specific native CTest declared in its CMake
configuration; a successful CTest command with **zero tests**
is not a functional validation. Operator acceptance must inspect
all three scenes (Logo, Earth Day, Earth Night), all five
installed graphics assets, the toggle with controls opened/closed,
F8 100/150/200% output, F11 resizing, window-close behavior and
real GL renderer evidence. Compare GPU timings only at matched
render resolutions and driver settings.

**[not verified]** Native BCC64X compilation, high-resolution FBO,
actual image output and GUI interaction remain pending.
