# VideoDubb production quality

Native C++ production pipeline for hundreds of videos. Preserve the immutable source audio timeline, token provenance, speaker turns and meaningful pauses. German corrections preserve word order and meaning; local ASR repairs may split or join incorrectly recognized words, remove meaningless hesitation sounds and repair punctuation. English translation may reorder words within semantic timing constraints.

## Current implementation
Technical vocabulary hints are supplied to German Whisper recognition. Confirmed aliases are reusable across productions in the external terminology-rules.json (90 migrated rules; reconstruction revision 7). Recognition revision 3 invalidates previous recognition results. The fixed prompt is an initial implementation, not a dynamic knowledge selector. Ambiguous valid words (Google/GNU, Pass/Path, PNG/DNG, GUI/ImGui, GT/JT, LS/Alisdair) require contextual and preferably acoustic verification; do not globally substitute them. Preserve the intended August 28 date. Do not paraphrase German speech merely for style.

## Next implementation milestones
- External versioned global, project and production vocabulary, catalog import, context-ranked prompts, alternate recognition of uncertain passages, and validated candidate promotion.
- Sentence-level grammar and semantic review with ordered local edits and immutable source references; preserve meaningful repetition and pauses.
- Speaker identification with unknown temporary voices; multiple reference recordings and held-out similarity tests.
- Time-dependent F0, energy, articulation rate and pause contours; visual gesture, mouth and whiteboard event anchors.
- English semantic alignment to source anchors, expressive synthesis and joint timing optimization. Do not claim exact lip synchronization or perfect speaker identity.
- Quality reports for recognition, semantic fidelity, pause deviation, pitch, energy, speaker similarity and visual alignment. No new Python production dependencies.

## Speaker reference recording protocol
Record each passage separately in a quiet room with identical microphone position, no music, no automatic gain or noise gate if possible. Record MP4 using Wirecast, H.264 video and 48 kHz AAC audio at the highest practical bitrate. Speak naturally; do not read headings. Leave three seconds of silence at each end. Record two takes, keep exact spoken transcripts and mark deviations. Keep English references separate from German identity enrollment until cross-language tests establish their benefit. Hold out at least one take for evaluation. Multi-reference enrollment is a target, not yet implemented.

### DE-01 Neutral explanation
Eine Bibliothek ist mehr als eine Sammlung von Funktionen. Sie beschreibt eine Schnittstelle zwischen verschiedenen Verantwortungsbereichen. Wenn wir eine Anwendung entwickeln, müssen wir deshalb wissen, welche Voraussetzungen gelten und welche Garantien uns gegeben werden. Erst dann können wir entscheiden, ob eine bestimmte Komponente zu unserer Architektur passt. Das gilt für kleine Programme genauso wie für große verteilte Systeme.

### DE-02 Enthusiasm
Schaut euch das an! Genau an dieser Stelle wird es spannend. Wir haben die gleiche Aufgabe, die gleichen Daten und plötzlich eine völlig andere Möglichkeit, das Problem zu lösen. Das ist für mich das Faszinierende an moderner Softwareentwicklung. Wir müssen nicht immer mehr Code schreiben. Manchmal genügt es, die richtige Abstraktion zu finden, und auf einmal wird das ganze System verständlicher.

### DE-03 Serious warning
Das dürfen wir nicht unterschätzen. Wenn eine Sicherheitslücke bekannt wird, reicht es nicht, sie lediglich in einer Liste zu dokumentieren. Wir müssen beurteilen, welche Auswirkungen sie auf unsere Anwendung hat. Wer trägt die Verantwortung? Welche Komponenten sind betroffen? Und wie schnell können wir reagieren? Diese Fragen müssen wir beantworten, bevor der Ernstfall eintritt.

### DE-04 Calm whiteboard explanation
Wir beginnen hier links mit einer Menge von Zuständen. Jeder Zustand beschreibt eine mögliche Situation unseres Systems. Jetzt zeichne ich eine Verbindung zu diesem zweiten Zustand. Diese Verbindung steht für einen Übergang. Wenn die Voraussetzung erfüllt ist, gehen wir weiter. Ist sie nicht erfüllt, bleiben wir zunächst an dieser Stelle. Betrachtet jetzt bitte den Unterschied zwischen diesen beiden Wegen.

### DE-05 Contrast and questions
Warum funktioniert das hier, aber dort nicht? Die Antwort liegt nicht unbedingt im Compiler. Vielleicht ist es die Konfiguration, vielleicht eine Abhängigkeit. Nein, wir sollten nicht raten. Wir prüfen zuerst die Voraussetzungen, dann die tatsächlichen Ergebnisse. Und wenn beides übereinstimmt, haben wir einen nachvollziehbaren Beweis für unsere Entscheidung.

