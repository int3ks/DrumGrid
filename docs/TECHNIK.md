# Technische Notizen

## Aufbau

| Datei | Inhalt |
|---|---|
| `plugins/DrumGrid/src/DrumGrid.cpp` | Plugin: Parameter, Sequencer, MIDI, Stimmen, Speichern/Laden |
| `plugins/DrumGrid/src/DrumKit.h` | Synthese der 16 eingebauten Sounds |
| `plugins/DrumGrid/src/SampleLoader.h` | Laden eigener WAVs, `samples.txt`, `DrumGrid-Info.txt` |
| `plugins/DrumGrid/ui.json` | Touchscreen-Seiten (das SDK erzeugt daraus die Skins) |
| `plugins/DrumGrid/plugin.json` | Metadaten für die MPC |
| `plugins/DrumGrid/Content/` | Wird 1:1 in den Plugin-Ordner kopiert |
| `plugins/DrumGrid/README.md` | Bedienungsanleitung, liegt jedem Release-Zip bei |
| `scripts/build.sh` | Build, Test und Zip mit dem offiziellen SDK |
| `.github/workflows/build.yml` | CI und Releases |

## Threads und Echtzeit

- Alles, was Speicher anlegt oder Dateien liest (Synthese des Kits, WAV-Dateien, Info-Datei), passiert einmal im Konstruktor, nie in `process()`.
- Pattern-Bits (16 × `uint64_t`) und Velocities (16 × 64 Bytes) sind Atomics, weil Touchscreen, MIDI und Projekt-Laden aus verschiedenen Threads schreiben.
- Ein geladener Zustand wird in `loadExtraState()` zwischengespeichert und in `reset()` übernommen, das das Framework danach im Audio-Thread aufruft.
- Die acht `Step`- und `Vel`-Parameter spiegeln nur die gewählte Lane/Page. Ändert sich Lane oder Page oder ein Step per MIDI, werden sie neu gesetzt und die Anzeige aktualisiert (`requestDisplayUpdate()`, höchstens einmal pro Block).

## Sequencer

- Der Takt kommt aus `ctx.transport` (PPQ-Position und Tempo der MPC). Steht der Transport, läuft der Sequencer nicht.
- Ein Step ist eine 16tel. Für jedes Sample im Block wird der absolute 16tel-Index berechnet; wechselt er, werden die Steps sample-genau ausgelöst.
- Swing verlängert die erste 16tel jedes Paares und verkürzt die zweite (0–50 %).
- Der Step im Pattern ist `absoluter Index mod Length`, also an der Taktposition der MPC ausgerichtet.

## Stimmen

- Zwei Stimmen pro Lane. Beim Neuanschlag blendet die alte in 2 ms aus, während die neue startet, damit es nicht klickt.
- Die Closed Hat würgt die Open Hat ab (8 ms Ausblenden).
- Tune ändert die Abspielgeschwindigkeit (lineare Interpolation), Decay legt eine Exponentialkurve über den Sound.
- Summe × Master × 0,7, dann ein weicher Limiter ab 0,8, damit gestapelte Schläge nie über 1,0 gehen.

## MIDI

| Eingang | Wirkung |
|---|---|
| Kanal 1–15, Noten 36–51 | Lanes 1–16 anspielen (andere Noten wiederholen sich alle 16 Halbtöne) |
| Kanal 16, Noten 36–99 | Steps 1–64 der gewählten Lane umschalten; die Velocity wird beim Einschalten gespeichert |
| All Notes Off / All Sound Off | alle Stimmen stumm |

Step-Nummer (ab 0) aus Pad `p` (0–15) und Quadrant `q` (0 = oben links, 1 = oben rechts, 2 = unten links, 3 = unten rechts):

`step = ((p / 4) * 2 + q / 2) * 8 + (p % 4) * 2 + q % 2`

Die MPC verwirft MIDI, das ein Plugin sendet. Pad-LEDs lassen sich darüber also nicht ansteuern, und das SDK bietet dafür auch sonst keine Schnittstelle.

## Speicherformat

Der Framework-Chunk speichert alle Parameter über ihre `id`. Dazu kommt DrumGrids Zusatzblock: Magic `DRGD`, Version 1, 16 × `uint64_t` Pattern, 16 × 64 Velocity-Bytes. Neue Parameter immer hinten anhängen und IDs nie ändern, sonst passen alte Projekte nicht mehr.

## Versionsnummer

`plugin.json` (`1.1.0`) und `info.version` in `DrumGrid.cpp` (`1100` = Major × 1000 + Minor × 100 + Patch) müssen zusammenpassen, und `CHANGELOG.md` braucht einen Abschnitt `## 1.1.0`. `scripts/build.sh` prüft das.
