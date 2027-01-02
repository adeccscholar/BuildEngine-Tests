# Aufnahmeleitfaden für Sprecherreferenzen

Wirecast: MP4/H.264, 1080p, 50 fps (alternativ 30), AAC 48 kHz möglichst 320 kbit/s, unveränderte Mikrofonposition, Spitzen -12 bis -6 dBFS, keine automatische Verstärkung. Drei Sekunden Vor- und Nachlauf. Natürlich sprechen, nicht schauspielern. Überschriften und Hinweise nicht vorlesen. Dateien unter AISpeakers/<speaker-id>/references ablegen. Abweichungen vom Text dokumentieren. Nur mit Einwilligung der Sprecher aufnehmen und verwenden.

## DE-01 – Neutral explanation

Dateien: `de-01-take-01.mp4`, `de-01-take-02.mp4`

**Hinweis:** Normale Einführung in ein Architekturkonzept.

Eine Bibliothek ist mehr als eine Sammlung von Funktionen. Sie beschreibt eine Schnittstelle zwischen verschiedenen Verantwortungsbereichen. Wenn wir eine Anwendung entwickeln, müssen wir deshalb wissen, welche Voraussetzungen gelten und welche Garantien uns gegeben werden. Erst dann können wir entscheiden, ob eine bestimmte Komponente zu unserer Architektur passt. Das gilt für kleine Programme genauso wie für große verteilte Systeme.

## DE-02 – Enthusiasm

Dateien: `de-02-take-01.mp4`, `de-02-take-02.mp4`

**Hinweis:** Erkläre eine gerade entdeckte elegante Lösung.

Schaut euch das an! Genau an dieser Stelle wird es spannend. Wir haben die gleiche Aufgabe, die gleichen Daten und plötzlich eine völlig andere Möglichkeit, das Problem zu lösen. Das ist für mich das Faszinierende an moderner Softwareentwicklung. Wir müssen nicht immer mehr Code schreiben. Manchmal genügt es, die richtige Abstraktion zu finden, und auf einmal wird das ganze System verständlicher.

## DE-03 – Serious warning

Dateien: `de-03-take-01.mp4`, `de-03-take-02.mp4`

**Hinweis:** Erkläre einer Geschäftsleitung ein Sicherheitsrisiko.

Das dürfen wir nicht unterschätzen. Wenn eine Sicherheitslücke bekannt wird, reicht es nicht, sie lediglich in einer Liste zu dokumentieren. Wir müssen beurteilen, welche Auswirkungen sie auf unsere Anwendung hat. Wer trägt die Verantwortung? Welche Komponenten sind betroffen? Und wie schnell können wir reagieren? Diese Fragen müssen wir beantworten, bevor der Ernstfall eintritt.

## DE-04 – Calm whiteboard explanation

Dateien: `de-04-take-01.mp4`, `de-04-take-02.mp4`

**Hinweis:** Zeichne zwei Zustände und einen Übergang; zeige darauf.

Wir beginnen hier links mit einer Menge von Zuständen. Jeder Zustand beschreibt eine mögliche Situation unseres Systems. Jetzt zeichne ich eine Verbindung zu diesem zweiten Zustand. Diese Verbindung steht für einen Übergang. Wenn die Voraussetzung erfüllt ist, gehen wir weiter. Ist sie nicht erfüllt, bleiben wir zunächst an dieser Stelle. Betrachtet jetzt bitte den Unterschied zwischen diesen beiden Wegen.

## DE-05 – Contrast and questions

Dateien: `de-05-take-01.mp4`, `de-05-take-02.mp4`

**Hinweis:** Widersprich einer vorschnellen Fehlerdiagnose.

Warum funktioniert das hier, aber dort nicht? Die Antwort liegt nicht unbedingt im Compiler. Vielleicht ist es die Konfiguration, vielleicht eine Abhängigkeit. Nein, wir sollten nicht raten. Wir prüfen zuerst die Voraussetzungen, dann die tatsächlichen Ergebnisse. Und wenn beides übereinstimmt, haben wir einen nachvollziehbaren Beweis für unsere Entscheidung.

## DE-06 – Technical vocabulary and numbers

Dateien: `de-06-take-01.mp4`, `de-06-take-02.mp4`

**Hinweis:** Stelle technische Testergebnisse vor.

Wir verwenden C++Builder, Clang, LLVM, GNU Make, CMake und Ninja. Die BuildEngine verwaltet Bibliotheken wie Boost, OpenSSL, PostgreSQL, ImGui und raylib. Drei Worker benötigen zwölf Sekunden, vier Worker dagegen neun Komma fünf Sekunden. Am achtundzwanzigsten August begann der erste Test. Eine reproduzierbare Konfiguration ist wichtiger als ein zufällig erfolgreicher Build.

