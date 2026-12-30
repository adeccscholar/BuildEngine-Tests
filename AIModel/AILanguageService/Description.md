# AI Language Service

Native C++23 showcase of local language-model inference using the installed llama.cpp and ggml DLLs, with Boost.Beast HTTP and JSON. The service loads one GGUF model per process, creates a fresh context per request, applies the model's chat template and generates text using greedy sampling. Client-supplied messages preserve conversation history without server-side session state.

The initial source is copied unchanged from BuildEngine commit 61db28cf704c4e500062abfed65975af5c0b42fe. This is an independent consumer showcase, not a replacement of the manager project. No model weights are distributed. See [build instructions](build.md).

## Run and qualify

```bat
..\build\Test\AIModel\AILanguageService\Release\AILanguageService.exe "D:\local\AIModels\qwen3-4b-q4-k-m\a9a60d009fa7ff9606305047c2bf77ac25dbec49\Qwen3-4B-Q4_K_M.gguf" 18081 0
curl http://127.0.0.1:18081/health
curl -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"user\",\"content\":\"Explain RAII.\"}],\"max_tokens\":128}" http://127.0.0.1:18081/v1/chat
```

Use a separate port for the 8B model. Zero GPU layers requests CPU; GPU offload must be verified using backend diagnostics. Record actual output, model SHA256, configuration, load time and generation throughput. No native build or inference pass is asserted. No automated CTest is registered yet because model availability is external.

Loopback only; synchronous requests, no authentication, streaming, request timeout or graceful shutdown yet. Context 4096 tokens, maximum generated tokens 1024. Narrow argv currently requires an ASCII-compatible model path. Stop the process manually or via the existing managed process runner. Do not expose this service to the network.

## Device selection and diagnostics

Run `AILanguageService.exe --list-devices` to enumerate registered ggml devices, backend names, descriptions and free/total memory in MiB. The optional fourth argument after model, port and GPU layers selects an exact GPU device name. Zero layers requests CPU reference mode; positive layers without a device retain automatic selection. For explicit GPU selection use the enumerated name, not a presumed Vulkan index. The service logs requested placement, model load time, prompt token count, prompt decode time, generation progress every 16 tokens, generation throughput and total inference time. Requested placement is not proof of actual tensor placement; inspect llama.cpp backend diagnostics as well. The operator demonstrated successful native text generation before this extension. The new device selection and metrics still require native qualification. Compare identical model, prompt and token budget on CPU, Intel Vulkan and NVIDIA Vulkan separately.

## Native baseline and next API revision

Operator-reported NVIDIA Vulkan1 run: 512 generated tokens, 79.4921 tokens/s, 11.8791 seconds total, HTTP 200; Vulkan1 compute buffer 320.7656 MiB. Full tensor placement was not established by this excerpt. This measurement predates context reuse.

The context is initialized before readiness and its memory cleared for each independent request. POST /v1/chat returns content, finish_reason and metrics. Optional sampling fields: temperature (default 0, greedy), top_k (40), top_p (0.95), seed (42). POST /v1/chat/stream uses HTTP chunked SSE with cumulative snapshot events, done (full response and metrics), or error events. Snapshots are cumulative, not deltas; clients replace displayed content. The stream is still synchronous and only one request is handled at a time. No concurrent health, explicit cancellation or native qualification of this revision yet. Qwen3 /no_think remains a prompt directive. Compare repeated requests against the baseline. Use curl -N for streaming.

### Incremental SSE

`delta` events contain only newly generated UTF-8 text. Incomplete UTF-8 sequences are buffered until complete; `done` retains the full response and metrics. Clients append deltas, not snapshots. Native qualification pending. Concurrent status, cancellation and graceful shutdown remain open.
