# Knowledge-assisted VideoDubb architecture

Status: design and initial seed, not runtime implementation. Existing extraction and transcription remain unchanged. Offline and Wirecast live target (10–20 seconds end-to-end, not measured) share stage contracts.

## Sources and lifecycle
The central BuildEngine Admin catalogs remain authoritative. Import library/tool/model identifiers and metadata by pinned repository revision; deduplicate identities across versions without losing version provenance. The seed JSON is a snapshot, not another authoritative catalog. Import book terminology from authorized local manuscripts with document digest and page/section provenance; do not publish manuscript text. Current seed uses retrieved excerpts of C++ anders denken(2).docx only. Separate database manuscript not available in this review. Keep private corpora local. Maintain canonical spelling, language, domain, aliases, pronunciation candidates, definitions, translation candidates and approval state separately. Never treat model-generated corrections as ground truth.

## Stage contracts
1. Extraction: existing PCM and absolute sample coordinates.
2. Context selection: global/project/video/local scopes, deterministic token budget using Whisper tokenizer, relevant terms only; persist exact prompt and source revision. Baseline without prompt retained.
3. ASR: immutable raw segment JSON, model digest, device request and observed backend where available; retain overlaps and timestamps.
4. Assembly: deterministic chronological ordering, source span IDs, explicit gaps, overlap reconciliation with evidence; no blind text deletion. Export JSON, TXT, SRT and WebVTT; preserve raw records.
5. Semantic correction: Qwen3 via native llama.cpp, bounded context with selected glossary and book evidence. Structured proposed edits referencing original spans, no new factual assertions; reject invalid IDs, unsupported additions and malformed output. Uncertain edits remain reviewable. Preserve original and corrected versions.
6. Translation: separate from correction; preserve code identifiers, numbers, negation, modality and technical meaning; terminology consistency across windows. Store source/target alignment and model/prompt provenance.
7. TTS and timing: separate speaker/prosody and duration control; no unqualified runtime assumption. Preserve original audio/video and add target tracks.
8. Feedback: human-confirmed audio/text pairs, versioned glossary and held-out evaluation set. No automatic fine-tuning or promotion of generated labels.

## Storage and execution
Native C++23, BCC64X Win64x, dynamic managed DLLs only; no Python or new external runtime. Use existing AIConfiguration and Composer for models. Knowledge snapshots are separate from model artifacts and library contracts. Start with versioned JSON and deterministic lexical retrieval; evaluate semantic retrieval only with qualified embedding model/runtime. Bounded queues, immutable checkpoints, atomic publication, explicit stage version and input fingerprints, resume by validated checkpoint. No changes to running jobs. For live mode use bounded lookahead and committed vs provisional text; deadline-aware scheduling and explicit degradation, never silent loss. CPU and selected GPU resources are scheduled explicitly.

## Quality gates
Compare raw ASR vs prompted ASR vs corrected transcript on human-reviewed reference audio. Measure WER/CER, exact technical-term accuracy, false correction rate, omissions/additions, timestamp drift and boundary duplication. Translation review measures meaning, identifiers and terminology preservation. Record model revisions, prompts, device, throughput, peak memory and live p50/p95 latency. Split evaluation by video to avoid leakage. No quality or latency claim until measured. Initial seed observations are candidate mappings, not approved automatic substitutions.

## Implementation order
A: deterministic assembly and exports, prompt input and provenance, seed importer/selector.
B: native Qwen correction with validated edit schema and review workflow.
C: translation and alignment, evaluation harness.
D: qualified TTS, synchronization and live scheduling.
E: optional supervised adaptation only after a sufficient reviewed corpus and separate authorization.

## First lecture evaluation and assembly preview
The completed lecture archive contains 197 segments, 1458 spans, 94401933 audio samples and 3200.1042942 seconds elapsed. The first 19 segments repeat the same text; audio verification is pending. The 98 adjacent span overlaps are retained and flagged, not automatically deleted. The manifest records GPU request but not observed backend. Candidate spellings from the transcript are added to the initial seed. No reference transcript or audio was available for WER or silence verification.