## DE-07 – Reflective and warm

Dateien: `de-07-take-01.mp4`, `de-07-take-02.mp4`

**Hinweis:** Verabschiede dich persönlich von deinen Zuschauern.

Ich freue mich, dass ihr heute wieder dabei seid. Nicht alles, was wir ausprobieren, funktioniert beim ersten Versuch. Das gehört dazu. Gerade aus den schwierigen Situationen lernen wir oft am meisten. Und wenn wir gemeinsam verstehen, warum etwas funktioniert, dann haben wir mehr erreicht, als wenn wir nur ein fertiges Ergebnis präsentieren.

## EN-01 – Cross-language evaluation

Dateien: `en-01-take-01.mp4`, `en-01-take-02.mp4`

**Hinweis:** Sprich natürlich Englisch; keine Akzentnachahmung.

Today I would like to show you how a small change in our architecture can make a significant difference. First, consider the two components on the left. They share the same interface, but they have different responsibilities. Why does that matter? Because we need to understand the behavior of the entire system, not just the individual functions. This is where software engineering becomes particularly interesting.

## DE-08-NEUTRAL – Ausdrucksvergleich

Dateien: `de-08-neutral.mp4`

**Hinweis:** Normale Erklärung.

Das ist genau der Punkt, den ich euch zeigen möchte. Wir haben hier zwei Möglichkeiten, die auf den ersten Blick zum gleichen Ergebnis führen. Wenn wir aber genauer hinsehen, erkennen wir einen entscheidenden Unterschied. Und dieser Unterschied verändert die gesamte Architektur unseres Systems.

## DE-08-ENTHUSIASTIC – Ausdrucksvergleich

Dateien: `de-08-enthusiastic.mp4`

**Hinweis:** Du hast eine elegante Lösung entdeckt.

Das ist genau der Punkt, den ich euch zeigen möchte. Wir haben hier zwei Möglichkeiten, die auf den ersten Blick zum gleichen Ergebnis führen. Wenn wir aber genauer hinsehen, erkennen wir einen entscheidenden Unterschied. Und dieser Unterschied verändert die gesamte Architektur unseres Systems.

## DE-08-SERIOUS – Ausdrucksvergleich

Dateien: `de-08-serious.mp4`

**Hinweis:** Eine falsche Entscheidung hätte Konsequenzen.

Das ist genau der Punkt, den ich euch zeigen möchte. Wir haben hier zwei Möglichkeiten, die auf den ersten Blick zum gleichen Ergebnis führen. Wenn wir aber genauer hinsehen, erkennen wir einen entscheidenden Unterschied. Und dieser Unterschied verändert die gesamte Architektur unseres Systems.

## DE-08-CRITICAL – Ausdrucksvergleich

Dateien: `de-08-critical.mp4`

**Hinweis:** Du widersprichst einem Irrtum.

Das ist genau der Punkt, den ich euch zeigen möchte. Wir haben hier zwei Möglichkeiten, die auf den ersten Blick zum gleichen Ergebnis führen. Wenn wir aber genauer hinsehen, erkennen wir einen entscheidenden Unterschied. Und dieser Unterschied verändert die gesamte Architektur unseres Systems.

## DE-08-CALM – Ausdrucksvergleich

Dateien: `de-08-calm.mp4`

**Hinweis:** Erkläre geduldig.

Das ist genau der Punkt, den ich euch zeigen möchte. Wir haben hier zwei Möglichkeiten, die auf den ersten Blick zum gleichen Ergebnis führen. Wenn wir aber genauer hinsehen, erkennen wir einen entscheidenden Unterschied. Und dieser Unterschied verändert die gesamte Architektur unseres Systems.

## DE-08-SURPRISED – Ausdrucksvergleich

Dateien: `de-08-surprised.mp4`

**Hinweis:** Das Ergebnis widerspricht deiner Erwartung.

Das ist genau der Punkt, den ich euch zeigen möchte. Wir haben hier zwei Möglichkeiten, die auf den ersten Blick zum gleichen Ergebnis führen. Wenn wir aber genauer hinsehen, erkennen wir einen entscheidenden Unterschied. Und dieser Unterschied verändert die gesamte Architektur unseres Systems.

## DE-09 – Freier Whiteboard-Vortrag

Dateien: `de-09-whiteboard-free.mp4`

**Hinweis:** Drei bis fünf Minuten frei erklären, zeichnen, zeigen, Position wechseln und Denkpausen lassen.

Freier Vortrag, kein festgelegter Text.
