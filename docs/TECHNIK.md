# Technische Notizen

## Aufbau

| Datei | Inhalt |
|---|---|
| `plugins/DrumGrid/src/DrumGrid.cpp` | Plugin: Parameter, Pattern, Sequencer, PLAY-Modus, MIDI, Stimmen, Speichern/Laden |
| `plugins/DrumGrid/src/DrumKit.h` | Synthese der 16 eingebauten Sounds |
| `plugins/DrumGrid/src/SampleLoader.h` | Laden eigener WAVs, `samples.txt`, `DrumGrid-Info.txt` |
| `plugins/DrumGrid/ui.json` | Touchscreen-Seiten (das SDK erzeugt daraus die Skins); wird von `art.py` erzeugt |
| `plugins/DrumGrid/art.py` | erzeugt `assets/` (Raster-Grafiken) und `ui.json`; braucht Pillow |
| `scripts/patch_skin.py` | legt nach dem Build unsichtbare Buttons über die Rasterzellen (siehe „GRID-Seite“) |
| `plugins/DrumGrid/plugin.json` | Metadaten für die MPC |
| `plugins/DrumGrid/Content/` | Wird 1:1 in den Plugin-Ordner kopiert |
| `plugins/DrumGrid/README.md` | Bedienungsanleitung, liegt jedem Release-Zip bei |
| `scripts/build.sh` | Build, Skin-Patch, Tests und Zip mit dem offiziellen SDK |
| `tests/pad_grid_test.cpp` | lädt das Plugin über VST2 und prüft Pattern, Raster, Pads, PLAY-Modus, SOUND-Seite, Speichern |
| `.github/workflows/build.yml` | CI und Releases |

## Daten

- 16 Pattern × 16 Lanes × 64 Steps: Bits als `std::atomic<uint64_t> bits_[16][16]`, Velocities als `std::atomic<uint8_t> vel_[16][16][64]`, Länge pro Pattern `lengths_[16]` (1–64).
- Touchscreen, MIDI und Projekt-Laden schreiben aus verschiedenen Threads, darum Atomics.
- Ein geladener Zustand wird in `loadExtraState()` zwischengespeichert und in `reset()` übernommen, das das Framework danach im Audio-Thread aufruft.
- Alles, was Speicher anlegt oder Dateien liest (Kit-Synthese, WAV-Dateien, Info-Datei), passiert einmal im Konstruktor, nie in `process()`.

## Parameter

- Pro Lane zehn Klangparameter (`level_N`, `tune_N`, `decay_N`, `drive_N` mit den IDs aus 1.x, neu `pan_N`, `mute_N`, `start_N`, `cutoff_N`, `reso_N`, `velsens_N`), automatisierbar und vom Framework gespeichert.
- Die SOUND-Seite zeigt sie über zehn Spiegel-Parameter (`snd_level` …) für die Lane `snd_lane`. Ein Spiegel schreibt in den Parameter seiner Lane, ein Lane-Parameter (Automation, Laden) in den Spiegel, wenn seine Lane gezeigt wird. Kopiert wird der normalisierte Wert, und nur wenn er sich unterscheidet; so pendelt nichts hin und her.
- `pat_length` spiegelt die Länge des gewählten Patterns.
- Das Framework speichert Parameter über ihre `id`, die Reihenfolge zählt nur für Host-Automation. Neue Parameter trotzdem hinten anhängen (vor die MPE-Parameter, die `enableMpe()` als letzte anhängt).

## Sequencer

- Ein Step ist eine 16tel. Swing verlängert die erste 16tel jedes Paares und verkürzt die zweite (0–50 %).
- **EDIT:** Läuft der MPC-Transport, spielt das gewählte Pattern im Takt: Step = absoluter 16tel-Index (aus `ctx.transport.ppqPos`) mod Länge.
- **PLAY:** Ein `Player` pro Pattern. Der Anschlag setzt seine Zeit auf 0; pro Sample wächst sie um `bpm / (60 · fs)` Viertel, und bei jedem neuen Step-Index spielt der Step. Am Ende: Fire hört auf, Gate wiederholt solange gehalten, Loop wiederholt. Tempo von der MPC, ohne Tempo-Angabe 120 BPM. Mono beendet beim Abfeuern alle anderen Player.
- Wechsel nach EDIT stoppt alle Player.

## Stimmen

- Zwei Stimmen pro Lane. Beim Neuanschlag blendet die alte in 2 ms aus, während die neue startet, damit es nicht klickt.
- Die Closed Hat würgt die Open Hat ab (8 ms Ausblenden).
- Tune ändert die Abspielgeschwindigkeit (lineare Interpolation), Start setzt den Startpunkt, Decay legt eine Exponentialkurve über den Rest des Sounds.
- Velocity: `Pegel = 1 − VelSens · (1 − v)`.
- Signalweg: Stimme → Filter (Tiefpass, State Variable Filter in TPT-Form, Koeffizienten pro Block) → Lane-Drive → Level/Mute und Panorama (konstante Leistung) → Summe × 0,7 → Bus Drive → Bus Tone (One-Pole-Tiefpass) → Master → weicher Limiter ab 0,8.
- Drive: `tanh(g·x)` mit `g = 1 + 23·amount²` und Ausgleich `1 / (tanh(g)·g^0,15)`. Unter 12 % wird zwischen trocken und gesättigt überblendet, bei 0 % ist er aus. Kein Oversampling.
- Filterzustände unter 1e-15 werden pro Block auf 0 gesetzt (keine winzigen Werte beim Ausklingen).

## MIDI und Pads

