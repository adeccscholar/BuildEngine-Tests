# Native media preparation and speaker qualification

**Scope:** C++23, BCC64X, Win64x, dynamic DLLs, Ninja, original managed FFmpeg and nlohmann-json packages. No Python, external FFmpeg processes or internal BuildEngine DLLs. Code is in `VideoDubb/MediaPreparation.h`, `VideoDubb/MediaTrim.h`, `AISpeakerAnalysis` and `AISpeakerService`. Existing production stages `01-pcm` through `12-subtitles` are retained.

## Canonical trimmed media preparation

All downstream audio, transcription, speaker-analysis and synthesized-video stages use the **same trimmed MP4** as their media source. The original source is read directly, never copied into the workspace, and is used only to compute initial acoustic trim boundaries and to remux the trimmed MP4. Only its SHA-256 content fingerprint is persisted as source identity; neither its filesystem path, size nor modification time is used as the pipeline source key. The temporary source PCM directory is removed after successful preparation. No full-length source WAV or other original-length audio is published as an ordinary processing artifact.

```text
VideoDubb prepare "D:\recordings\lecture.mp4" "D:\work\lecture-preparation"
VideoDubb run "D:\recordings\lecture.mp4" "D:\work\dubbing"
VideoDubb analyze-speakers "D:\work\lecture-preparation\03-pcm" "D:\work\analysis.json"
```

Standalone `prepare` writes:

| Artifact | Purpose |
| --- | --- |
| `01-trim-plan.json` | Original-source boundary evidence used only for the cut |
| `02-trimmed.mp4` | Authoritative cut media, keyframe aligned |
| `03-pcm/` | PCM decoded **from the trimmed MP4** |
| `04-audio.wav` | Mono 16-kHz signed PCM WAV on the trimmed MP4's presentation timeline |
| `05-acoustic-analysis.json` | Acoustic intervals using the trimmed PCM sample coordinates |
| `manifest.json` | Revision 4: trimmed MP4 hash, directly decoded WAV hash and synchronized duration |

The initial `00-trim-input/` PCM is transient; it is deleted after successful preparation and reconstructed only for an interrupted retry. The pipeline does not copy the original into a separate source directory.

On both `prepare` and `run`, the trim operation is performed first. The complete dubbing pipeline uses `00-preparation/02-trimmed.mp4` as both its extraction source and the video passed to the final Mux operation. The pipeline identifies the source by SHA-256 in `pipeline.json` (settings schema 2). Existing schema-1 path-based pipeline settings may be migrated without recomputing downstream stages only if the existing version-4 preparation manifest proves the same source hash and all other processing settings agree. Different bytes or settings require a separate workspace; previously padded WAV/source-time coordinates cannot be silently reused. Use a fresh workspace for a first trimmed run.

The WAV is decoded directly from `02-trimmed.mp4`. The decoding stage rebases the first decoded trimmed-media audio frame to sample zero. PCM gaps within the selected media are preserved; the removed original lead-in is not reconstructed as silence. The WAV is bounded and padded to the trimmed MP4 container duration. The strict byte length is `44 + 2 * video_samples_at_16_kHz`; SHA-256 fingerprints of MP4 and WAV are persisted and checked. Idempotent reruns reuse matching completed artifacts without rewriting them. Native BCC64X runtime and real media A/V synchronization tests are not yet qualified.

All downstream operations (`02-activity`, `03-transcript`, `04-assembly`, `05-correction`, `06-reconstruction`, `07-translation`, `08-speech-plan`, `09-synthesis`, `10-synchronization`, `11-video`, `12-subtitles` and final production) consume the **same normalized `01-pcm` stage** derived from the trimmed MP4, or its downstream products. Final muxing uses that trimmed MP4. Before downstream execution, the pipeline validates the preparation revision, SHA-256, PCM source identity and sample-zero origin. The original source is used solely for selecting the video trim interval, never as audio input to downstream work.

Standalone commands `import`, `extract`, `wav` and `trim-plan` remain available for controlled diagnostic use. Production `prepare` and `run` publish only trimmed media variants.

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

The standalone programs use the shared `AIModel/Release` or `AIModel/Debug` install directory. Native BCC64X Release/Debug compilation, running CTest, real-media trimming, diarization model qualification, acoustic embedding matching, quality-controlled incremental learning, video-only inactivity classification and AIVoiceService dialog-driven voice synthesis remain **not verified or not implemented** as applicable.

**Regression rule:** Do not change the existing completed dubbing stages or retranslate/synthesize merely because a speaker's display name changes. When the actual speaker ID changes, invalidate only dependent voice synthesis and muxing artifacts in the next integration phase.
