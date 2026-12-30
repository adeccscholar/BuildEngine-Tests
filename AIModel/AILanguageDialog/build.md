# Build

From the tests root after bootstrap.

```bat
cmake -S AIModel/AILanguageDialog -B ../build/Test/AIModel/AILanguageDialog/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AILanguageDialog/Release/cmake && cmake --install ../build/Test/AIModel/AILanguageDialog/Release/cmake --prefix ../build/Test/AIModel/Release
```

Debug:

```bat
cmake -S AIModel/AILanguageDialog -B ../build/Test/AIModel/AILanguageDialog/Debug/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILDENGINE_CONFIGURATION=Debug -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Debug && cmake --build ../build/Test/AIModel/AILanguageDialog/Debug/cmake && cmake --install ../build/Test/AIModel/AILanguageDialog/Debug/cmake --prefix ../build/Test/AIModel/Debug
```
