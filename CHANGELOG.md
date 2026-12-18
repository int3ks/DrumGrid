# Changelog

## 1.2.0
- **8×8-Pad-Raster (experimentell):** Neuer Pads-Modus „Steps“. Mit MPE sendet die MPC zu jedem Anschlag die Position auf dem Pad; DrumGrid erkennt daraus, welches Viertel getroffen wurde, sodass die 16 Pads 64 Steps der gewählten Lane schalten. Ohne MPE schaltet jedes Pad einen von 16 Steps.
- Neue Seite **GRID**: alle 64 Steps der gewählten Lane als 8×8-Raster (2×2 Zellen pro Pad) mit Lauflicht, dazu die Pad-Einstellungen und zwei Monitore („Pad In“, „Pad XY“), die zeigen, was die MPC beim letzten Anschlag geschickt hat.
- Einstellungen für das Raster: Pad Note (erste Pad-Note), Pad Order (Pad 1 unten oder oben), Pad Axes und Pad Flip (Richtung von X/Y).
- **Drive** pro Lane (Seite DRIVE) und auf der Summe, dazu **Bus Tone** (Tiefpass), beides auf der neuen Seite FX. Der Drive macht den Sound dichter, ohne den Pegel springen zu lassen.
- MPE-Unterstützung (MPE-Knopf oben rechts auf STEPS); Pads spielen im Modus „Play“ wie bisher.
- Seiten nach Spalten geordnet (Q-Link-Gruppen sind jetzt Spalten).
- Neuer automatischer Test für die Pad-Logik (`tests/pad_grid_test.cpp`), läuft in der Pipeline mit.
- Releases entstehen automatisch, sobald auf `main` eine neue Version steht.

## 1.1.0
- Neues eingebautes Kit: 16 909-inspirierte Sounds, die beim Laden des Plugins synthetisiert werden. Alle klingen sauber bis zur Stille aus (vorher wurden die Samples bei hohem Pegel hart abgeschnitten, das gab Klicks und Rauschen).
- Eigene Samples: `Content/Samples/<lane>.wav` ersetzt den Sound einer Lane; `Content/samples.txt` kann jeder Lane eine beliebige WAV-Datei zuweisen, auch per absolutem Pfad (z.B. auf der MPC-Festplatte). WAV 8/16/24/32 Bit oder Float, Mono oder Stereo, beliebige Samplerate, max. 10 s.
- Beim Laden schreibt das Plugin `DrumGrid-Info.txt` in seinen Ordner: welche Samples geladen wurden, Fehler, und welche Laufwerke/Ordner es auf der MPC sieht.
- Neue Seiten TUNE (±12 Halbtöne) und DECAY (5–100 %) pro Lane.
- Kein Klicken mehr beim Neuanschlagen einer Lane (kurzes Ausblenden der alten Stimme); die Closed Hat würgt die Open Hat ab.
- Lautstärke: rund 12 dB lauter als 1.0.2, mit sanftem Limiter gegen Übersteuern. Kick, Snare und Clap in der Mitte, der Rest leicht im Stereobild verteilt.
- Per MIDI (Kanal 16) gesetzte Steps werden jetzt auch an den Touchscreen gemeldet (auf Hardware noch ungetestet).
- Noten außerhalb von 36–51 spielen ebenfalls Lanes (Wiederholung alle 16 Halbtöne).
- Plugin-Binary von ca. 850 KB auf ca. 330 KB verkleinert (keine eingebetteten Sampledaten mehr).
- Build-Skript `scripts/build.sh` und GitHub-Actions-Pipeline: jeder Push baut und testet, ein Tag `v*` erzeugt ein Release mit fertigem MPC-Zip.

## 1.0.2
- 16 eigene 909-inspirierte One-Shot-Samples statt der einfachen Synth-Stimmen.

## 1.0.1
- MPCe: 16 Pads × 4 Quadranten werden per MIDI auf ein zusammenhängendes 8×8-Step-Raster abgebildet.

## 1.0.0
- Erste Version.
