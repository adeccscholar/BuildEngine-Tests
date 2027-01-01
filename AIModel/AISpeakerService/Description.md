# AISpeakerService

Native C++23, BCC64X, Win64x, dynamic compiler runtime. Standalone persistent identity administration; intentionally separate from model-dependent voice diarization. No internal BuildEngine DLLs and no scripts.

## Commands

```text
AISpeakerService <catalog-root> list
AISpeakerService <catalog-root> register <speaker-id> <name|->
AISpeakerService <catalog-root> qualify <speaker-id> <verified-name>
AISpeakerService <catalog-root> merge <candidate-id> <qualified-speaker-id>
AISpeakerService <catalog-root> observe <speaker-id> <media-sha256> <sample-range> <model-id>
```

`register` creates the stable ID once; a literal "-" creates an unknown speaker. `qualify` assigns or corrects a verified name without changing the ID. `merge` keeps the candidate ID as an alias and reassigns all observations to the qualified identity. `observe` deduplicates on source hash, sample range and identification-model identity; a conflicting identity is rejected instead of silently corrupting the catalog. No unnamed candidate is automatically claimed to be a known person. Repeated operations that do not change the document do not rewrite it.

Catalog `speakers.json` is written atomically, retaining a temporary previous version during replacement. If an interrupted transaction leaves `speakers.json.previous`, the operator must inspect and resolve it before another write.

## Scope / qualification

This is an implemented **identity catalog** and provenance ledger, not an implemented acoustic diarizer. Automatic speaker embeddings, VAD, overlap handling, similarity thresholds, embedding-model version management, authenticated name verification and high-quality incremental speaker learning remain separate model qualification tasks. The `observe` operation records unqualified evidence only; it never claims an embedding was generated.

Shared executable installation: BuildEngine Tests AIModel installation, Release and Debug via the existing infrastructure. Native BCC64X compile and smoke results pending.
