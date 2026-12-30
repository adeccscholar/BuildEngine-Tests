# VideoDubb

Native C++23 technical video dubbing. This first executable implements read-only FFmpeg media inspection, not audio extraction or transcription yet. It preserves rational stream time bases and integer timestamps, including unknown values as JSON null. It accepts local regular files only; no output media is modified.

## Production goals

Support multi-hour recordings with bounded queues and persistent segment checkpoints. The three-minute reference clip is a qualification sample, not a length limit. Preserve original video/audio and add target tracks. German/English code switching, C++ identifiers, acronyms and project terminology require a versioned glossary for ASR, translation and pronunciation. Preserve meaning, speaker identity, emphasis, pauses and rhythm rather than mechanically copying pitch. Voice references and speaker embeddings stay private; use only consented profiles. Diarization, identification and overlapping speech separation are distinct tasks.

Use stable segment IDs, source timestamps, speaker IDs and provenance for each transcript, translation and synthesized segment. Invalidate only dependent stages when glossary, model or manual corrections change. Persist checkpoints atomically. Offline mode can revise earlier segments; live mode uses bounded lookahead and backpressure. Wirecast original output must remain independent; 10–20 seconds additional latency is a target, not a measured result.

Next implementation: streaming audio decode/resampling to mono 16 kHz PCM with timestamp mapping and bounded segments, then whisper.cpp transcription. TTS, prosody transfer and diarization remain unqualified. No Python or internal BuildEngine DLLs.

## Qualification

Test local MP4, WAV, multiple audio tracks, missing timestamps, variable frame rate, invalid input and a multi-hour recording. Inspection must not decode the entire recording into memory. FFmpeg probing can read packets and is not a guarantee of constant latency. Compare reported metadata with FFmpeg tools. Native build and runtime tests pending.
