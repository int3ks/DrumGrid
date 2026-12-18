# Changelog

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
