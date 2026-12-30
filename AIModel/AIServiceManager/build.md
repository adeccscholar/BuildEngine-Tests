# Build

From the tests repository after bootstrap. Set the two explicit BuildEngine paths to the matching local checkout and binaries.

```bat
cmake -S AIModel/AIServiceManager -B ../build/Test/AIModel/AIServiceManager/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DAI_BUILDENGINE_COMMON_SOURCE=D:/Projekte/GitHub/BuildEngine_Root/BuildEngine-Common -DAI_BUILDENGINE_BINARY_DIR=D:/Projekte/GitHub/BuildEngine_Root/Win64x/Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/AIServiceManager/Release && cmake --build ../build/Test/AIModel/AIServiceManager/Release/cmake && cmake --install ../build/Test/AIModel/AIServiceManager/Release/cmake
```

For Debug replace Release consistently. AIModels.xml is copied during build and install. Deploy matching transitive DLLs from the existing BuildEngine installation. Place the installed composer executable and its runtime closure beside the manager before using install/verify.
