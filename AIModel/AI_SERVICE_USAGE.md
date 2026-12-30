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

## Inference parameters and mathematical foundations

### Temperature and token selection

At each autoregressive generation step the model produces logits $z_i$ for candidate tokens. For positive temperature $T$, the temperature-scaled softmax is

$
p_i(T)=\frac{\exp(z_i/T)}{\sum_j \exp(z_j/T)},\qquad T>0.
$

A numerically stable equivalent subtracts $m=\max_j z_j$ before exponentiation:

$
p_i(T)=\frac{\exp((z_i-m)/T)}{\sum_j\exp((z_j-m)/T)}.
$

This describes temperature scaling in isolation, before considering candidate filtering. Lower temperature concentrates probability on higher logits; higher temperature flattens the distribution. At $T=1$ the logits are unchanged by temperature scaling. At $T=0$ the service uses greedy selection rather than evaluating the singular softmax expression:

$
i^*=\operatorname*{arg\,max}_i z_i.
$

For illustration, logits $3.5,2.7,2.1,1.3,0.5$ give the following approximate probabilities (synthetic example, no measured model data):

| Temperature | Token 1 | Token 2 | Token 3 | Token 4 | Token 5 |
|---:|---:|---:|---:|---:|---:|
| 0 (greedy) | 100% | 0% | 0% | 0% | 0% |
| 0.5 | 78.3% | 15.8% | 4.8% | 1.0% | 0.2% |
| 1.0 | 53.9% | 24.2% | 13.3% | 6.0% | 2.7% |

Low temperature does not guarantee factual correctness or bitwise reproducibility across hardware and runtime configurations.

### Sampling controls

| Parameter | Meaning | Current default / range |
|---|---|---|
| temperature | Logit scaling; zero selects greedy decoding | 0; 0–2 |
| max_tokens | Maximum number of newly generated tokens | Dialog: 512; 1–1024 |
| top_k | Retain at most the K highest-ranked candidates | 40; 1–10000 |
| top_p | Nucleus sampling, retaining candidates up to cumulative probability threshold | 0.95; (0,1] |
| seed | Pseudorandom generator initialization | 42; unsigned 32-bit |

For sorted probabilities $p_{(1)}\geq p_{(2)}\geq\cdots$, nucleus sampling selects the smallest prefix satisfying

$
k_p=\min\left\{k:\sum_{i=1}^{k}p_{(i)}\geq p\right\}.
$

The retained probabilities are renormalized before sampling. The actual distribution depends on the sampler chain and its order. Greedy decoding does not use stochastic sampling controls. The dialog currently exposes temperature and max_tokens; other controls are available through HTTP.

### Token budget and context

Tokens are model-specific tokenizer units, not fixed words or characters. Generation can end before the requested limit when an end-of-generation token is encountered. The current service context capacity is 4096 tokens:

$
N_{\mathrm{prompt}}+N_{\mathrm{max\_tokens}}\leq4096.
$

The prompt includes the system prompt, conversation history and chat-template tokens. The service validates the requested budget. Thinking tokens also consume generated-token budget. For Qwen3, /no_think is a model-specific prompt directive, not a guaranteed service-level switch. A response may exhaust its budget before the final answer appears.

### Performance

For generation throughput $r$ and generated token count $N$,

$
t_{\mathrm{gen}}\approx\frac{N}{r}.
$

An estimate of total latency is prompt processing plus generation and overhead. When using time to first token (TTFT), avoid counting the first token twice:

$
t_{\mathrm{total}}\approx t_{\mathrm{TTFT}}+\frac{\max(0,N-1)}{r}.
$

At an illustrative throughput of 83.2 tokens/s and TTFT of 2.48 s (based on a previous Qwen3-4B NVIDIA RTX 4000 Ada run), the estimates are:

| Generated tokens | Generation estimate | Total estimate |
|---:|---:|---:|
| 128 | 1.54 s | 4.01 s |
| 256 | 3.08 s | 5.54 s |
| 512 | 6.15 s | 8.62 s |
| 1024 | 12.31 s | 14.78 s |

