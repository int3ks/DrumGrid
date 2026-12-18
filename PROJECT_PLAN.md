# DrumGrid – Projektplan

**Ziel:** Eine eigenständige Drum-Machine für die MPC Live III: 16 Sounds, bis zu 64 Steps, die 16 MPCe-Pads als 8×8-Raster wie bei einem Launchpad (64 Steps auf einen Blick), Samples direkt von der MPC-Platte.

**Stand:** Version 1.2.0, 18.12.2026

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

## Nächste Schritte

### 1. Erster Test auf der MPC Live III
- [ ] Plugin laden: erscheint es, stürzt nichts ab?
- [ ] Touchscreen: Steps setzen, Seiten wechseln, Anzeige aktualisiert sich?
- [ ] Sequencer mit MPC-Play: Timing, Swing, Längen 16/32/64
- [ ] Welche Noten und Kanäle schicken die Pads an eine Plugin-Spur? (Noten 36–51 = Lanes)
- [ ] `DrumGrid-Info.txt` lesen: Wo ist die interne Platte eingehängt, sieht das Plugin die Sample-Ordner?
- [ ] Ein Sample per `samples.txt` von der internen Platte laden

### 2. MPCe-Pads als 8×8-Raster auf dem Gerät prüfen
Gebaut ist es (1.2.0), getestet nur im Simulator. Auf der MPC:
- [ ] MPE auf der Spur und in DrumGrid einschalten, Pads = Steps
- [ ] *Pad In* / *Pad XY* ablesen: Kommen Bend und CC 74 pro Anschlag an? Absolut (je nach Trefferpunkt) oder relativ (immer bei 0 beginnend)?
- [ ] Achsen und Richtungen prüfen, ggf. Pad Axes / Pad Flip / Pad Order anpassen und die Standardwerte ändern
- [ ] Falls die Position relativ kommt: andere Quelle suchen (z.B. erster Bend-Wert nach dem Aufsetzen) oder auf den 16-Step-Modus zurückfallen
- [ ] Aktualisiert sich das Raster nach einem Pad-Anschlag? Bewegt sich das Lauflicht?
- Pad-LEDs: Das SDK bietet keine Schnittstelle dafür, und die MPC verwirft MIDI vom Plugin. Nur weiterverfolgen, falls sich doch ein Weg findet.

### 3. Samples von der MPC-Platte auswählen
Einen Zugriff auf den Sample-Browser der MPC bietet das SDK nicht. Das Plugin läuft aber ohne Sandbox und kann Dateien lesen, sobald wir den Pfad kennen (Schritt 1).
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
