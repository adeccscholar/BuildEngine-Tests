# AISpeakerAnalysis

Standalone C++23 acoustic analysis executable using already installed FFmpeg libavutil and nlohmann-json. BuildEngine Win64x BCC64X Release/Debug; no Python or internal BuildEngine DLLs.

```text
AISpeakerAnalysis analyze <completed-16k-pcm-directory> <analysis.json>
```

Reads the existing VideoDubb PCM manifest and each segment in source-sample order. Computes 20 ms RMS windows with a 200 ms interval join tolerance. Persists immutable acoustic-activity candidate intervals, individual source SHA-256 fingerprints, and source coordinates. Repeated calls reuse identical output; modified evidence causes a non-destructive error.

**Not a diarization or speaker recognition model**: energy activity is not necessarily human speech. Candidate IDs represent *intervals*, not persons. No speaker is automatically labeled or enrolled. Neural speaker embedding, reference matching, diarization of multiple speakers and overlapping speech, and controlled profile learning require separately qualified inference backends. Those features must not be reported as implemented by this acoustic preprocessor.

The tool is independent of VideoDubb's translation or synthesis stages. Build qualification on native BCC64X and real media remains pending.