These are extrapolations, not benchmark guarantees. Prompt length, device, model, context and sampling affect actual latency.

### Suggested starting points

| Use case | Temperature | Max tokens |
|---|---:|---:|
| Classification | 0 | 64–128 |
| Structured extraction | 0 | 256–512 |
| VideoDubb technical translation | 0.1 | 512–1024 |
| C++ technical questions | 0.2 | 1024 |
| General dialogue | 0.7 | 1024 |
| Creative writing | 0.9 | 1024 |

These are experimental starting points, not qualified presets. Compare outputs on fixed prompts and record model revision, device, parameters, token counts, finish reason and timing metrics. Future dialog extensions include additional sampling controls and context-budget display.

### Reproducible request examples

Run these commands in Windows cmd.exe against the running service. Compare the same prompt at different temperatures; the examples do not assert any particular generated answer.

```bat
curl -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"user\",\"content\":\"Explain RAII in three paragraphs. /no_think\"}],\"temperature\":0,\"max_tokens\":512}" http://127.0.0.1:18081/v1/chat
curl -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"user\",\"content\":\"Explain RAII in three paragraphs. /no_think\"}],\"temperature\":0.7,\"top_k\":40,\"top_p\":0.95,\"seed\":42,\"max_tokens\":512}" http://127.0.0.1:18081/v1/chat
curl -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"user\",\"content\":\"Explain RAII in three paragraphs. /think\"}],\"temperature\":0.2,\"max_tokens\":1024}" http://127.0.0.1:18081/v1/chat
curl -H "Content-Type: application/json" -d "{\"messages\":[{\"role\":\"system\",\"content\":\"Translate technical German to English. Preserve paragraphs.\"},{\"role\":\"user\",\"content\":\"RAII bindet Ressourcen an die Lebensdauer von Objekten. /no_think\"}],\"temperature\":0.1,\"max_tokens\":256}" http://127.0.0.1:18081/v1/chat
```

Repeat the first request with max_tokens 64, 128 and 1024. Compare finish_reason, generated_tokens and latency. To test formatting, request paragraphs, a numbered list and a fenced C++ code example. JSON escapes line breaks on the wire; after parsing, the content contains actual newline characters if the model generated them. Word wrapping is visual only; Markdown is displayed as plain text.

## Dialog

Start service first, then AILanguageDialog. Enter a loopback URL, system prompt, temperature, maximum tokens and arbitrary request. Send retains successful conversation turns; Clear Output clears only the visible transcript; New Conversation clears both transcript and history. Thinking (Qwen3) defaults to checked and appends /think or /no_think to the current user request. This is a prompt directive, not a universal model control. The display normalizes line endings to CRLF and wraps long lines without modifying stored response text. The current GUI displays completed responses and metrics; streaming GUI and explicit cancellation are future work. HTTP transfer timeout 300 seconds. Closing cancels the client transfer only.

## Qualification

Composer and Manager standalone builds were confirmed by the operator. New shared deployment and dialog require native build and runtime tests. Verify DLL closure, model integrity, health, direct requests, conversation history and repeated install. No model files are redistributed.

## Formatted Markdown dialog

The dialog uses the existing docu-server MarkdownRenderer and shared HTML page, managed cmark-gfm DLLs, and the same bootstrap-prepared Highlight.js, Mermaid and MathJax assets. Install copies them to AIModelWeb beside the executable. TEdgeBrowser requires the Microsoft Edge WebView2 Runtime on the target machine. Formatted Markdown is enabled by default; uncheck it for the original transcript. The service and stored conversation history are unchanged. Generated raw HTML is disabled by cmark; generated link/image destinations are disabled, Mermaid uses strict mode, and a restrictive CSP blocks network connections and frames. Temporary local HTML is removed on normal shutdown. Native compilation, WebView2 behavior and security regression tests remain required.

The shared renderer links the managed cmark-gfm import libraries directly. Both DLLs are now ordinary PE imports and are staged by the existing runtime closure; no manual symbol resolution is used.
