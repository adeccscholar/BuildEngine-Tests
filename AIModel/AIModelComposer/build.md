# Build

From the tests repository after bootstrap.

```bat
cmake -S AIModel/AIModelComposer -B ../build/Test/AIModel/AIModelComposer/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AIModelComposer/Release/cmake && cmake --install ../build/Test/AIModel/AIModelComposer/Release/cmake --prefix ../build/Test/AIModel/Release
```

For Debug replace Release consistently. AIModels.xml is copied during build and install. 
