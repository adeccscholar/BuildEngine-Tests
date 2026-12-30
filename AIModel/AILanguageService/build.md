# Build AILanguageService

From the tests checkout in the RAD Studio developer shell, run `cmake -P bootstrap/Bootstrap.cmake` first.

## Release

```bat
cmake -S AIModel/AILanguageService -B ../build/Test/AIModel/AILanguageService/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AILanguageService/Release/cmake && cmake --install ../build/Test/AIModel/AILanguageService/Release/cmake --prefix ../build/Test/AIModel/Release
```

## Debug

```bat
cmake -S AIModel/AILanguageService -B ../build/Test/AIModel/AILanguageService/Debug/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILDENGINE_CONFIGURATION=Debug -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Debug && cmake --build ../build/Test/AIModel/AILanguageService/Debug/cmake && cmake --install ../build/Test/AIModel/AILanguageService/Debug/cmake --prefix ../build/Test/AIModel/Debug
```

Only installed managed packages are used. No model download or library build is triggered. Native verification pending.
