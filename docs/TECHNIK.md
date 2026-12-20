# Technische Notizen

## Aufbau

| Datei | Inhalt |
|---|---|
| `plugins/DrumGrid/src/DrumGrid.cpp` | Plugin: Parameter, Pattern, Sequencer, Trigger-Noten, MIDI, Stimmen, Speichern/Laden |
| `plugins/DrumGrid/src/DrumKit.h` | Synthese der 16 eingebauten Sounds |
| `plugins/DrumGrid/src/SampleLoader.h` | Laden eigener WAVs, `samples.txt`, `DrumGrid-Info.txt` |
| `plugins/DrumGrid/src/SampleBrowser.h` | listet die WAV-Dateien im Content-Ordner (SOUND: Sample) |
| `plugins/DrumGrid/ui.json` | Touchscreen-Seiten (das SDK erzeugt daraus die Skins); wird von `art.py` erzeugt |
| `plugins/DrumGrid/art.py` | erzeugt `assets/` (Raster- und Pad-Grafiken), `ui.json` und `skin_buttons.json`; braucht Pillow und die Schriften des SDK (`.sdk/tools/fonts`) |
| `scripts/patch_skin.py` | legt nach dem Build unsichtbare Buttons über die Rasterzellen und fügt die Pattern-Pads hinzu (siehe „GRID-Seite“, „PATTERN-Seite“) |
| `plugins/DrumGrid/plugin.json` | Metadaten für die MPC |
| `plugins/DrumGrid/Content/` | Wird 1:1 in den Plugin-Ordner kopiert |
| `plugins/DrumGrid/README.md` | Bedienungsanleitung, liegt jedem Release-Zip bei |
| `scripts/build.py` | Build, Skin-Patch, Tests und Zip mit dem offiziellen SDK (Windows, macOS, Linux) |
| `scripts/dev.py` | baut und installiert direkt per SSH auf der MPC oder in MPC 3 Desktop |
| `tests/pad_grid_test.cpp` | lädt das Plugin über VST2 und prüft Pattern, Raster, Tastatur, Velocity, Modi Edit/Sound, Trigger-Noten C-1 … B0, Top Lane, Lane-Farben, Clear Lane, Reverb-/Delay-Sends, Sample-Auswahl (mit Test-Plugin-Ordner über `MPC_PLUGIN_FOLDER`), SOUND-Seite, Speichern |
| `.github/workflows/build.yml` | CI und Releases |

## Daten

- 16 Pattern-Speicherplätze (`kPatternSlots`, alle gespeichert), davon 14 benutzt (`kPatterns`, eine weiße Taste C-1 … B0 je Pattern) × 16 Lanes × 64 Steps: Bits als `std::atomic<uint64_t> bits_[16][16]`, Velocities als `std::atomic<uint8_t> vel_[16][16][64]`, Länge pro Pattern `lengths_[16]` (1–64).
- Touchscreen, MIDI und Projekt-Laden schreiben aus verschiedenen Threads, darum Atomics.
- Ein geladener Zustand wird in `loadExtraState()` zwischengespeichert und in `reset()` übernommen, das das Framework danach im Audio-Thread aufruft.
- Kit-Synthese, Content-WAVs und Info-Datei: einmal im Konstruktor. Samples aus dem Content-Ordner: im Worker-Thread (siehe „Samples aus Content“). Nie in `process()`.

## Parameter

