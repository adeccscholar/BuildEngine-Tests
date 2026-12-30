# Build and run

From BuildEngine-Tests:

```bat
cmake -P bootstrap/Bootstrap.cmake
cmake -S AIModel/VideoDubb -B ../build/Test/AIModel/VideoDubb/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/VideoDubb/Release/cmake && cmake --install ../build/Test/AIModel/VideoDubb/Release/cmake
```

For Debug replace every Release with Debug. From the install directory:

```bat
VideoDubb.exe inspect "D:\Videos\lecture.mp4"
```

JSON is written to stdout; diagnostics to stderr. Exit 0 success, 1 failure, 2 usage error. No private media belongs in Git.
