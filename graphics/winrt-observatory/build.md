# WinRT Observatory — Build, install and acceptance

Run all commands from `D:/local/embarcadero/test_v3/tests`:

```bat
cmake -S graphics/winrt-observatory -B ../build/Test/winrt-observatory/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/winrt-observatory/Release
cmake --build ../build/Test/winrt-observatory/Release/cmake --parallel 4
ctest --test-dir ../build/Test/winrt-observatory/Release/cmake --output-on-failure
cmake --install ../build/Test/winrt-observatory/Release/cmake
..\build\Test\winrt-observatory\Release\winrt-observatory.exe
..\build\Test\winrt-observatory\Release\winrt-observatory-cli.exe --verify
```

The GUI shows live COM/WinRT metadata. Press **R** to repeat probes.
The CLI is the headless test and prints unambiguous failure information.

Package roots are resolved exclusively through the active BuildEngine XML.
No Visual Studio, Windows Kits fallback, NuGet, Python glue, ATL or WRL is
allowed. BCC64X dynamic runtime DLLs are staged by the existing isolated
PE-import closure.

A native PASS requires the three class activations to succeed on the
target Windows host and the CLI process to return zero. A successful
compile alone does not certify WinRT behavior. No Windows Runtime
capability or packaged-application identity is assumed.

**[not verified]** Build, CTest, GUI and server acceptance are pending.