- Pro Lane zehn Klangparameter (`level_N`, `tune_N`, `decay_N`, `drive_N` mit den IDs aus 1.x, neu `pan_N`, `mute_N`, `start_N`, `cutoff_N`, `reso_N`, `velsens_N`), automatisierbar und vom Framework gespeichert.
- Die SOUND-Seite zeigt sie über zehn Spiegel-Parameter (`snd_level` …) für die Lane `snd_lane`. Ein Spiegel schreibt in den Parameter seiner Lane, ein Lane-Parameter (Automation, Laden) in den Spiegel, wenn seine Lane gezeigt wird. Kopiert wird der normalisierte Wert, und nur wenn er sich unterscheidet; so pendelt nichts hin und her.
- `pat_length` spiegelt die Länge des gewählten Patterns.
- Das Framework speichert Parameter über ihre `id`, die Reihenfolge zählt nur für Host-Automation. Neue Parameter trotzdem hinten anhängen. In 2.1 sind die Pad-/MPE-Parameter aus 2.0 entfallen; die Indizes der Parameter dahinter haben sich dadurch verschoben (Automation aus 2.0 auf diesen Parametern zeigt woanders hin). `low_key` und `step_vel` stehen hinter den Zellen. In 2.3 sind `layout` und `grid_page` entfallen (die Indizes dahinter haben sich wieder verschoben); `mode` hat jetzt Edit/Select/Sound statt Edit/Play/Select, ein gespeichertes Play (normalisiert 0,5) wird zu Select. Neu am Ende: `pad_note`, `loop`, `row_label_1`–`row_label_8`. In 2.4 kommt `color_1`–`color_16` als elfter Block der Lane-Parameter dazu (mit Spiegel `snd_color`), `snd_folder` entfällt, `clear` steht am Ende; alles hinter den Lane-Blöcken hat neue Indizes. `pad_note` ist jetzt eine Auswahl C-2 … C6 (gespeicherter Wert 0 bleibt C-2). In 2.5 entfallen `low_key` und `pad_note` (die Indizes dahinter verschieben sich wieder); `mode` hat nur noch Edit/Sound (ein gespeichertes Select wird zu Sound), `grid_lane` heißt „Top Lane“ und ist eine Auswahl 0 … 15 statt 1 … 16 (ein alter Wert verrutscht um eine Lane), `clear` heißt „Clear Lane“, `pattern` geht bis 14. In 2.6 kommen am **Ende** dazu: `rev_size`, `rev_tone`, `dly_time`, `dly_feedback`, die Lane-Blöcke `reverb_1`–`16` und `delay_1`–`16` und die Spiegel `snd_reverb`, `snd_delay` und `pressure`; nichts davor verschiebt sich. Die SoundParams ab `kSpReverb` liegen deshalb in einem zweiten Bereich (`kLaneParams2`, `kSnd2`); `laneParam()`, `sndParam()`, `laneParamAt()` und `mirrorAt()` rechnen beide Bereiche um.

## Sequencer

- Ein Step ist eine 16tel. Swing verlängert die erste 16tel jedes Paares und verkürzt die zweite (0–50 %).
- **Loop** (`loop`, Standard aus): Läuft der MPC-Transport, spielt das gewählte Pattern im Takt: Step = absoluter 16tel-Index (aus `ctx.transport.ppqPos`) mod Länge. Aus, damit Clip und Arranger nur über Trigger-Noten spielen.
- **Trigger-Noten:** Ein `Player` pro Pattern, in jedem Mode aktiv. Der Anschlag setzt seine Zeit auf 0; pro Sample wächst sie um `bpm / (60 · fs)` Viertel, und bei jedem neuen Step-Index spielt der Step. Am Ende: Fire hört auf, Gate wiederholt solange gehalten, Loop wiederholt. Tempo von der MPC, ohne Tempo-Angabe 120 BPM. Mono beendet beim Abfeuern alle anderen Player.
- Ein Mode-Wechsel stoppt keine Player.

## Stimmen

- Zwei Stimmen pro Lane. Beim Neuanschlag blendet die alte in 2 ms aus, während die neue startet, damit es nicht klickt.
- Die Closed Hat würgt die Open Hat ab (8 ms Ausblenden).
- Tune ändert die Abspielgeschwindigkeit (lineare Interpolation), Start setzt den Startpunkt, Decay legt eine Exponentialkurve über den Rest des Sounds.
- Velocity: `Pegel = 1 − VelSens · (1 − v)`.
- Signalweg: Stimme → Filter (Tiefpass, State Variable Filter in TPT-Form, Koeffizienten pro Block) → Lane-Drive → Level/Mute und Panorama (konstante Leistung) → Summe × 0,7 → Bus Drive → Bus Tone (One-Pole-Tiefpass) → Master → weicher Limiter ab 0,8.
- Drive: `tanh(g·x)` mit `g = 1 + 23·amount²` und Ausgleich `1 / (tanh(g)·g^0,15)`. Unter 12 % wird zwischen trocken und gesättigt überblendet, bei 0 % ist er aus. Kein Oversampling.
- Filterzustände unter 1e-15 werden pro Block auf 0 gesetzt (keine winzigen Werte beim Ausklingen).

