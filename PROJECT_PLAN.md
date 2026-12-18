# DrumGrid – Projektplan

## 1. Ziel
Ein eigenständiges Instrument-Plugin mit Step-Sequencer und eigener Audioerzeugung für die MPC Live III.

## 2. Architektur
- Plugin-Host-Schnittstelle gemäß inMusic MPC Plugin Builder SDK
- Sequencer-Kern unabhängig von der UI
- 16 Drum-Lanes
- Pattern-Länge: 16 / 32 / 64 Steps
- Pro Step: Aktiv/Inaktiv und Velocity
- Tempo-Synchronisation und Swing
- Audio-Engine mit internen Drum-Stimmen

## 3. Bedienung
Die MPC-Touchscreen-Oberfläche dient zur Auswahl von Lane, Sound und Pattern.
Das Launchpad Mini MK3 dient zur Eingabe der Steps der aktuell ausgewählten Lane.

## 4. Launchpad-Mapping
| Patternlänge | Launchpad-Belegung |
|---|---|
| 16 Steps | Reihen 1–2 |
| 32 Steps | Reihen 1–4 |
| 64 Steps | Reihen 1–8 |

Ein Pad-Druck toggelt den zugehörigen Step.

## 5. Offene technische Prüfungen
- USB-MIDI-Eingang des Launchpad Mini MK3 am MPC-Plugin
- RGB-LED-Ausgabe / direkter USB-Zugriff
- Verhalten bei Gerätewechsel und erneutem Verbinden
- Velocity-Erkennung über Pad-Druck, sofern verfügbar
- Zugriff auf MPC-interne Sample-Browser und Factory-Library

Diese Funktionen dürfen erst nach einem Hardwaretest als unterstützt gelten.

## 6. Meilensteine
1. SDK-Beispiel bauen und auf der MPC laden
2. Minimalen DrumGrid-Plugin-Prototyp erstellen
3. Interne Drum-Synthese und Sequencer implementieren
4. MPC-Oberfläche und Pattern-Verwaltung ergänzen
5. Launchpad-Eingabe testen und integrieren
6. Stabilität, Timing und Performance optimieren
