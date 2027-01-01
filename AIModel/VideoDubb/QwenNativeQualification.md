# Native Qwen3-TTS qualification

Status: source inspection, not build-qualified.

## Pinned candidates

- ServeurpersoCom/qwentts.cpp: f7e9ad57e01b2fb6a3f55785d683e09a19cc0153 (MIT); ggml submodule 9b044a1dabb929ba14444fab3fdff5ddebe067ee.
- predict-woo/qwen3-tts.cpp: 134251fbf573036f4aebb0a2283a4fbfe7c31633 (MIT); upstream ggml submodule 24f8510f410bf5fa8b242aeef7c6143c167b7c86.
- Managed dependency: ggml 1.3.0, CPU/Vulkan, shared Win64x BCC64X, Release/Debug. No changes to existing packages.

## Findings

Prefer the first candidate for its public C ABI 6 (minimum 5), explicit device selection, all three synthesis modes, precomputed speaker embeddings and RVQ reference codes, streaming, cooperative cancellation and internal max_batch scheduling. The second candidate has a narrower C API and hard-coded model-directory filenames documented in its header.

The first candidate's CMake builds a bundled GGML source tree, static qwen-core and yyjson, CLI/server/test targets, and optional shared qwen. A managed library-only overlay should instead build qwen.cpp, pipeline-tts.cpp and pipeline-codec.cpp as one shared target with QWEN_BUILD, managed GGML imports and generated version metadata. No bundled GGML, HTTP server or static libraries. Do not claim compatibility until tested.

GGML v1.3.0 exposes ggml_col2im_1d; the candidate causal-trans-conv.h uses it. dac-decoder-v2.h implements SnakeBeta using primitive operations. Full API/operation and Vulkan graph support still require qualification.

Blocking ABI issue: candidate CMake defines GGML_MAX_NAME=128 globally, while managed ggml.h defaults to 64 and embeds name in ggml_tensor. Do not compile a consumer with a different layout. Inspect actual GGUF tensor names and implement a collision-free mapping if required; fail closed until qualified. Do not replace managed GGML.

## Voice API

qt_init_default_params, qt_init, qt_free, qt_model_type, qt_n_speakers, qt_speaker_name, qt_extract_voice_ref, qt_voice_ref_free, qt_tts_default_params, qt_synthesize, qt_audio_free, qt_num_codebooks. Source: src/qwen.h at pinned revision.

Persist speaker embedding float32 and RVQ int32 matrix [codebooks, ref_T] with reference transcript, source identity, model and codec hashes, ABI revision, dimensions, and consent. Use 24 kHz mono float32 reference PCM. Base accepts reference conditioning but rejects instruct; CustomVoice accepts named speaker; VoiceDesign requires instruction. No explicit F0 curve input. Separate diarization embeddings from synthesis embeddings. Unknown speaker IDs remain local until confirmed. Do not synthesize overlapping speakers from mixed references.

## Qualification gates

1. Inspect actual GGUF tensor names, shapes, metadata and checksums for all five talkers and common codec; pin artifacts via AIModelComposer. No guessed hashes.
2. Compare full used GGML API and graph operations against managed headers and CPU/Vulkan support; resolve name ABI without changing existing libraries.
3. Build DLL and consumer ABI smoke in Release/Debug using BCC64X only; verify dependency closure, exports, version and layout.
4. Model smoke for 0.6B/1.7B Base, 0.6B/1.7B CustomVoice, 1.7B VoiceDesign; German and English; CPU and explicit Vulkan device.
5. Extract, persist, reload voice reference; compare fixed-seed synthesis; test two speakers, cancellation, bounded batch, thermal protection, and interrupted segment restart.
6. Qualify diarization separately (sherpa-onnx and ONNX Runtime candidates); evaluate speaker assignment and overlap. Then integrate into VideoDubb and AIServiceManager.

No native compilation, model downloads, catalog changes or runtime qualification performed in this step.