## Reverb und Delay (`Effects.h`)

- **Sends:** pro Lane `reverb_N` / `delay_N` (0–100 %), nach Level, Mute und Pan abgegriffen und pro Sample geglättet. Der Hall bekommt die Mono-Summe, das Delay stereo.
- **Reverb:** Freeverb-Aufbau, 8 gedämpfte Kammfilter und 4 Allpässe pro Seite, rechts 23 Samples länger; Längen mit der Samplerate skaliert. `Rev Size` → Rückkopplung 0,70–0,98, `Rev Tone` → Dämpfung.
- **Delay:** zwei `mpc::dsp::DelayLine` (4 s), Zeit = Notenwert aus `Dly Time` × 60 / BPM (ohne Tempo 120 BPM), gleitet in ~50 ms zu einer neuen Zeit; einpoliger Tiefpass (5 kHz) in der Rückkopplung, `Dly Feedback` bis 90 %.
- **Speicher:** alle Puffer werden in `prepare()` angelegt. Die Effekte laufen nur, solange eine Lane etwas schickt, und 12 s danach (`kFxTailSeconds`); dann werden sie geleert und kosten keine Rechenzeit.
- Die Rückwege laufen vor Bus Drive und Bus Tone in die Summe.

## MIDI

Alle Kanäle gleich; die MPC-Pads senden Noten wie ein Keyboard (MPC-Notennamen: C-1 = 12, C1 = 36). `whiteKeyIndex(note, root)`: weiße Taste `k` (ab 0) über `root` = Oktave · 7 + Index in C D E F G A H; schwarze Tasten und Noten unter `root` haben keinen Index. Feste Wurzeln: `kTriggerRoot` = 12 (C-1), `kStepRoot` = 36 (C1).

| Eingang | Wirkung |
|---|---|
| weiße Taste k < 14 ab C-1 (Noten 12 … 35) | Pattern k + 1 abfeuern (alle Modi); Note-Off beendet es bei Gate. Das passt zu MPC-Pads im Modus Notes, C Major, Start on root note (Pad n = n-te weiße Taste). |
| weiße Taste k < 16 ab C1, SOUND | Sound k + 1 spielen, `snd_lane` auf k setzen (die SOUND-Seite folgt) |
| weiße Taste k, EDIT | Zelle k (Rasterreihenfolge, `cellTarget()`) **einschalten** (`fetch_or`, nie aus); speichert die Anschlagstärke, auch bei einem schon eingeschalteten Step, setzt `Velocity` darauf und spielt den Sound. Ab C1 gibt es 54 weiße Tasten bis Note 127. Das gewählte Pattern ändert keine Taste, nur der Bildschirm. |
| Poly-Aftertouch (`0xA0`) auf eine gehaltene Trigger-Taste | `Player::pressure` = Wert / 127; in Pattern mit `pressures_[p]` = 1 spielen die folgenden Steps mit 0,1 + 0,9 · pressure statt mit dem Anschlag (`playerGain()`) |
| Kanal-Aftertouch (`0xD0`) | dasselbe für alle gehaltenen Trigger-Tasten |
| schwarze Tasten, Noten unter C-1 | nichts |
| All Notes Off / All Sound Off | alle Player und Stimmen stumm |

`Note In` merkt sich Note, Aktion und Ziel gepackt in einem `std::atomic<int>`; `formatValue()` macht daraus den Text.

