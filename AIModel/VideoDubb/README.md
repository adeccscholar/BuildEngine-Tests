# VideoDubb — architecture and operations manual

## Purpose and constraints
Native C++23 audiovisual dubbing for technical presentations. BCC64X, Win64x, dynamic libraries, BuildEngine-managed dependencies, no new production scripts. Preserve source meaning, German word order, original timing and immutable media. English may use idiomatic syntax. Do not equate acoustic similarity with verified identity or visual change with gesture recognition.

## Build and installation
From BuildEngine-Tests, using the existing configured Release build:
```bat
git pull --ff-only origin main
cmake --build ../build/Test/AIModel/VideoDubb/Release/cmake
cmake --install ../build/Test/AIModel/VideoDubb/Release/cmake
```
The installation contains VideoDubb.exe, runtime DLLs, AIModels.xml, reference-catalog.json, SpeakerRecordingGuide.md and knowledge files. Model artifacts are managed separately by AIModelComposer. Vulkan1 is the configured production GPU; verify with devices before running.

## Commands and examples
```bat
VideoDubb.exe devices
VideoDubb.exe inspect "E:\Test\Video\lecture.mp4"
VideoDubb.exe prepare "E:\Test\Video\lecture.mp4" "E:\Test\Video\prepared"
VideoDubb.exe run-german "E:\Test\Video\lecture.mp4" "E:\Test\Video\work"
VideoDubb.exe run-voice "E:\Test\Video\lecture.mp4" "E:\Test\Video\work" "D:\local\AIModels" "D:\local\AISpeakers" speaker-001 Vulkan1
VideoDubb.exe diagnose-acoustic "E:\Test\Video\work"
```
run-german stops after reconstruction. run-voice requires a confirmed speaker and an existing compatible enrolled voice profile. A candidate embedding is not automatically enrolled. run uses the existing non-Qwen synthesis backend.

## Pipeline and data contracts
| Stage | Input | Output and responsibility |
|---|---|---|
| 00-preparation | Original MP4 | Trimmed MP4, rebased PCM, WAV, acoustic analysis and hashes |
| 01-pcm | Prepared audio | 16 kHz mono s16le chunks and manifest |
| 02-activity | PCM | Energy-based activity observations |
| source-prosody | PCM | 40 ms windows, 20 ms hop, RMS, F0, periodicity |
| visual-anchors.json | Trimmed MP4 | 10 Hz luminance-change candidates, video PTS |
| 03-transcript | PCM, Whisper | Disjoint acoustic windows, spans, tokens, probabilities |
| 04-assembly | Transcript, knowledge | Technical evidence and assembled records |
| 05-correction | Assembly, Qwen | Bounded local edits and inference checkpoints |
| 06-reconstruction | Correction | German sentences, provenance, manuscript and subtitles |
| 07-translation | German records | English translation and coverage checks |
| 08-speech-plan | Translation | Speech planning |
| 09-synthesis | Translation, optional voice profile | Synthesized clips |
| 10-synchronization | Clips | Scheduled audio and acoustic diagnostics |
| 11-video | Trimmed video, audio | Muxed video |
| 12-subtitles | Translation, synchronization | Production subtitles |

Manifests record completeness and stage-specific revisions. Changed upstream stages invalidate dependent stages; independent source analyses can be reused. Do not delete the entire workspace to retry a downstream stage. Keep archived stages for provenance. German timeline uses 16 kHz samples; video observations use microseconds. Neither raw video PTS nor audio sample positions alone prove exact cross-stream alignment.

## German recognition and correction
Whisper uses a technical initial prompt and non-overlapping acoustic windows. Terminology normalization and Qwen review preserve order, permit local recognition repairs and meaningless filler removal, and reject numeric edits. Valid words with ambiguous technical meanings require context. Review technical-provenance.json, transcript-de.json, manuscript-de.txt and subtitles-de.srt/vtt. Token timing is estimated; invalid or overlapping cues are reported. Full sentence-level semantic verification and qualified diarization remain open.

## Speaker references
Read SpeakerRecordingGuide.md before recording. Use Wirecast MP4, fixed microphone and camera, 48 kHz audio, consistent gain. Shared reference-catalog.json defines 23 filenames across 15 examples. Place recordings under D:\local\AISpeakers\speaker-001\references. Keep consent and actual transcript deviations separately documented.
```bat
VideoDubb.exe analyze-reference-profile "D:\local\AISpeakers\speaker-001"
VideoDubb.exe optimize-reference-profile "D:\local\AISpeakers\speaker-001" "D:\local\AIModels"
```
The first command extracts PCM, acoustic observations, visual change candidates and Whisper text for scripted examples. It compares normalized words using Levenshtein distance / expected word count (WER). Punctuation and ASCII case are ignored; Unicode case folding is not yet implemented. Exact normalized agreement is not manual verification. Free speech has no fixed expected transcript. Missing files and failed analyses appear in reference-report.json; incomplete sets return an error after processing available files.

