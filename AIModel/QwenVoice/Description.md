# Native Qwen3-TTS voice qualification and speaker profiles

Native C++23, BCC64X, dynamic DLLs; managed `qwentts.cpp@f7e9ad57` and `ffmpeg@8.1.4`, without Python or external transcoding commands. Uses the independent BuildEngine model catalog and SHA-256 integrity verification by `AIModelComposer`. The catalog remains **runtime=blocked** until a native real-model test passes.

## Download and verify the managed GGUF model pair

From the shared AIModel Release installation directory:

```bat
AIModelComposer.exe list
AIModelComposer.exe install qwen3-tts-0.6b-base-q8-0
AIModelComposer.exe install qwen3-tts-tokenizer-q8-0
AIModelComposer.exe verify qwen3-tts-0.6b-base-q8-0
AIModelComposer.exe verify qwen3-tts-tokenizer-q8-0
```

The composer uses `AIModels.xml`, with default `D:\local\AIModels`. Model files are stored under `<root>/<model-id>/<pinned-revision>/<artifact>.gguf`. Their SHA-256 must match the pinned catalog. Do not copy model files to an unrelated or guessed folder.

## Native model qualification

First run the model-independent audio-reference test after rebuilding:

```bat
AIVoiceService.exe --self-test
```

This tests selecting a two-second excerpt from a longer 16-kHz WAV, resampling to 24 kHz with the managed FFmpeg library and writing a valid 24-kHz WAV. It does not initialize qwentts.cpp models.

```bat
AIVoiceService.exe models "D:\local\AIModels"
AIVoiceService.exe smoke "D:\local\AIModels" Vulkan1 "D:\local\AIModels\voice-smoke.wav"
```

`models` resolves the exact managed 0.6B Base GGUF and shared 12-Hz codec. It refuses missing or ambiguous installed revisions. `smoke` loads both on NVIDIA `Vulkan1` and generates a short native English sample. A passing smoke shows that this selected model pair can load and synthesize; review the WAV for audio quality. It does not automatically change any model catalog runtime status.

## Own voice cloning from the canonical trimmed VideoDubb WAV

The reference is the 16-kHz mono `04-audio.wav` produced **directly from the trimmed MP4**. Pick a clear section with one speaker, ideally 10 to 30 seconds; its exact spoken words must be provided as the transcript. No full-size extra WAV is created. Native FFmpeg swresample converts only the requested excerpt to Qwen's 24-kHz mono reference.

```bat
AIVoiceService.exe clone-excerpt "D:\local\AIModels" Vulkan1 "D:\work\lecture\04-audio.wav" 20 15 "D:\work\voice-preview.wav" "The exact words spoken in that section"
```

The standalone test extracts the voice reference and synthesizes a short new English sentence into the output WAV. A preview is an explicit test, not yet a production qualification.

## Persist the reference under an existing, qualified speaker identity

```bat
AISpeakerService.exe "D:\local\AISpeakers" register speaker-001 "Confirmed Speaker"
AIVoiceService.exe enroll-excerpt "D:\local\AIModels" Vulkan1 "D:\local\AISpeakers" speaker-001 "D:\work\lecture\04-audio.wav" 20 15 "The exact words spoken in that section"
AIVoiceService.exe speak-profile "D:\local\AIModels" Vulkan1 "D:\local\AISpeakers" speaker-001 "D:\work\speaker-test.wav" "This is the first English test with my own voice."
```

The profile is persisted in `<speaker-catalog>/voices/<speaker-id>.json`, with the exact reference excerpt, transcript, SHA-256 of source WAV and both GGUF models, native Qwen ABI, embedding and codec codes. Existing identical enrollment is reused without inference. Changed reference or model is rejected; it is **never silently overwritten**. No automatic multi-speaker identification or training is claimed.

Protect the speaker catalog directory as personal voice data. Voice cloning should only be used with the speaker's authorization.

## Optional native VideoDubb production

```bat
VideoDubb.exe run-voice "D:\recordings\lecture.mp4" "D:\work\lecture-own-voice" "D:\local\AIModels" "D:\local\AISpeakers" speaker-001 Vulkan1
```

The original full video is used only for SHA-256 identity and trim calculation. Stages 01–08 remain the same. Stage 09 loads the persisted qualified reference once and synthesizes the existing per-segment 24-kHz WAV contract through `qwentts.cpp` rather than Windows SAPI. Stages 10–12 retain the existing synchronization, mux and subtitle operations. The old `VideoDubb run` continues to use SAPI and existing settings.

A new workspace must be used for a first Qwen run because its synthesis settings and voice SHA-256 differ. This opt-in path is **unqualified pending a real model load and playback**. Native BCC64X Release/Debug compilation has not been executed in this session.

## Build and installation

```bat
cmake -S AIModel/QwenVoice -B ../build/Test/AIModel/QwenVoice/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release
cmake --build ../build/Test/AIModel/QwenVoice/Release/cmake
cmake --install ../build/Test/AIModel/QwenVoice/Release/cmake

cmake -S AIModel/VideoDubb -B ../build/Test/AIModel/VideoDubb/Release/cmake -G Ninja -C bootstrap/BuildEngineInit.cmake -DCMAKE_BUILD_TYPE=Release -DBUILDENGINE_CONFIGURATION=Release -DCMAKE_INSTALL_PREFIX=../build/Test/AIModel/Release
cmake --build ../build/Test/AIModel/VideoDubb/Release/cmake
cmake --install ../build/Test/AIModel/VideoDubb/Release/cmake
```
