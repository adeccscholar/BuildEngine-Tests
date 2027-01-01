# QwenVoice native qualification

Local AIModel DLL, not a global BuildEngine library package. Pinned upstream
ServeurpersoCom/qwentts.cpp f7e9ad57e01b2fb6a3f55785d683e09a19cc0153 (MIT).
Only the three upstream shared-library translation units are compiled.
Managed GGML 1.3.0 is linked dynamically; no upstream GGML submodule,
static core, Python, HTTP server or conversion tools are built.

The six supplied GGUF reports show maximum tensor names of 34 bytes for
the talkers and 40 for the codec. Keep the existing 64-byte GGML ABI.
Base speaker embeddings are model-specific (1024/2048 dimensions).
No runtime qualification is implied by these metadata results.

From BuildEngine-Tests, using the existing bootstrap and BCC64X environment:

```bat
git clone --no-recurse-submodules https://github.com/ServeurpersoCom/qwentts.cpp.git ../qwentts.cpp
git -C ../qwentts.cpp checkout --detach f7e9ad57e01b2fb6a3f55785d683e09a19cc0153
cmake -P bootstrap/Bootstrap.cmake
cmake -S AIModel/QwenVoice -B ../build/Test/AIModel/QwenVoice/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release -DQWEN_SOURCE_DIR=%CD%/../qwentts.cpp
cmake --build ../build/Test/AIModel/QwenVoice/Release/cmake
ctest --test-dir ../build/Test/AIModel/QwenVoice/Release/cmake --output-on-failure
cmake --install ../build/Test/AIModel/QwenVoice/Release/cmake
```

Repeat with Debug in all configuration and output paths. The upstream ABI
probe is compiled as C++ here, not as a separate C compiler qualification.
The native compile/link, PE staging and ABI probe must pass before model
loading, CPU/Vulkan synthesis and voice-reference persistence are qualified.
No existing package or model runtime status is changed.