The second command uses German profile-candidate recordings with WER <= 0.15. First takes fit the candidate, second takes evaluate it; English, free whiteboard and expression comparison material are excluded. FFmpeg resamples 16 kHz PCM to 24 kHz float for Qwen reference extraction. The cosine medoid and normalized mean of embeddings above an experimental 0.8 similarity threshold form a candidate. At least two consistent embeddings are required. The held-out cosine scores are reported separately. These thresholds are experimental, not calibrated identity or intelligibility metrics. The candidate is saved as analysis/embedding-candidate.json with model hashes and ABI. Existing voices/<speaker-id>.json is never overwritten. The candidate is not yet connected to production synthesis or approved enrollment. No neural fine-tuning is performed.

## Quality and troubleshooting
- Missing model: use AIModelComposer and verify the configured model root.
- Unsupported video pixel format: visual analysis currently requires planar 8-bit luminance; do not silently substitute unsupported frames.
- Incomplete reference set: inspect analysis/reference-report.json, add missing MP4 files and rerun.
- Poor WER: listen to the original, verify actual transcript, inspect terminology; do not automatically rewrite the reference text.
- Low embedding similarity: inspect recording quality, speaker consistency and model compatibility. Do not lower thresholds merely to accept all takes.
- Translation coverage incomplete: inspect 07-translation/global-review.json before synthesis.
- Timing and loudness issues: inspect acoustic-quality.json and speech-quality.json; compare original and synthesized audio.
- Runtime or ABI changes: preserve existing profiles and use exact model hashes. Do not silently replace a confirmed voice.

## Remaining qualification
Native compilation and runtime tests are required. Full semantic gesture and mouth tracking, continuous expressive synthesis, independent speaker verification, approved multi-reference enrollment, synthetic English pronunciation evaluation and audiovisual alignment remain future work. See ProductionQuality.md for the roadmap and SpeakerRecordingGuide.md for all reference texts.


## OpenCV and production profiles (visual revision 2)
BuildEngine supplies OpenCV through its managed package root, with core, imgproc and video components and runtime closure. CMake does not search arbitrary system installations. FFmpeg decodes frames; OpenCV downsamples the luminance plane to 320x180 and computes dense Farneback optical flow at approximately 10 Hz. The JSON records mean displacement in resized pixels and the fraction of pixels moving more than one pixel, alongside luminance change and video PTS. These are global motion observations, not person tracking. Background changes and camera transitions can produce motion; do not interpret them as gestures. Native package configuration and runtime remain to be tested.

The installed production-profile.json defines seven adecc Scholar shot types: standing at podium, podium with detail, room-wide, seated large, seated inset with code, standing at whiteboard, whiteboard with speaker inset. It is an architecture/configuration contract, not yet consumed by the synchronization optimizer. Other producers can define their own shot vocabulary; unknown shots must remain unknown. Person/face/hand/pose models, region tracking, transition classification and semantic anchors are future work. Background independence is a requirement, not a measured capability.

Record shots-and-transitions.mp4 with all seven compositions, hard cuts and crossfades during speech and silence, and background changes with the person in the same position. Keep a timestamped shot log for validation. The visual cache is independently revisioned; existing reference observations use visual-r2.json. No German recognition rerun is required solely for the optical flow revision.

## Sentence-level source prosody
Both run-german and full production generate sentence-prosody.json in the work root after reconstruction, including on stage reuse. Frame centers on the canonical 16 kHz audio timeline are assigned to non-overlapping valid German sentence intervals. The report retains sentence IDs, interval validity, frame counts, quiet fraction, active RMS and F0 quantiles, and original timing issues. Missing measurements are null, not invented. This is diagnostic only: it neither modifies German text nor controls synthesis, and does not infer emotion, speaker identity or video alignment. No recognition or translation revision is changed. Native compilation and runtime validation remain required.

