# VideoDubb

Native C++23 technical video dubbing. This executable implements read-only FFmpeg media inspection and segmented audio extraction; transcription is implemented but native qualification is pending. It preserves rational stream time bases and integer timestamps, including unknown values as JSON null. It accepts local regular files only; no output media is modified.

## Production goals

Support multi-hour recordings with bounded queues and persistent segment checkpoints. The three-minute reference clip is a qualification sample, not a length limit. Preserve original video/audio and add target tracks. German/English code switching, C++ identifiers, acronyms and project terminology require a versioned glossary for ASR, translation and pronunciation. Preserve meaning, speaker identity, emphasis, pauses and rhythm rather than mechanically copying pitch. Voice references and speaker embeddings stay private; use only consented profiles. Diarization, identification and overlapping speech separation are distinct tasks.

Use stable segment IDs, source timestamps, speaker IDs and provenance for each transcript, translation and synthesized segment. Invalidate only dependent stages when glossary, model or manual corrections change. Persist checkpoints atomically. Offline mode can revise earlier segments; live mode uses bounded lookahead and backpressure. Wirecast original output must remain independent; 10–20 seconds additional latency is a target, not a measured result.

Implemented whisper.cpp transcription with segment overlap and timestamp mapping. Next: qualify ASR and design translation. TTS, prosody transfer and diarization remain unqualified. No Python or internal BuildEngine DLLs.

## Qualification

Test local MP4, WAV, multiple audio tracks, missing timestamps, variable frame rate, invalid input and a multi-hour recording. Inspection must not decode the entire recording into memory. FFmpeg probing can read packets and is not a guarantee of constant latency. Compare reported metadata with FFmpeg tools. Native build and runtime tests pending.

## Audio extraction

Implemented native streaming decoding and libswresample conversion to mono 16 kHz signed 16-bit little-endian PCM. Select the audio stream explicitly. Segment lengths are configurable (1–300 seconds); default recommendation 30 seconds. Each PCM file has a JSON sidecar with absolute source sample coordinates, exclusive end and sample count. A timestamp discontinuity or input format change flushes the resampler and starts a new segment; gaps are not silently filled. Missing initial timestamps fail explicitly; later missing timestamps use the running sample clock. Timestamp quantization tolerance is one source tick plus one output sample. Final manifest is published only on success. Existing output directories are refused; partial results remain for diagnosis. Resume and content fingerprint verification are not implemented yet. Fixed boundaries are extraction units, not speech boundaries; ASR will need overlap or VAD. Original stereo remains in the source; mono is for ASR, not final voice reference. Native build and timestamp regression tests pending.

## Transcription

The native Whisper context is reused across extraction segments. Two seconds of contiguous neighboring audio on each side provide context; midpoint ownership is a heuristic, not a guarantee of deduplication. No overlap crosses timestamp gaps. Per-segment JSON checkpoints retain absolute 1/16000-second sample coordinates and stable segment-local identifiers. A final manifest records model path, backend request, language, threads and real-time factor. Model files are supplied locally, never downloaded automatically. CPU/GPU execution is explicitly selected; actual GPU availability, multilingual quality, boundary reconciliation and native Release/Debug tests remain unverified. Automatic resume and model fingerprinting are not implemented.

Model IDs resolve via shared AIModels.xml and the central catalog; explicit file paths remain supported. GPU selection uses the exact GGML device name and maps it to the Whisper GPU ordinal (including integrated GPUs). The selected device is probed before inference; upstream Whisper may still fall back to CPU if subsequent initialization fails. Native qualification remains pending.
