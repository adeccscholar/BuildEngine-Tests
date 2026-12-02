# Build — PDFium SDL2 viewer and regression tests

Run from `D:\local\embarcadero\test_v3\tests` (the BuildEngine-Tests checkout)
in the RAD Studio 13 BCC64X developer command prompt. The build uses the
active catalog versions of PDFium, SDL2 and Skia (currently 2025.11.19, 2.32.10 and 153);
no third-party library sources are rebuilt here.

All commands below are **single physical cmd.exe lines**. CMake uses separate
Debug and Release binary directories. When first setting up the checkout,
run:

```bat
cmake -P bootstrap/Bootstrap.cmake
```

## Configure, build, verify, install and launch

The normal installation includes the viewer and both headless regression executables.

### Release

Configure the Release build using the managed BCC64X toolchain.

```bat
cmake -S pdfium/SDL2 -B ../build/Test/pdfium-SDL2/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/pdfium-SDL2/Release
```

Build all three executables and stage their exact runtime closures and required data.

```bat
cmake --build ../build/Test/pdfium-SDL2/Release/cmake --parallel 4
```

Run the headless regression tests.

```bat
ctest --test-dir ../build/Test/pdfium-SDL2/Release/cmake --output-on-failure
```

Install all executables, their managed runtime DLLs and the matching Skia ICU data.

```bat
cmake --install ../build/Test/pdfium-SDL2/Release/cmake
```

Launch the installed graphical viewer.

```bat
..\build\Test\pdfium-SDL2\Release\pdfium-sdl2-viewer.exe
```

### Debug

Configure the Debug build using the managed BCC64X toolchain.

```bat
cmake -S pdfium/SDL2 -B ../build/Test/pdfium-SDL2/Debug/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILDENGINE_CONFIGURATION=Debug -DCMAKE_INSTALL_PREFIX=../build/Test/pdfium-SDL2/Debug
```

Build all three executables and stage their exact runtime closures and required data.

```bat
cmake --build ../build/Test/pdfium-SDL2/Debug/cmake --parallel 4
```

Run the headless regression tests.

```bat
ctest --test-dir ../build/Test/pdfium-SDL2/Debug/cmake --output-on-failure
```

Install all executables, their managed runtime DLLs and the matching Skia ICU data.

```bat
cmake --install ../build/Test/pdfium-SDL2/Debug/cmake
```

Launch the installed graphical viewer.

```bat
..\build\Test\pdfium-SDL2\Debug\pdfium-sdl2-viewer.exe
```

The viewer starts with an empty SDL window. Choose **Open PDF** or press
**Ctrl+O** to select a document using the native Windows file picker.
It supports previous/next page, direct page selection, zoom, wheel scrolling
and mouse drag/pan. PDFium renders the page and SDL2 presents the pixels.
The application has no VCL dependency.

## Optional viewer-only development build

The dedicated target builds only the viewer and stages its runtime DLLs and
matching Skia ICU data. It does not build the two headless executables.
Use the isolated build-tree executable for this quick check. A full build
is required before the normal project-wide installation.

Build the Release viewer only.

```bat
cmake --build ../build/Test/pdfium-SDL2/Release/cmake --target buildengine-stage-data-pdfium-sdl2-viewer
```

Launch the isolated Release viewer.

```bat
..\build\Test\pdfium-SDL2\Release\cmake\runtime\pdfium-sdl2-viewer\pdfium-sdl2-viewer.exe
```

Build the Debug viewer only.

```bat
cmake --build ../build/Test/pdfium-SDL2/Debug/cmake --target buildengine-stage-data-pdfium-sdl2-viewer
```

Launch the isolated Debug viewer.

```bat
..\build\Test\pdfium-SDL2\Debug\cmake\runtime\pdfium-sdl2-viewer\pdfium-sdl2-viewer.exe
```

Each executable is isolated under
`../build/Test/pdfium-SDL2/<configuration>/cmake/runtime/<target>/`.
The complete transitive package search roots are resolved from the active XML catalog. Runtime libraries are selected from those exact roots through
the recursive PE import closure, with DLL collision and missing-dependency
checks retained. For the graphical viewer and PDFium C API test,
`icudtl.dat` comes from the matching Skia 153 Debug/Release package.
The navigation regression does not stage PDFium, Skia or SDL2.

**Verification status:** the project wiring and commands are source-reviewed;
native Windows BCC64X viewer execution and CTest results remain
**[not verified]** until the tests run locally.

## Application execution and operation

**pdfium-sdl2-viewer:** Native PDFium + SDL2 PDF viewer with page selection, zoom, viewport scrolling and Windows file selection.

```bat
..\build\Test\pdfium-SDL2\Release\pdfium-sdl2-viewer.exe
```

**pdfium-c-api-test:** Headless PDFium C API and rasterization checks.

```bat
ctest --test-dir ../build/Test/pdfium-SDL2/Release/cmake --output-on-failure
```

**pdfium-page-scroll-test:** Headless deterministic PDF page scrolling and bounds regression.

```bat
ctest --test-dir ../build/Test/pdfium-SDL2/Release/cmake --output-on-failure
```

### Controls and verification boundaries

OPEN or Ctrl+O selects a PDF. PREV/NEXT, page number entry/GO, Left/Right, PageUp/PageDown and Home/End navigate according to scroll boundaries. +/- and Ctrl+wheel zoom (50–600% of fit); Ctrl+0 restores fit. Drag to pan, Shift+wheel pans horizontally, and Esc cancels editing or exits. The API and scrolling tests run separately without a GUI.