## Time-dependent prosody and audiovisual clock mapping
Sentence prosody schema 2 retains each measured frame center, relative sample and normalized sentence position, RMS, quiet flag, F0 and periodicity. The source frame cadence is nominally 20 ms; missing observations are not interpolated. The curves are diagnostic and are not yet synthesis controls.
New rebased PCM extractions persist audio_origin_sample, the first decoded audio PTS rescaled to 16 kHz before rebasing. audiovisual-timeline.json maps video PTS in microseconds to this sample clock by subtracting that origin after rescaling. Negative positions are retained. Legacy extraction manifests lack the origin; mapping_available is false and no mapped frames are fabricated. No existing recognition stages are invalidated. This is clock mapping, not semantic synchronization. Person detection, shot classification, expression transfer, joint optimization and speaker qualification remain open. Native compilation and runtime validation are required.

## Person-region candidates (visual revision 3)
OpenCV objdetect is now required in addition to core, imgproc and video. The built-in HOG/SVM pedestrian detector runs on sampled luminance images up to 640 pixels wide. Each candidate contains normalized rectangle geometry and the raw detector score (not a probability). Optical flow is measured within candidate rectangles as well as globally; scene-change candidates suppress flow for that frame pair. The region is not a segmentation mask and can contain background motion. No speaker identity, posture, mouth or gesture is inferred. HOG is primarily a pedestrian detector and may miss seated, cropped or inset speakers. No shot classification is qualified. Only visual cache revision changes; speech recognition and translation are unchanged. Native build and reference-video validation are required.

## Producer-specific framing diagnostics
The installed production-profile.json now defines provisional normalized person-height thresholds. shot-analysis.json lists framing and compatible shot candidates for each visual observation. A small rectangle may be a distant person or an inset; no posture or background semantics are inferred. Even a single matching shot remains unqualified. Unknown identities and synchronization weights remain null. Thresholds are initial engineering choices, not calibrated reference measurements. The report is regenerated independently of recognition caches. OpenCV 5.1.0 Admin contract already enables objdetect and dnn and requires the objdetect DLL and import library for each configuration. No Admin change is required.

## OpenCV 5 compatibility (visual revision 4)
HOGDescriptor moved to contrib xobjdetect in OpenCV 5. The existing 5.1.0 package does not enable that legacy module. Until a DNN detector is integrated, visual analysis retains global optical flow and scene-change observations, explicitly reports person_detection_available=false, and emits no person candidates. Shot diagnostics report person_detector_unavailable rather than a negative detection. No library rebuild or speech cache invalidation is required. This supersedes the revision 3 HOG description.

## Configurable terminology and visual analysis
terminology-rules.json contains the previous ordered replacement rules and technical context words. Edit the installed file without recompiling. Installation preserves an existing rules file. Reconstruction revision 7 records the complete rule configuration and invalidates reconstruction and downstream stages when it changes; recognition and correction are reused. The Whisper prompt is unchanged. Visual revision 5 reads visual_analysis from production-profile.json, records the settings and elapsed milliseconds, and measures optical flow on a configurable spatial grid. Changes invalidate only visual analysis. Grid cells are not person detections. No new native dependencies or models are introduced.

## Audiovisual placement optimization (synchronization revision 4)
After the existing feasible tempo/budget schedule, four alternating coordinate-descent passes minimize squared nominal start/end displacement in seconds plus a provisional penalty of 2 per scene anchor crossed by either boundary. Candidate positions use a 100 ms grid, bounds and nominal/midpoint candidates. Existing drift, order, budget and tempo constraints are retained. The objective never increases during these passes. Missing audio/video mapping yields an acoustic-only objective. Scene changes are unqualified candidates, not gesture or mouth anchors. The manifest reports before/after planned objective and anchor count; actual filtered duration may differ from the budget. This is local optimization, not a global optimum or a measured lip-sync improvement. Existing synthesis can be reused; synchronization and downstream output are regenerated.

### Objective and next qualification steps
The synchronization stage first constructs a feasible ordered schedule with tempo factors 0.90–1.20, a maximum boundary drift of eight seconds and a 100 ms filter margin. With nominal boundaries s_i, e_i, planned speech duration q_i (budget minus margin), and placement x_i, the objective is Σ[(x_i−s_i)²+(x_i+q_i−e_i)²+2 C_i(x_i)], in seconds, where C_i counts scene candidates crossed by the displaced boundaries. Four alternating coordinate-descent passes test feasible positions on a 100 ms grid and additional boundary and midpoint candidates. Only strictly improving positions are accepted. Tempo and budgets remain fixed in this pass. The manifest records objective_before, objective_after and scene_anchor_count. Missing timestamp mapping reduces the objective to temporal displacement alone. This is a local planned-placement optimization, not measured lip synchronization. Natural pause matching, regional motion coupling, continuous gain, joint tempo/placement optimization, actual-output evaluation and configurable objective weights remain open.
