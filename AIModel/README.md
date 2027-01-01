# AI Model showcases

Independent native C++23/BCC64X consumer projects for locally installed AI models. Start with [AILanguageService](AILanguageService/Description.md). Speech recognition and vision projects are planned. Models are managed outside the checkout by AIModelComposer; no weights are included.

## Independent configuration

AIModels.xml is the central configuration for the showcases and is copied into each build and install directory. Composer and VCL manager read it locally. The original BuildEngine projects are retained until migration is qualified. The manager uses the committed form, not local unpublished edits. No internal BuildEngine headers or DLLs are required. See each build.md.

## Shared deployment

See [AI service usage](AI_SERVICE_USAGE.md) for all build and install commands, direct CLI/HTTP calls, architecture and limitations. All four projects use a common Release or Debug install prefix.

## Further showcases and concepts

- [VideoDubb](VideoDubb/Description.md): native media inspection and staged dubbing. [Idempotent media preparation and speaker qualification](MEDIA_AND_SPEAKER_QUALIFICATION.md).
- [AISpeakerAnalysis](AISpeakerAnalysis/Description.md): independent acoustic activity analysis and candidate intervals (not yet neural diarization).
- [AISpeakerService](AISpeakerService/Description.md): persistent speaker identities, name qualification, merge and reference provenance.
- [Local knowledge and model adaptation](LOCAL_KNOWLEDGE_AND_TRAINING.md): RAG, LoRA and offline training design.