| Eingang | Wirkung |
|---|---|
| Note − Pad Note = 0…15, PLAY | Pattern 1–16 abfeuern; Note-Off beendet es bei Gate |
| Note − Pad Note = 0…15, EDIT mit MPE | Pad 0–15; Viertel aus Pitch Bend (X) und CC 74 (Y) des Notenkanals → Zelle im 8×8-Raster |
| Note − Pad Note = 0…15, EDIT ohne MPE | Pad schaltet Zelle `(Pad Bank − 1) · 16 + Pad in Rasterreihenfolge` |
| Note − Pad Note = 16…31 | Sound 1–16 direkt spielen (beide Modi) |
| EDIT, MPE aus, Kanal 16, Noten 36–99 | Controller-Belegung: vier Noten pro Pad (TL, TR, BL, BR), Pads zeilenweise von oben links |
| Pitch Bend, CC 74 | pro Kanal gemerkt (die MPC schickt sie bei MPE direkt vor der Note) |
| All Notes Off / All Sound Off | alle Player und Stimmen stumm |

Quadrant: `x = bend` (−1…1), `y = slide·2 − 1` (−1…1, + = oben), ggf. getauscht (Pad Axes) und gespiegelt (Pad Flip); oben = `y ≥ 0`, rechts = `x ≥ 0`.

Pad → Raster: Die MPC zählt Pad 1 unten links, Pad 16 oben rechts. Bei „Pad Order = 1 Bottom“ ist die Pad-Reihe im Raster `3 − (pad / 4)`, die Spalte `pad % 4`. Zelle (ab 0) aus Raster-Pad `p` (zeilenweise von oben links) und Quadrant `q` (0 = TL, 1 = TR, 2 = BL, 3 = BR):

`zelle = ((p / 4) * 2 + q / 2) * 8 + (p % 4) * 2 + q % 2`

Zelle → Lane und Step (Layout mit `L` = 1, 2, 4, 8 Lanes, `Zeilen pro Lane = 8 / L`, `Steps pro Lane = 64 / L`):

```
block = zeile / (8 / L)              Lane = (Lane-Parameter − 1 + block) mod 16
step  = Seite · (64 / L) + (zeile mod (8 / L)) · 8 + spalte
```

Steps ≥ Länge des Patterns sind „hinter dem Ende“ und lassen sich nicht schalten.

Die MPC verwirft MIDI, das ein Plugin sendet. Pad-LEDs lassen sich darüber also nicht ansteuern, und das SDK bietet dafür auch sonst keine Schnittstelle.

## GRID-Seite

- 64 Int-Parameter `cell_1`–`cell_64` („Cell n“, 0–5) zeigen die Zellen: 0 aus (Farbe A), 1 aus (Farbe B), 2 hinter dem Ende, 3 an (A), 4 an (B), 5 „gerade angetippt“. Die Farbe wechselt von Lane-Block zu Lane-Block. Jede Zelle ist ein Bild mit sechs Frames, das seinem Parameter folgt.
- **Antippen:** Bilder nehmen auf der MPC keine Berührungen an, und der SDK-Generator kann keine anklickbaren Bilder erzeugen. `scripts/patch_skin.py` legt deshalb nach dem Build über jede Zelle einen unsichtbaren Button (`hit_area.png` des Kits, `numButtonsInGroup` 1) mit demselben Parameter. Die MPC lässt so einen Button leuchten, solange der Parameter in der oberen Hälfte steht, und schreibt beim Tippen das andere Ende: 0 auf eine leuchtende Zelle, 5 auf eine dunkle. Das Plugin liest jeden Wert ≥ 3 als „Step an“, < 3 als „Step aus“, und schreibt im nächsten Audio-Block den echten Zustand zurück. Weil der Zustand immer dasselbe sagt wie das Pattern, ändert das Wiederherstellen eines Projekts oder ein Neu-Zeichnen nichts.
- Zurückgeschrieben wird erst im nächsten Block, nicht sofort: Das SDK ermittelt beim Build die Art jedes Parameters, indem es Werte setzt und die Anzeige liest; bei sofortigem Zurückschreiben hielte es die Zellen für Ein/Aus-Schalter.
- `Play Row` (0–15) und `Play Col` (0–8) treiben die Lauflicht-Balken. Der Zeilen-Balken hat einen Frame pro Zeile und Layout (1x64: 8, 2x32: 4 Paare, 4x16: 2 Vierergruppen, 8x8: alle). Sie werden im Audio-Thread gesetzt, **ohne** Host-Benachrichtigung; ob die MPC sie trotzdem neu zeichnet, muss sich auf dem Gerät zeigen.
- Der Streifen rechts vom Raster folgt `Layout` und zeigt die Lane-Blöcke.
- `Pad In` / `Pad XY` / `Playing` sind Monitore: ihr Wert ist nur ein Zähler, der Text kommt aus `formatValue()`.

## Speicherformat

Der Framework-Chunk speichert alle Parameter über ihre `id`. Dazu kommt DrumGrids Zusatzblock: Magic `DRGD`, Version 2, 16 Längen (je 1 Byte), 16 × 16 `uint64_t` Bits, 16 × 16 × 64 Velocity-Bytes. Version 1 (DrumGrid 1.x: 16 `uint64_t`, 16 × 64 Velocities) wird als Pattern 1 geladen.

## Versionsnummer

`plugin.json` (`2.0.0`) und `info.version` in `DrumGrid.cpp` (`2000` = Major × 1000 + Minor × 100 + Patch) müssen zusammenpassen, und `CHANGELOG.md` braucht einen Abschnitt `## 2.0.0`. `scripts/build.sh` prüft das.
