# WinRT Observatory — Build, install and acceptance

Run all commands from `D:/local/embarcadero/test_v3/tests`:

```bat
cmake -S graphics/winrt-observatory -B ../build/Test/winrt-observatory/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/winrt-observatory/Release
```

Build the configured targets.

```bat
cmake --build ../build/Test/winrt-observatory/Release/cmake --parallel 4
```

Run the selected CTest checks and report failures.

```bat
ctest --test-dir ../build/Test/winrt-observatory/Release/cmake --output-on-failure
```

Install the executables and their managed runtime dependencies.

```bat
cmake --install ../build/Test/winrt-observatory/Release/cmake
```

Start the application.

```bat
..\build\Test\winrt-observatory\Release\winrt-observatory.exe
```

Run the command-line verification.

```bat
..\build\Test\winrt-observatory\Release\winrt-observatory-cli.exe --verify
```

The GUI shows live COM/WinRT metadata. Press **F5** to repeat all probes. Inspect a chosen class in the
editable ComboBox, press HSTRING for the length-aware string roundtrip,
or use Copy report to copy actual runtime results. F1 shows help.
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

## Completion acceptance (29 November 2026)

The GUI and CLI now have separate compile-time entry behavior and
link the native Windows common-controls library `comctl32`.
Run the configure step after syncing main, because target compile
definitions and link dependencies changed. Verify the GUI window
actually opens rather than immediately exiting through the CLI
entry point. Confirm the ListView, detail editor, dropdown, status
bar, HSTRING button, copy operation, F1 and F5.

**[not verified]** The native BCC64X build and actual Windows Runtime
class activations are pending user-side runs. Do not mark the showcase
PASS from code review alone.