**Velocity** (`step_vel`): `lastEdit_` merkt sich Pattern, Lane und Step des zuletzt eingeschalteten Steps (Bildschirm oder Taste). Ein neuer Wert von `step_vel` schreibt die Velocity dieses Steps, solange er an ist. Ein Pattern-Wechsel löscht `lastEdit_`. Bildschirm-Taps schalten mit dem Wert von `step_vel` ein.

Das Layout folgt aus der Länge des gewählten Patterns: `L` = 1 (33–64 Steps), 2 (17–32), 4 (9–16), 8 (1–8) Lanes; `Zeilen pro Lane = 8 / L`. `Top Lane` (`grid_lane`, Auswahl 0 … 15) ist die Lane der ersten Zeile, ohne Begrenzung auf ein volles Fenster: Zeilen mit Lane ≥ 16 sind „aus“ (`cellTarget()` liefert false, Zeilenname leer).

```
block = zeile / (8 / L)              Lane = Top Lane + block
step  = (zeile mod (8 / L)) · 8 + spalte
```

Eine Seitenumschaltung gibt es nicht mehr: Bei `L` Lanes passen genau `64 / L` Steps in eine Lane, mehr als die Länge erlaubt.

Steps ≥ Länge des Patterns sind „hinter dem Ende“ und lassen sich nicht schalten.

Die MPC verwirft MIDI, das ein Plugin sendet. Pad-LEDs lassen sich darüber also nicht ansteuern, und das SDK bietet dafür auch sonst keine Schnittstelle. Ob eine Note vom Pad oder vom Keyboard kommt, sieht das Plugin nicht (beides kommt auf Kanal 1 an, je nach MPC-Einstellung mit beliebigen Noten), und welche Seite die MPC gerade zeigt, auch nicht (das SDK hat keinen Handler fürs Anzeigen einer Seite). Live gespielte und vom Sequencer kommende Noten sind ebenfalls nicht zu unterscheiden: Das VST-Flag `kVstMidiEventIsRealtime` reicht das Framework nicht durch, und ob die MPC es setzt, ist unbekannt. Deshalb trennt DrumGrid Trigger und Bearbeitung über feste Notenbereiche (C-1 … B0 und ab C1). Die Pad-Einstellungen der MPC (Modus, Tonart, Oktave) kann ein Plugin nicht setzen.

## GRID-Seite

