# Technische Notizen

## Aufbau

| Datei | Inhalt |
|---|---|
| `plugins/DrumGrid/src/DrumGrid.cpp` | Plugin: Parameter, Sequencer, MIDI, Stimmen, Speichern/Laden |
| `plugins/DrumGrid/src/DrumKit.h` | Synthese der 16 eingebauten Sounds |
| `plugins/DrumGrid/src/SampleLoader.h` | Laden eigener WAVs, `samples.txt`, `DrumGrid-Info.txt` |
| `plugins/DrumGrid/ui.json` | Touchscreen-Seiten (das SDK erzeugt daraus die Skins); wird von `art.py` erzeugt |
| `plugins/DrumGrid/art.py` | erzeugt `assets/` (Grid-Grafiken) und `ui.json`; braucht Pillow |
| `plugins/DrumGrid/plugin.json` | Metadaten für die MPC |
| `plugins/DrumGrid/Content/` | Wird 1:1 in den Plugin-Ordner kopiert |
| `plugins/DrumGrid/README.md` | Bedienungsanleitung, liegt jedem Release-Zip bei |
| `scripts/build.sh` | Build, Test und Zip mit dem offiziellen SDK |
| `tests/pad_grid_test.cpp` | lädt das Plugin über VST2 und prüft die Pad-/Raster-Logik |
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
- Signalweg: Stimme → Lane-Drive → Lane-Level und Panorama → Summe × 0,7 → Bus Drive → Bus Tone (One-Pole-Tiefpass) → Master → weicher Limiter ab 0,8.
- Drive: `tanh(g·x)` mit `g = 1 + 23·amount²` und Ausgleich `1 / (tanh(g)·g^0,15)`, damit Vollpegel-Spitzen ungefähr bleiben. Unter 12 % wird zwischen trocken und gesättigt überblendet, bei 0 % ist er aus. Der Bus wird vor der Kurve ×2 und danach ×0,5 skaliert, weil auf der Summe weniger Pegel anliegt. Kein Oversampling; bei Hi-Hats mit viel Drive ist leichtes Aliasing möglich.

## MIDI und Pads

| Eingang | Wirkung |
|---|---|
| Pads „Play“: Noten ab „Pad Note“ (36) | Lanes 1–16 anspielen (wiederholt sich alle 16 Halbtöne) |
| Pads „Steps“ mit MPE | Note − Pad Note = Pad 0–15; Quadrant aus Pitch Bend (X) und CC 74 (Y) des Notenkanals → Step im 8×8-Raster |
| Pads „Steps“ ohne MPE | Pad n schaltet Step `(Page / 2) · 16 + n` |
| MPE aus, Kanal 16, Noten 36–99 | Controller-Belegung: vier Noten pro Pad (TL, TR, BL, BR), Pads zeilenweise von oben links |
| Pitch Bend, CC 74 | pro Kanal gemerkt (die MPC schickt sie bei MPE direkt vor der Note) |
| All Notes Off / All Sound Off | alle Stimmen stumm |

Quadrant: `x = bend` (−1…1), `y = slide·2 − 1` (−1…1, + = oben), ggf. getauscht (Pad Axes) und gespiegelt (Pad Flip); oben = `y ≥ 0`, rechts = `x ≥ 0`.

Pad → Raster: Die MPC zählt Pad 1 unten links, Pad 16 oben rechts. Bei „Pad Order = 1 Bottom“ ist die Raster-Zeile `3 − (pad / 4)`, die Spalte `pad % 4`. Step (ab 0) aus Raster-Pad `p` (zeilenweise von oben links) und Quadrant `q` (0 = TL, 1 = TR, 2 = BL, 3 = BR):

`step = ((p / 4) * 2 + q / 2) * 8 + (p % 4) * 2 + q % 2`

Die MPC verwirft MIDI, das ein Plugin sendet. Pad-LEDs lassen sich darüber also nicht ansteuern, und das SDK bietet dafür auch sonst keine Schnittstelle.

## GRID-Seite

- 64 Bool-Parameter `G1`–`G64` spiegeln das Pattern der gewählten Lane. Jede Zelle ist ein Bild mit zwei Frames, das seinem Parameter folgt (`art` in `ui.json`). Setzt der Host einen `G`-Parameter, ändert sich das Pattern ebenfalls.
- `Play Row` / `Play Col` (0 = gestoppt, 1–8) treiben die zwei Lauflicht-Balken. Sie werden pro Step im Audio-Thread gesetzt, **ohne** Host-Benachrichtigung. Ob die MPC sie trotzdem neu zeichnet, muss sich auf dem Gerät zeigen.
- `Pad In` / `Pad XY` sind Monitore: ihr Wert ist nur ein Zähler, der Text kommt aus `formatValue()`. Nach jedem Pad-Anschlag wird einmal `requestDisplayUpdate()` aufgerufen.
- Die MPE-Parameter hängt `enableMpe()` hinter alle eigenen Parameter; `plugin.json` hat `"supportsMPE": true`.

## Speicherformat

Der Framework-Chunk speichert alle Parameter über ihre `id`. Dazu kommt DrumGrids Zusatzblock: Magic `DRGD`, Version 1, 16 × `uint64_t` Pattern, 16 × 64 Velocity-Bytes. Neue Parameter immer hinten anhängen und IDs nie ändern, sonst passen alte Projekte nicht mehr.

## Versionsnummer

`plugin.json` (`1.2.0`) und `info.version` in `DrumGrid.cpp` (`1200` = Major × 1000 + Minor × 100 + Patch) müssen zusammenpassen, und `CHANGELOG.md` braucht einen Abschnitt `## 1.2.0`. `scripts/build.sh` prüft das.
