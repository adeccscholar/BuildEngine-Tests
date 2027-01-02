# From a LinkedIn article to an audiovisual AI production system
## Volker Hillmann | adecc Scholar | January 2027

### 1. The conversation that started it
On December 30, 2026, I responded to an article by Ben Schwenk reaffirming the commitment to Delphi and C++Builder and discussing the need for batch-capable tooling to integrate AI more effectively.

I wanted to extend that argument in two directions. First, C++Builder already provides a route to automated builds through CMake. BuildEngine is our practical demonstration of how far this can be taken, integrating complex native libraries and their dependencies in a reproducible environment. Second, batch capability is not merely a requirement for AI agents. It is fundamental to professional software development, continuous integration and repeatable build and validation processes.

AI helped me participate in that international discussion, not by writing my argument for me, but by helping me structure my own thoughts clearly and translate them into English. Bjarne Stroustrup reacted again. That experience made me consider another language barrier: my technical videos.

I wanted to make those videos accessible to an international audience through accurate subtitles and alternative audio tracks, without losing the character of the original presentation. VideoDubb therefore has two equally important purposes: it is a showcase for C++Builder and the libraries provided by BuildEngine, and it addresses a real, recurring requirement in my own video production.

### 2. A real application, not another code generation demonstration
AI is not limited to writing text or source code. It can become a component of a real engineering system. Python is valuable, but it is not a prerequisite for AI applications. C++ is a foundational language in much of the infrastructure on which AI depends. Our application is native C++23, built with C++Builder and BCC64X on Windows Win64x, using dynamic libraries managed by BuildEngine. Local inference and openly available model weights give us control over data, repeatability, hardware utilization and operating costs; they do not make compute free or remove model licensing obligations.

### 3. The architecture
BuildEngine provides compatible library packages, dependencies and build contracts. FFmpeg decodes and prepares media, extracts PCM, resamples, synchronizes and muxes audio and video. whisper.cpp runs Whisper large-v3-turbo for speech recognition. llama.cpp runs Qwen3-4B Q4_K_M for bounded German corrections and English translation. ggml supplies tensor computation and CPU/Vulkan execution. qwentts.cpp runs Qwen3-TTS Base 0.6B Q8_0 and its 12 Hz tokenizer for voice references and synthesis. OpenCV core, imgproc and video add visual motion analysis. nlohmann-json provides structured records; pugixml handles configuration. The GPU target is the NVIDIA RTX 4000 Ada Laptop GPU, selected as Vulkan1 on our development system, with CPU execution where supported. The application controls resource use and preserves intermediate results.

### 4. From sound to language
First prepare the canonical video and audio timeline. Detect quiet intervals before recognition, partition audio into disjoint windows, then let Whisper generate timestamped tokens. Technical vocabulary prompts help recognition of C++Builder, Clang, BuildEngine and other terms. Reconstruct sentences across recognition boundaries, retaining token provenance. German correction must preserve word order and rhythm: repair recognition errors, remove meaningless hesitation sounds and restore punctuation, not rewrite the speaker. Speaker identification and speaker-turn segmentation are architectural goals, not yet qualified. Produce German manuscript, transcript and subtitles from the reconstructed material. Translate into idiomatic English while preserving meaning and eventually semantic timing anchors.

### 5. From language back to a performance
A technical presentation is more than speech. A hand pointing at a whiteboard, a pause before a conclusion and a change of camera all matter. FFmpeg and OpenCV now form the visual-analysis path: timestamped luminance changes and dense optical flow are initial observations, not qualified gesture or mouth recognition. Our configurable shot vocabulary covers standing at a podium, podium with detail, room-wide, seated close-up, seated inset with code, standing at a whiteboard and whiteboard with speaker inset. Backgrounds must not define speaker identity or shot semantics. Person tracking, semantic gestures and transition-aware alignment are the next steps.

### 6. Voice and expression
Record reusable MP4 references with Wirecast, using a shared JSON catalog and recording guide. Compare scripted takes against Whisper using word error rate. Extract Qwen embeddings from suitable German takes, form a cosine-medoid consensus and evaluate against held-out takes. The candidate is experimental and not automatically enrolled. English references evaluate cross-language pronunciation rather than teaching the model a German accent. Measure F0, energy, periodicity and pauses over time. Continuous expression transfer and exact audiovisual alignment remain research and engineering work. Obtain consent before using a person's voice.

### 7. Production outputs and continuous improvement
The intended deliverables are the video with original and English tracks, separate English audio, German and English manuscripts and transcripts, SRT/VTT subtitles and machine-readable provenance and quality reports. Existing pipeline stages produce many of these; complete bilingual transcript parity and final quality qualification remain goals. Reuse validated stages by source and model identity, review errors, improve reusable vocabulary, test new models and maintain independent evaluation sets. Hundreds of videos require a continuous production process, not a one-off translation.

### 8. Closing
The important result is not that AI wrote some C++ code. It is that C++Builder, BuildEngine and open model runtimes allow us to compose a real application, learn from its failures and extend it when a new requirement appears. OpenCV is a concrete example: visual understanding becomes a new engineering dimension without abandoning the native architecture.

*Status: January 2, 2027. OpenCV integration committed, native build and runtime qualification pending. Person recognition, semantic visual alignment, approved multi-reference enrollment and continuous emotion transfer are not completed. The LinkedIn interaction is the author's account, not independently verified.*
