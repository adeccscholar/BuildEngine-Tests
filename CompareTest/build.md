# Build — CompareTest

Run from the BuildEngine-Tests root in the RAD Studio 13 Developer Command Prompt:

```bat
cmake -P bootstrap/Bootstrap.cmake
```

```bat
cmake -S CompareTest -B ../build/Test/CompareTest/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/CompareTest/Release
```

```bat
cmake --build ../build/Test/CompareTest/Release/cmake
```

```bat
cmake --install ../build/Test/CompareTest/Release/cmake
```

```bat
ctest --test-dir ../build/Test/CompareTest/Release/cmake --output-on-failure
```

Use independent Debug paths and switch both configuration settings to Debug. Ensure the BuildEngine package catalog and DLL staging are available; CTest may report zero tests when only an interactive viewer is defined.

## Independent block reader comparison

The existing compare-test and compare-tune paths remain unchanged.
The new compare-read-blocks executable compares Reading with a block-based reader
using the same CP1252 bytes and the same TDataNew conversion methods.
It checks each record in original order and reports separate phase timings.
The historical reader requires a final LF; the new line abstraction supports both forms.

```bat
git submodule update --init --recursive
cmake --build ../build/Test/CompareTest/Release/cmake --target buildengine-stage-compare-read-blocks
cmake --install ../build/Test/CompareTest/Release/cmake
..\build\Test\CompareTest\Release\compare-read-blocks.exe D:\Test\berlin_infos.dat
```

The initial timings are single observations, with a warmed filesystem cache
after a preflight read. No speedup is claimed before measurement. The test
keeps both result vectors alive for exact equality checking.