- 64 Int-Parameter `cell_1`–`cell_64` („Cell n“, 0–127) zeigen die Zellen in der Farbe ihrer Lane (`color_N`, 8 Farben): 0 hinter dem Ende, 1 + Farbe aus, 9–63 ungenutzt (gezeichnet wie 0), 64 + Farbe · 8 + Velocity-Stufe `min(7, (vel − 1) / 16)` an. Jede Zelle ist ein Bild mit 128 Frames, das seinem Parameter folgt. Alle „aus“-Zustände liegen in der unteren, alle „an“-Zustände in der oberen Hälfte; darauf beruht das Antippen.
- **Antippen:** Bilder nehmen auf der MPC keine Berührungen an, und der SDK-Generator kann keine anklickbaren Bilder erzeugen. `scripts/patch_skin.py` legt deshalb nach dem Build über jede Zelle einen unsichtbaren Button (`hit_area.png` des Kits, `numButtonsInGroup` 1) mit demselben Parameter. Die MPC lässt so einen Button leuchten, solange der Parameter in der oberen Hälfte steht, und schreibt beim Tippen das andere Ende: 0 auf eine leuchtende Zelle, 31 auf eine dunkle. Das Plugin liest jeden Wert ≥ 64 als „Step an“, < 64 als „Step aus“, und schreibt im nächsten Audio-Block den echten Zustand zurück. Weil der Zustand immer dasselbe sagt wie das Pattern, ändert das Wiederherstellen eines Projekts oder ein Neu-Zeichnen nichts.
- Zurückgeschrieben wird erst im nächsten Block, nicht sofort: Das SDK ermittelt beim Build die Art jedes Parameters, indem es Werte setzt und die Anzeige liest; bei sofortigem Zurückschreiben hielte es die Zellen für Ein/Aus-Schalter.
- **Lauflicht im Raster:** `updatePlayhead()` merkt sich den laufenden Step des gewählten Patterns in `playheadStep_` und setzt bei jedem Wechsel `gridDirty_`; `refreshGrid()` schreibt dann nur die geänderten Zellen und meldet sie der MPC (`requestDisplayUpdate()`). Zellwerte: 0 hinter dem Ende, 1 + Farbe aus, 9 + Farbe aus unter dem Lauflicht, 64 + Farbe · 7 + Velocity-Stufe (0–6) an, 120 + Farbe an unter dem Lauflicht. Alles ≥ 64 gilt als an, so schaltet ein Tap auch unter dem Lauflicht richtig.
- `Play Row` (0–15) und `Play Col` (0–8) treiben die Lauflicht-Balken. Der Zeilen-Balken hat einen Frame pro Zeile und Layout (1 Lane: 8, 2 Lanes: 4 Paare, 4 Lanes: 2 Vierergruppen, 8 Lanes: alle). Sie werden im Audio-Thread gesetzt, **ohne** Host-Benachrichtigung; ob die MPC sie trotzdem neu zeichnet, muss sich auf dem Gerät zeigen.
- Links vom Raster zeigen acht Bilder an `row_label_1`–`row_label_8` (0–128, 129 Frames) Nummer und Name der Lane in der ersten Zeile jedes Lane-Blocks, den Namen in der Lane-Farbe: 1 + Lane · 8 + Farbe; 0 = leer. `refreshGrid()` setzt sie mit den Zellen; eine Farbänderung setzt `gridDirty_`.
- **Pro Pattern:** Länge (`lengths_`), Trigger (`triggers_`) und Pressure (`pressures_`). Die Regler `Length`, `Trigger` und `Pressure` sind Spiegel des gewählten Patterns: Ein Wert vom Regler geht in das gewählte Pattern, ein Pattern-Wechsel schreibt die Werte zurück (`syncPatternMirrors()`).
- **Clear Lane** (`clear`, Bool): Der Button ist im Skin momentan (`patch_skin.py` setzt den Handle auf `ResetOnGestureEnd/Parameter N`). `parameterChanged()` setzt bei Wert ≥ 0,5 `clearRequest_`; `process()` löscht dann im gewählten Pattern Bits und Velocities der Lane `clearTarget_` (`clearLane()`) und setzt den Parameter selbst auf aus, falls die MPC das nicht tut. `clearTarget_` ist die Lane der letzten Rasteränderung (Tap ein/aus, Taste in Edit); ein Wechsel von Pattern oder Top Lane und ein Sound im Mode Sound setzen es auf −1, dann gilt die Top Lane.
- **Sound-Mode:** Eine Taste ab C1 setzt `snd_lane` und `grid_lane` auf ihre Lane (nur wenn anders).
- `Note In` / `Playing` sind Monitore: ihr Wert ist nur ein Zähler, der Text kommt aus `formatValue()`.

## PATTERN-Seite

- Die 4×4-Pads sind eine Radio-Gruppe aus 16 Buttons (`numButtonsInGroup` 16, `buttonId` 0–15) am Parameter `Pattern`, Pattern 1 oben links. Der Generator kennt so ein Widget nicht: `art.py` zeichnet die Bilder (`pat_NN_on/off.png`) und schreibt `skin_buttons.json`, `patch_skin.py` hängt die Buttons nach dem Build an die Seite und löst den Parameternamen über `build/params.json` in den Index auf.
- Eine Radio-Gruppe braucht `replacementStrings` für ihren Parameter (ein Text pro Button). Der Generator schreibt sie nur für Parameter, die die SDK-Werkzeuge für Auswahllisten halten; „Pattern“ hat die Auswahl „1“…„16“ und gilt darum als Zahl. `skin_buttons.json` listet die Texte unter `strings`, `patch_skin.py` ergänzt sie. Davon profitiert auch das Menü am Pattern-Regler.
- `tools/preview_ui.py` des SDK zeichnet die Seiten als PNG und warnt bei solchen Fehlern; der Validator erkennt sie nicht.

