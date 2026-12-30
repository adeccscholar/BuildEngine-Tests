# Local AI service usage

## Architecture

Composer installs and verifies pinned model artifacts; Manager lists models and runs composer jobs; LanguageService owns model and context and serves loopback HTTP; LanguageDialog is an independent VCL HTTP client. No internal BuildEngine DLLs. Manager service start remains disabled. No remote exposure, authentication, TLS, concurrent inference or graceful shutdown API yet.

## Build and install

Run from the tests root in the BCC64X environment.

```bat
git pull --ff-only
cmake -P bootstrap/Bootstrap.cmake
cmake -S AIModel/AIModelComposer -B ../build/Test/AIModel/AIModelComposer/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AIModelComposer/Release/cmake && cmake --install ../build/Test/AIModel/AIModelComposer/Release/cmake --prefix ../build/Test/AIModel/Release
cmake -S AIModel/AIServiceManager -B ../build/Test/AIModel/AIServiceManager/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AIServiceManager/Release/cmake && cmake --install ../build/Test/AIModel/AIServiceManager/Release/cmake --prefix ../build/Test/AIModel/Release
cmake -S AIModel/AILanguageService -B ../build/Test/AIModel/AILanguageService/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AILanguageService/Release/cmake && cmake --install ../build/Test/AIModel/AILanguageService/Release/cmake --prefix ../build/Test/AIModel/Release
cmake -S AIModel/AILanguageDialog -B ../build/Test/AIModel/AILanguageDialog/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release && cmake --build ../build/Test/AIModel/AILanguageDialog/Release/cmake && cmake --install ../build/Test/AIModel/AILanguageDialog/Release/cmake --prefix ../build/Test/AIModel/Release
```

All executables and managed runtime closures install into ../build/Test/AIModel/Release. Debug uses Debug consistently. Never mix runtime configurations. Each install copies the central AIModels.xml; edit the source or set AI_CONFIG_FILE explicitly before building. Stop running executables before replacing DLLs. Shared deployment must be qualified for DLL name/version collisions.

## Direct calls

```bat
cd /d D:\local\embarcadero\test_v3\build\Test\AIModel\Release
AIModelComposer.exe list
AIModelComposer.exe install qwen3-4b-q4-k-m
AIModelComposer.exe verify qwen3-4b-q4-k-m
AIServiceManager.exe
AILanguageService.exe --list-devices
AILanguageService.exe "D:\local\AIModels\qwen3-4b-q4-k-m\a9a60d009fa7ff9606305047c2bf77ac25dbec49\Qwen3-4B-Q4_K_M.gguf" 18081 999 Vulkan1
```

Use a second console for the client and HTTP calls. Device names are machine-specific; use 0 layers and omit the device for CPU. Stop the service from its console; no shutdown endpoint yet.

```bat
AILanguageDialog.exe
curl http://127.0.0.1:18081/health
curl -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"user\",\"content\":\"Explain RAII. /no_think\"}],\"max_tokens\":512}" http://127.0.0.1:18081/v1/chat
curl -N -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"user\",\"content\":\"Explain RAII. /no_think\"}],\"max_tokens\":512}" http://127.0.0.1:18081/v1/chat/stream
```

## API

GET /health returns ready when the service can handle a request. POST /v1/chat accepts messages (system/user/assistant), max_tokens 1–1024, temperature 0–2, top_p (0,1], top_k 1–10000, seed. Context budget 4096 tokens including output. Responses contain content, finish_reason and metrics. POST /v1/chat/stream emits SSE delta events, then done with full result, or error. Append deltas, do not append done content again. The service is sequential; health can wait behind generation. Clients supply history on each request. /no_think is a model-specific prompt directive, not a guaranteed API setting.

## Dialog

Start service first, then AILanguageDialog. Enter a loopback URL, system prompt, temperature, maximum tokens and arbitrary request. Send retains successful conversation turns; Clear resets them. The current GUI displays completed responses and metrics; streaming GUI and explicit cancellation are future work. HTTP transfer timeout 300 seconds. Closing cancels the client transfer only.

## Qualification

Composer and Manager standalone builds were confirmed by the operator. New shared deployment and dialog require native build and runtime tests. Verify DLL closure, model integrity, health, direct requests, conversation history and repeated install. No model files are redistributed.