Run VideoDubb assemble <transcript-directory> <new-output-directory> <knowledge-directory>. This creates a plain text transcript, per-segment original spans, evidence and flags, and a final manifest. It does not run Qwen, remove hallucinations, reconcile overlaps or produce subtitle files yet. Native compilation remains pending. Next: qualified VAD and model-specific token budgeting, then structured Qwen correction.

## Reconstruction and audio diagnostics
The user confirmed thermal throttling in the previous correction run; do not use that run as a representative GPU benchmark. `analyze-audio` measures 20 ms PCM frames, digital silence and a provisional -50 dBFS energy threshold, without classifying speech or deleting audio. `reconstruct` applies only user-confirmed terminology from assembly evidence, retains model proposals for review and preserves span coordinates. Correction skips generation where no unconfirmed explicit candidate exists. Native qualification pending.

## Candidate decisions and translation
Correction enumerates exact bounded occurrences and asks Qwen only for numeric candidate IDs. Overlapping selections are rejected; proposals remain review-only. `translate` produces English segment-level JSON checkpoints from reconstructed text, retaining source timing and provenance. Translation is review-only and not yet speech aligned. Native qualification pending.

## Translation recovery and synthesis planning
Accept a JSON string or a single translation string field. Recovery reuses completed responses without inference and retains review status. New translation requests include adjacent source segments as context only. Speech planning preserves nonoverlapping nominal slots and records actual source speech overflow; it does not resolve semantic boundaries, approve translations or generate audio. Native qualification pending.

## Persistent workspace
`VideoDubb run <media> <workspace>` executes stages 01-pcm through 08-speech-plan. Completed manifests and record presence permit reuse; incomplete directories require manual deletion. No automatic invalidation or deletion is performed. Delete a stage and any dependent downstream stages that should be regenerated. Defaults: first audio stream, 30 seconds, German, eight Whisper threads, Vulkan1, whisper-large-v3-turbo and qwen3-4b-q4-k-m. Configuration and knowledge are resolved beside the executable. Source path, size and modification time are recorded in pipeline.json; this is not a content hash. Existing individual commands remain available. Native qualification pending.

## First speech output
Windows SAPI is a native OS baseline, not the planned neural voice. Requires installed en-US SAPI voice and SDK import libraries. Generates separate WAV files and German/English review texts; no synchronization. Existing translation responses can be recovered in memory. New activity records store aggregate counts rather than per-frame JSON. CPU inference threads reduced to 1 generation and 2 batch; thermal impact unmeasured. Native qualification pending.

## Synchronized video output
Stages 10-synchronization and 11-video use native FFmpeg filters, AAC encoding and packet remuxing. Original audio/video streams are copied; other stream types are not copied. The timeline currently requires nonnegative, nonoverlapping nominal slots on the original timestamp axis. Missing speech is silent, and overlong filtered speech fails rather than being truncated. Atempo is limited to 4x. Native BCC64X qualification pending.

## Speech quality gates
Exact identical spans with overlapping timestamps are removed from reconstruction, with original records retained. Translation no longer receives neighboring text, to reduce context leakage. A speech-quality.json report measures WAV duration, sample rate, word counts and exact repeated eight-token sequences. Tempo above 1.20 fails explicitly rather than producing extreme speech. These are conservative diagnostics, not semantic deduplication or adaptive sentence alignment. Native qualification pending.

### Translation quality revision 1

Current segment only; deterministic expansion, contraction and repeated eight-word window diagnostics, including comparison with the previous accepted translation and source. One retry with the same model. Persistent failures remain rejected, with both attempts retained; synthesis cannot bypass rejection by parsing raw responses. Thresholds are provisional heuristics, not semantic verification. WAV existence and minimum size are checked on creation and reuse. Regenerate stages 07 through 11 and speech-quality.json together; stages 01 through 06 remain reusable. Native Windows qualification pending.