## Samples aus Content

- **Worker-Thread** (`std::thread`, startet am Ende des Konstruktors, endet im Destruktor): durchsucht zuerst den Content-Ordner, danach prüft er alle 15 ms, ob etwas zu laden ist.
- **Suche** (`SampleBrowser.h`): `mpc::contentFolder()` rekursiv bis Tiefe 8, jede `.wav`-Datei, eine flache Liste sortiert nach Pfad (ohne Groß-/Kleinschreibung). Grenzen: 8000 Dateien, 100 000 Verzeichniseinträge. Die Liste ist danach fest (`scanned_`). Bis 2.3 wurden stattdessen die Laufwerke unter `/media` durchsucht; Vorschau-Loops der Expansions spielten dabei sofort los, deshalb nur noch Content. Tests setzen `MPC_PLUGIN_FOLDER` auf einen Test-Plugin-Ordner.
- **Regler** `snd_file` ist Float 0–1: Index = `round(Wert · (Anzahl − 1))`, 0 = Intern. Die Anzahl steht erst zur Laufzeit fest, deshalb keine Auswahlliste. Die Anzeige kommt aus `formatValue()`. Beim Build liegen in Content keine WAVs, so erkennen die SDK-Werkzeuge ihn als Float.
- **Ablauf:** Regler bewegt (Audio- oder UI-Thread) → `request_[lane]` = Index (nur Atomics). Der Worker lädt, wenn der Wert 120 ms gleich bleibt, in ein neues `Sample` und legt es in `incoming_[lane]`. Der Audio-Thread übernimmt es am Blockanfang, stoppt die Stimmen der Lane (es spielt nichts von selbst) und gibt das alte über `retired_` an den Worker zurück, der es freigibt. Intern ist `kit_[lane]`, das nie freigegeben wird.
- **Projekt:** Der Pfad pro Lane (`source_`, unter `sourceMutex_`) steht im Speicherformat (Version 3), ab 2.4 relativ zu Content (`savedPath()`); absolute Pfade aus 2.2/2.3 werden weiter geladen (`fullPath()`). Beim Laden setzt `loadExtraState()` Pfad-Aufträge; die vorher vom Framework wiederhergestellte Reglerstellung wird verworfen, weil die Dateiliste eine andere sein kann. Danach stellt der Worker den Regler auf die Stelle des Pfads (`resolveIndex`, `knobSyncPending_`).
- Ein ThreadSanitizer-Lauf des Tests (`-fsanitize=thread`) ist sauber.

## Speicherformat

Der Framework-Chunk speichert alle Parameter über ihre `id`. Dazu kommt DrumGrids Zusatzblock: Magic `DRGD`, Version 4, 16 Längen (je 1 Byte), 16 × 16 `uint64_t` Bits, 16 × 16 × 64 Velocity-Bytes, dann pro Lane der Sample-Pfad (`uint16_t` Länge + Bytes, leer = Intern, sonst relativ zu Content oder absolut), dann 16 Trigger-Bytes (0 Fire, 1 Gate, 2 Loop) und 16 Pressure-Bytes (0/1) pro Pattern. Version 3 (ohne die letzten beiden): alle Pattern bekommen den wiederhergestellten Trigger-Regler (`stagedTriggers_` = −1, aufgelöst in `reset()`), Pressure aus. Version 2 (ohne Pfade, alle Lanes Intern) und Version 1 (DrumGrid 1.x: 16 `uint64_t`, 16 × 64 Velocities) wird als Pattern 1 geladen.

## Versionsnummer

`plugin.json` (`2.8.2`) und `info.version` in `DrumGrid.cpp` (`2802` = Major × 1000 + Minor × 100 + Patch) müssen zusammenpassen, und `CHANGELOG.md` braucht einen Abschnitt `## 2.8.2`. `scripts/build.py` prüft das.
