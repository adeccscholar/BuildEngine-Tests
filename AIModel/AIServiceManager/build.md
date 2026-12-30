# Build

From the tests repository after bootstrap.

```bat
cmake -S AIModel/AIServiceManager -B ../build/Test/AIModel/AIServiceManager/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/AIServiceManager/Release && cmake --build ../build/Test/AIModel/AIServiceManager/Release/cmake && cmake --install ../build/Test/AIModel/AIServiceManager/Release/cmake
```

For Debug replace Release consistently. AIModels.xml is copied during build and install. Place the installed composer executable and its runtime closure beside the manager before using install/verify.
