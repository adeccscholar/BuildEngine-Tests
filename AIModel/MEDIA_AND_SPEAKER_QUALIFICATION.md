# Native media preparation and speaker qualification

**Scope:** C++23, BCC64X, Win64x, dynamic DLLs, Ninja, original managed FFmpeg and nlohmann-json packages. No Python, external FFmpeg processes or internal BuildEngine DLLs. Code is in `VideoDubb/MediaPreparation.h`, `VideoDubb/MediaTrim.h`, `AISpeakerAnalysis` and `AISpeakerService`. Existing production stages `01-pcm` through `12-subtitles` are retained.

## Independent media preparation

```text
VideoDubb prepare "D:\recordings\lecture.mp4" "D:\work\lecture-preparation"
VideoDubb import "D:\recordings\lecture.mp4" "D:\work\source.mp4"
VideoDubb extract "D:\recordings\lecture.mp4" "D:\work\pcm" 1 30
VideoDubb wav "D:\work\pcm" "D:\work\voice-analysis.wav"
VideoDubb trim-plan "D:\work\pcm" "D:\work\trim-plan.json"
VideoDubb trim "D:\recordings\lecture.mp4" "D:\work\trim-plan.json" "D:\work\trimmed.mp4"
VideoDubb analyze-speakers "D:\work\pcm" "D:\work\acoustic-analysis.json"
```

The `prepare` operation imports media into `00-source`, creates or reuses `01-pcm`, exports `02-audio.wav`, creates `03-trim-plan.json` and `05-acoustic-analysis.json`, then attempts `04-trimmed.mp4`. Its working directory is separate from the existing `VideoDubb run` pipeline workspace: it does not pretend that the current dubbing stages automatically consume the imported or trimmed video. For qualification, run the two commands against separate work directories, or explicitly feed the trimmed media into a new `VideoDubb run` workspace.

The source is copied byte-for-byte, never modified. The complete SHA-256 fingerprint is saved and checked on re-entry. PCM extraction is content-addressed by original media SHA-256, audio stream index and segment duration; an invalid stage is renamed to `.interrupted-N` before rebuilding. Exported WAV is signed 16-bit mono 16 kHz PCM and represents temporal discontinuities with zero samples rather than concatenating gaps. The WAV and import manifests validate output SHA-256. All outputs are written through `.partial` temporary files and then published by rename. Existing mismatched complete outputs are *not* overwritten; incomplete files are preserved as interrupted evidence.

## Five-second leading/trailing inactivity

The acoustic activity plan measures 20-ms RMS frames at 16 kHz. Leading and trailing context is capped at five seconds around the first and last detected above-threshold audio frame; interior pauses are preserved. **Audio RMS is neither neural speech detection nor visual activity classification.** Music, noise, relevant silent video and other meaningful images may be misclassified. The plan explicitly states `audio_only=true`, `speech_classification=false` and `visual_activity_qualified=false`.

Native MP4 trimming uses FFmpeg demux and mux APIs without transcoding. It chooses an actual video keyframe within five seconds before the first acoustic activity; all audio tracks and the primary video stream are remuxed. If a valid keyframe cannot be found, if multiple video tracks cannot be aligned, or if no acoustic activity is present, trimming fails rather than silently deleting speech or writing an unqualified stream. **Precise arbitrary-frame transcoding is not yet implemented.** The alignment and output are recorded in an immutable manifest; a complete identical output is reused. A real-media A/V sync test remains mandatory.

## Speaker candidates and later qualification

```text
AISpeakerAnalysis analyze "D:\work\pcm" "D:\work\acoustic-analysis.json"
AISpeakerAnalysis --self-test
AISpeakerService "D:\local\AISpeakers" register candidate-001 -
AISpeakerService "D:\local\AISpeakers" register speaker-001 "Confirmed Name"
AISpeakerService "D:\local\AISpeakers" observe candidate-001 <media-sha256> <sample-range> <embedding-model-id>
AISpeakerService "D:\local\AISpeakers" merge candidate-001 speaker-001
AISpeakerService "D:\local\AISpeakers" qualify speaker-001 "Corrected Name"
AISpeakerService "D:\local\AISpeakers" list
AISpeakerService --self-test
```

`AISpeakerAnalysis` records energy-activity intervals, stable candidate interval IDs, content fingerprints and source sample coordinates. It explicitly leaves `speaker_id=null`. No energy interval is falsely identified as a person. `AISpeakerService` registers immutable IDs, qualifies or corrects their display names, merges candidates as aliases, and deduplicates observations by source hash, sample interval and identification-model ID. An observation conflict is an error, not self-training. Observations start unqualified; no neural embedding is fabricated. This is safe groundwork for later supervised learning and separate Qwen voice generation, not a fully deployed automatic multi-speaker recognizer.

## Native regression tests and status

`AISpeakerService` CTest checks stable registration, idempotent observations, alias merge and JSON persistence. `AISpeakerAnalysis` CTest synthesizes PCM in C++, checks acoustic intervals, repeated analysis, repeated WAV export, media copying and repeated trim-plan generation. No scripts or external model downloads are involved.

Both CMake projects use the shared `AIModel/Release` or `AIModel/Debug` install directory. Native BCC64X Release/Debug compilation, running CTest, real-media trimming, diarization model qualification, acoustic embedding matching, quality-controlled incremental learning, video-only inactivity classification and AIVoiceService dialog-driven voice synthesis remain **not verified or not implemented** as applicable.

**Regression rule:** Do not change the existing completed dubbing stages or retranslate/synthesize merely because a speaker's display name changes. When the actual speaker ID changes, invalidate only dependent voice synthesis and muxing artifacts in the next integration phase.
