# Native voice service

AIVoiceService consumes the qualified BuildEngine qwentts.cpp f7e9ad57 package and its exact managed dependency closure. No local upstream checkout, DLL build or duplicate ABI probe is required. The package's Release and Debug consumer gates belong to BuildEngine-Admin.

From BuildEngine-Tests:

```bat
cmake -P bootstrap/Bootstrap.cmake
cmake -S AIModel/QwenVoice -B ../build/Test/AIModel/QwenVoice/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release
cmake --build ../build/Test/AIModel/QwenVoice/Release/cmake
cmake --install ../build/Test/AIModel/QwenVoice/Release/cmake
```

Repeat for Debug. Use a fresh CMake build directory when migrating from the former local DLL build. The native voice service accepts the talker GGUF, codec GGUF and device arguments. Model synthesis, persistent speaker profiles and VideoDubb production integration remain separate qualification steps.
