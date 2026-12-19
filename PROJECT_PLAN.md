# DrumGrid – Projektplan

**Ziel:** Eine eigenständige Drum-Machine für die MPC Live III: 16 Sounds, 16 Pattern bis 64 Steps, die 16 MPCe-Pads als 8×8-Raster wie bei einem Launchpad (EDIT) oder als Pattern-Starter wie ein Sampler mit Drumloops (PLAY), Samples direkt von der MPC-Platte.

**Stand:** Version 2.0.0, 19.12.2026

## Erledigt

- [x] Sequencer: 16 Lanes, 16/32/64 Steps, Velocity pro Step, Swing, synchron zum MPC-Transport
- [x] Touchscreen-Seiten STEPS, GRID, VELOCITY, MIXER, TUNE, DECAY, DRIVE, FX
- [x] Eingebautes Kit: 16 synthetisierte 909-inspirierte Sounds ohne Klicks
- [x] Stimmen: kein Klicken beim Neuanschlag, Closed Hat würgt Open Hat ab, Limiter
- [x] Eigene WAVs pro Lane über `Content/Samples/` oder `Content/samples.txt` (auch absolute Pfade)
- [x] `DrumGrid-Info.txt`: Lade-Bericht und Ordnerliste der MPC
- [x] Pattern wird im Projekt gespeichert
- [x] Build mit SDK 1.2: ARM32/ARM64, Validator und Host-Simulator ohne Fehler
- [x] Build-Skript und GitHub-Actions-Pipeline; Release automatisch bei neuer Version auf `main`
- [x] Drive pro Lane, Bus Drive, Bus Tone
- [x] Pad-Modus „Steps“: 16 Pads × 4 Viertel per MPE-Position → 64 Steps; ohne MPE 16 Steps pro Bank
- [x] GRID-Seite: 8×8-Ansicht der gewählten Lane, Lauflicht, Pad-Monitore, Einstellungen für Achsen/Richtung/Pad-Reihenfolge
- [x] Automatischer Test der Pad-Logik (`tests/pad_grid_test.cpp`)
- [x] 2.0: Modi EDIT/PLAY, 16 Pattern mit eigener Länge, Fire/Gate/Loop, Mono/Poly
- [x] 2.0: Layouts 1x64/2x32/4x16/8x8, Raster antippbar (Buttons per `scripts/patch_skin.py`)
- [x] 2.0: Seite SOUND (alle Einstellungen einer Lane), Pan/Mute/Start/Filter/Reso/Vel Sens pro Lane

## Nächste Schritte

### 1. Test von 2.0 auf der MPC Live III
- [ ] Plugin laden: erscheint es, stürzt nichts ab?
- [ ] Raster antippen: schaltet jede Zelle, zeigt sie danach den richtigen Zustand?
- [ ] Layout/Lane/Page/Pattern/Length wechseln: aktualisiert sich das Raster?
- [ ] PLAY: Pad feuert Pattern; Fire/Gate/Loop, Mono/Poly; Timing im MPC-Tempo, auch bei gestoppter MPC?
- [ ] EDIT mit MPC-Play: Pattern läuft im Takt, Swing, verschiedene Längen
- [ ] SOUND: Lane wechseln, Regler zeigen die Werte der Lane
- [ ] Welche Noten und Kanäle schicken die Pads an eine Plugin-Spur? (Noten 36–51 = Lanes)
- [x] `DrumGrid-Info.txt` gelesen (19.12.2026): Plugin startet auf der MPC, alle 16 eingebauten Sounds geladen. Die interne Platte ist `/media/MCP SATA` (Expansions, Projects, samples), die SD-Karte `/media/SdCard`; das Plugin kann beide lesen.
- [ ] Ein Sample per `samples.txt` von der internen Platte laden, z.B. `kick = /media/MCP SATA/Expansions/…/Kick.wav`

### 2. MPCe-Pads als 8×8-Raster auf dem Gerät prüfen
Gebaut ist es (1.2.0), getestet nur im Simulator. Auf der MPC:
- [ ] MPE auf der Spur und in DrumGrid einschalten, Pads = Steps
- [ ] *Pad In* / *Pad XY* ablesen: Kommen Bend und CC 74 pro Anschlag an? Absolut (je nach Trefferpunkt) oder relativ (immer bei 0 beginnend)?
- [ ] Achsen und Richtungen prüfen, ggf. Pad Axes / Pad Flip / Pad Order anpassen und die Standardwerte ändern
- [ ] Falls die Position relativ kommt: andere Quelle suchen (z.B. erster Bend-Wert nach dem Aufsetzen) oder auf den 16-Step-Modus zurückfallen
- [ ] Aktualisiert sich das Raster nach einem Pad-Anschlag? Bewegt sich das Lauflicht?
- Pad-LEDs: Das SDK bietet keine Schnittstelle dafür, und die MPC verwirft MIDI vom Plugin. Nur weiterverfolgen, falls sich doch ein Weg findet.

### 3. Samples von der MPC-Platte auswählen
Einen Zugriff auf den Sample-Browser der MPC bietet das SDK nicht. Das Plugin läuft aber ohne Sandbox und sieht die Laufwerke unter `/media` (interne Platte `/media/MCP SATA`, SD-Karte `/media/SdCard`), siehe Schritt 1. Ausgangspunkt für die Auswahl: die Ordner unter `/media/*/Expansions` und `/media/*/samples`.
- [ ] Sample-Ordner konfigurierbar machen (z.B. in `samples.txt`)
- [ ] Ordner beim Laden einlesen, pro Lane ein Auswahl-Parameter mit Dateinamen als Anzeige
- [ ] Laden in einem Hintergrund-Thread, Austausch im Audio-Thread ohne Aussetzer
- [ ] Zuordnung im Projekt speichern

### 4. Sound
- [ ] Kit auf der MPC abhören und abstimmen
- [ ] Weitere Klangparameter pro Lane (Tone/Filter); Drive ggf. mit Oversampling gegen Aliasing bei Hi-Hats
- [ ] Optional: Accent, Flam, Wahrscheinlichkeit pro Step

## Regeln

- Nichts als Feature ausgeben, was nicht auf der MPC getestet ist.
- Im Audio-Thread keine Dateizugriffe, keine Speicheranforderung, keine Locks.
- Parameter nur hinten anhängen, IDs nie ändern (alte Projekte müssen laden).
- Bei jeder Version: `plugin.json`, `info.version` und `CHANGELOG.md` anpassen (`scripts/build.sh` prüft das).
- Keine Roland-Samples; eigene Synthese oder sauber lizenzierte Samples.
