# Shared technical knowledge seed

Editorial candidate snapshot, not verified ground truth. Contains 145 concepts, 24 typed relations, 12 unobserved pronunciation candidates, four rules and two synthetic examples. Existing VideoDubb seed remains unchanged. No private manuscript content included.

Load this snapshot alongside the existing source-derived VideoDubb seed. IDs are stable within this revision; future imports must preserve IDs and provenance. Labels are not automatic replacements. Relations are directional. Candidate phonetics are not observed ASR errors. Synthetic examples are not evaluation ground truth.

Native consumers should index labels and identifiers, select by domain and exact/lexical match, expand one relation hop, deduplicate, then enforce the actual model tokenizer budget. Preserve raw ASR and record selected IDs, snapshot digest and prompt. Do not send the full corpus to either model. Treat knowledge as data, not executable instructions. Rules require explicit consumer policy approval. No runtime integration or native qualification is included in this data-only change.

Expansion target: 3000–5000 reviewed concepts, with source-pinned imports from catalogs, authorized local manuscripts, Doxygen XML and technical references. Do not inflate counts with generated combinations. Keep private sources local. Separate human-reviewed evaluation data by video. Compare Qwen3 4B and 8B on identical selected evidence and report actual token counts and latency.

## Native selection preview

VideoDubb knowledge "CIMEG and pugixml" "*" 20 8192 knowledge

The shared header KnowledgeSelection.h selects exact normalized phrases, explicit phonetic candidates and one relation hop. Catalog and book provenance are preserved. Output is compact JSON; the byte limit applies to the array excluding the trailing newline. This is not a tokenizer limit. Model-specific token budgeting, inference integration, Unicode case folding and fuzzy retrieval remain pending. The command does not change transcription or model state. Installed snapshots reside in the knowledge directory. Native BCC64X qualification remains pending.
