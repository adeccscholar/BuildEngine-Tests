# Build — ProjectionTest

From the BuildEngine-Tests checkout in the RAD Studio developer command prompt:

```bat
git submodule update --init --recursive
cmake -P bootstrap/Bootstrap.cmake
cmake -S ProjectionTest -B ../build/Test/ProjectionTest/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/ProjectionTest/Release
cmake --build ../build/Test/ProjectionTest/Release/cmake
ctest --test-dir ../build/Test/ProjectionTest/Release/cmake --output-on-failure
cmake --install ../build/Test/ProjectionTest/Release/cmake
```

For Debug replace Release consistently with Debug. Run the installed executable with:

```bat
..\build\Test\ProjectionTest\Release\adecc_projection_test.exe
```

No database connection is needed. A nonzero exit indicates a failed regression.