### DE-06 Technical vocabulary and numbers
Wir verwenden C++Builder, Clang, LLVM, GNU Make, CMake und Ninja. Die BuildEngine verwaltet Bibliotheken wie Boost, OpenSSL, PostgreSQL, ImGui und raylib. Drei Worker benötigen zwölf Sekunden, vier Worker dagegen neun Komma fünf Sekunden. Am achtundzwanzigsten August begann der erste Test. Eine reproduzierbare Konfiguration ist wichtiger als ein zufällig erfolgreicher Build.

### DE-07 Reflective and warm
Ich freue mich, dass ihr heute wieder dabei seid. Nicht alles, was wir ausprobieren, funktioniert beim ersten Versuch. Das gehört dazu. Gerade aus den schwierigen Situationen lernen wir oft am meisten. Und wenn wir gemeinsam verstehen, warum etwas funktioniert, dann haben wir mehr erreicht, als wenn wir nur ein fertiges Ergebnis präsentieren.

### EN-01 Cross-language evaluation
Today I would like to show you how a small change in our architecture can make a significant difference. First, consider the two components on the left. They share the same interface, but they have different responsibilities. Why does that matter? Because we need to understand the behavior of the entire system, not just the individual functions. This is where software engineering becomes particularly interesting.

## Incremental implementation
German review revision 3 accepts bounded contiguous phrase repairs with token evidence and contextual filler removal, retaining source order. It is not yet a full sentence-level validator. Source prosody (20 ms hop, 40 ms frame, F0, RMS, periodicity) is now computed before German recognition and reused independently. Visual analysis decodes the canonical trimmed video using FFmpeg and stores 10 Hz luminance-change and scene-change candidates, keyed by source hash. It does not identify gestures, faces, mouth motion or semantic anchors. Actual emotion transfer and visual alignment in synthesis remain open; the measurements are prerequisites, not proof of transfer.

## Whiteboard audiovisual reference
Record a continuous 3–5 minute fixed-camera video, 1080p or higher, preferably 50 fps (30 acceptable), with face, hands and board visible. Use the embedded 48 kHz audio; clap visibly at beginning and end for synchronization checks. Explain a state machine, point to individual states, write a transition, pause to think, change position, emphasize a contrast and finish with a summary. Keep the original MP4 unchanged. Audio is extracted internally from each reference video. The video is a held-out audiovisual alignment test.

## Catalog-driven reference analysis
SpeakerRecordingGuide.md is the human-readable preparation guide; reference-catalog.json defines the shared examples and exact MP4 filenames. The CMake install deploys the catalog and recording guide beside VideoDubb.exe. The default command resolves the installed catalog; an explicit catalog path remains supported. Place recordings in <speaker-id>/references. Run:

```bat
VideoDubb.exe analyze-reference-profile "D:\local\AISpeakers\speaker-001"
```

The native command inspects each MP4, extracts PCM, measures prosody and generates visual change candidates. Results are stored under analysis/<recording-stem>/<media-sha256>/ and reference-report.json. Missing and failed recordings are reported; incomplete sets return an error after processing available files. The expected transcript is compared with Whisper recognition using normalized word error rate; this is not human transcript verification. No multi-reference neural enrollment, speaker identity verification, semantic gesture analysis or emotion transfer is claimed. English and free whiteboard references are evaluation material. Actual speaker consent and recording transcript deviations must be documented separately.

## Audiovisual optimization without reference profiles
The synchronization stage first constructs a feasible ordered schedule with tempo factors 0.90–1.20, a maximum boundary drift of eight seconds and a 100 ms filter margin. With nominal boundaries s_i, e_i, planned speech duration q_i (budget minus margin), and placement x_i, the objective is Σ[(x_i−s_i)²+(x_i+q_i−e_i)²+2 C_i(x_i)], in seconds, where C_i counts scene candidates crossed by the displaced boundaries. Four alternating coordinate-descent passes test feasible positions on a 100 ms grid and additional boundary and midpoint candidates. Only strictly improving positions are accepted. Tempo and budgets remain fixed in this pass. The manifest records objective_before, objective_after and scene_anchor_count. Missing timestamp mapping reduces the objective to temporal displacement alone. This is a local planned-placement optimization, not measured lip synchronization. Natural pause matching, regional motion coupling, continuous gain, joint tempo/placement optimization, actual-output evaluation and configurable objective weights remain open.
The production profile controls sampling interval, flow resolution, scene threshold, motion threshold and spatial grid. Visual revision 5 records regional motion and elapsed analysis time. Grid cells are not person detections. The user confirmed compilation of this revision; synchronization revision 4 still requires a native build and production evaluation. Reference recordings are not prerequisites for this optimization.
