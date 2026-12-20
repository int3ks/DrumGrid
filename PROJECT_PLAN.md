# DrumGrid – Projektplan

**Ziel:** Eine eigenständige Drum-Machine für die MPC Live III: 16 Sounds, 14 Pattern bis 64 Steps, programmiert im 8×8-Raster am Bildschirm oder mit den weißen Tasten eines Keyboards (EDIT), Pattern über die weißen Tasten C-1 bis B0 abgefeuert wie ein Sampler mit Drumloops (auch aus Clip und Arranger), Samples direkt von der MPC-Platte.

**Stand:** Version 2.2.0, 19.12.2026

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
- [x] 2.1: MPE und Pad-Einstellungen entfernt (die MPC-Pads senden je nach Einstellung beliebige Noten auf Kanal 1, kein MPE)
- [x] 2.1: Weiße Tasten ab Low Key: EDIT schaltet Steps (mit Anschlagstärke), PLAY feuert Pattern, neuer Mode SELECT wählt Pattern
- [x] 2.1: Velocity-Regler für den zuletzt eingeschalteten Step, Velocity farbig im Raster (8 Stufen)
- [x] 2.1: Seite PATTERN mit 4×4-Pattern-Pads (Radio-Gruppe per `patch_skin.py`)
- [x] 2.2: Samples von den MPC-Laufwerken auf SOUND wählen (Folder/Sample), Laden im Hintergrund, Pfad im Projekt
- [x] 2.3: Modi Edit/Select/Sound (PLAY entfällt), Trigger-Noten ab Pad Note in jedem Mode, Layout folgt der Länge, Lanes-Fenster mit Lane-Namen, Keyboard schaltet nur ein, Loop-Schalter
- [x] 2.4: Trigger auf 16 weißen Tasten (MPC-Pads: Notes, C Major, Start on root note), PATTERN-Pads wie die MPC angeordnet, Clear mit Bestätigung, feste Lane-Farben (Color), Samples nur noch aus Content (kein Laufwerks-Browser, kein Auto-Abspielen)
- [x] 2.5: Feste Tasten: C-1 … B0 feuern Pattern 1–14, ab C1 Edit (Steps) oder Sound (16 Sounds); Select, Pad Note, Low Key entfallen; Top Lane (eine Lane pro Schritt), Button Clear Lane
- [x] 2.6: Reverb und Delay (Send pro Lane, Einstellungen auf SETUP), Clear Lane trifft die zuletzt geänderte Lane, Sound-Mode setzt Top Lane, PATTERN in Lese-Reihenfolge, Seite HILFE, Aftertouch auf gehaltenen Trigger-Tasten (Pressure)
- [x] 2.7: Trigger und Pressure pro Pattern gespeichert (Keyboard und Pads senden nur Kanal-Aftertouch)
- [x] 2.8: Lauflicht im Raster (laufender Step mit weißem Rand)

## Nächste Schritte

### 1. Test von 2.8 auf der MPC Live III
- [ ] Lauflicht im Raster: läuft es flüssig mit, auch bei hohem Tempo? Bleibt die MPC dabei bedienbar?
- [ ] Plugin laden: erscheint es, stürzt nichts ab?
- [ ] Raster antippen: schaltet jede Zelle, zeigt sie danach den richtigen Zustand?
- [ ] Top Lane/Pattern/Length wechseln: aktualisiert sich das Raster samt Lane-Namen?
- [ ] Trigger-Noten C-1 … B0: Keyboard und Pads (Notes/C Major/Start on root note, Pad 1 = C-1); feuern alle 14 ihr Pattern? Fire/Gate/Loop, Mono/Poly; Timing im MPC-Tempo, auch bei gestoppter MPC?
- [ ] Trigger im Clip/Arranger aufnehmen und abspielen, währenddessen im Mode Edit ein Pattern ändern
- [ ] Loop On mit MPC-Play: Pattern läuft im Takt, Swing, verschiedene Längen
- [ ] SOUND: Lane wechseln, Regler zeigen die Werte der Lane
- [x] Welche Noten schicken die Pads? Kanal 1, Noten je nach MPC-Pad-Einstellung (z.B. N45, N47, N41), kein MPE (19.12.2026)
- [ ] Weiße Tasten ab C1: schalten Steps ein (Edit), spielen die 16 Sounds und wählen die Lane auf SOUND (Sound); Velocity-Regler folgt
- [ ] PATTERN-Seite: Pads antippen wählt das Pattern, die Auswahl leuchtet
- [ ] Lane-Farben und Velocity-Helligkeit im Raster gut zu unterscheiden? Color auf SOUND ändert Raster und Namen?
- [ ] Aftertouch: Kommt er von Keyboard und Pads an (Note In `… Press …`), pro Taste oder für den Kanal? Ändert er die Lautstärke eines gehaltenen Patterns hörbar?
- [ ] Reverb/Delay: klingen sie, laufen sie ohne Aussetzer, folgt das Delay dem Tempo? Zeigt die MPC die Seite HILFE?
- [ ] Clear Lane: löscht die zuletzt geänderte Lane des gewählten Patterns, der Button springt zurück? Holt die Undo-Funktion der MPC die Steps zurück?
- [x] `DrumGrid-Info.txt` gelesen (19.12.2026): Plugin startet auf der MPC, alle 16 eingebauten Sounds geladen. Die interne Platte ist `/media/MCP SATA` (Expansions, Projects, samples), die SD-Karte `/media/SdCard`; das Plugin kann beide lesen.
- [ ] Ein Sample per `samples.txt` von der internen Platte laden, z.B. `kick = /media/MCP SATA/Expansions/…/Kick.wav`

### Entwicklungsablauf (2.8.1/2.8.2)
- [ ] `python scripts/build.py` unter Windows: Build, Host-Simulator und Pattern-Test (mit Zig gebaut) laufen durch?
- [ ] `python scripts/dev.py mpc` unter Windows: findet die MPC, kopiert per SSH, `--restart` startet die App neu? Braucht SSH ein Passwort?
- [ ] Ohne Neustart: DrumGrid entfernen und neu laden lädt die neue Version?
- [ ] `python scripts/dev.py desktop`: DrumGrid in MPC 3 Desktop 3.11, Touchscreen-Fenster bedienbar?
- [ ] Log per SSH mitlesen (`stderr` des Plugins landet laut SDK im Systemlog): passenden Befehl finden

### 2. Pads
MPE ist mit 2.1 entfernt. Die Pads senden Noten wie ein Keyboard und tun, was ihre Note tut.
- [x] 2.3: Pads und Keyboard werden über Notenbereiche getrennt: Trigger-Noten ab `Pad Note`, Keyboard ab `Low Key`. Pad und Keyboard, live und Sequencer lassen sich sonst nicht unterscheiden.
- [x] 2.5: Trigger fest auf C-1 … B0 (tiefer reicht das Keyboard nicht), Steps und Sounds ab C1.
- [x] 2.4: Alle 16 Pads senden verschiedene Noten nur mit Pad-Modus Notes, C Major, Start on root note (Bank B), also weiße Tasten; die Trigger folgen dem. Pad 1 unten links, 13 oben links (19.12.2026).
- Pad-LEDs: Das SDK bietet keine Schnittstelle dafür, und die MPC verwirft MIDI vom Plugin. Nur weiterverfolgen, falls sich doch ein Weg findet.

### 3. Samples aus Content auf dem Gerät prüfen
Der Laufwerks-Browser aus 2.2/2.3 hat auf der MPC nicht funktioniert (Vorschau-Loops der Expansions spielten sofort los). Seit 2.4 blättert **Sample** nur durch die WAVs im Content-Ordner des Plugins, getestet mit einem Test-Ordner.
- [ ] Eigene Samples nach `Content/` kopieren: erscheinen sie unter Sample, laden sie ohne Aussetzer?
- [ ] Lässt sich der Sample-Regler mit dem Q-Link fein genug drehen, wenn es Hunderte Dateien gibt?
- [ ] Passen die Namen neben den Regler, oder schneidet die MPC sie ab?
- [ ] Projekt speichern und neu laden: kommen die Samples wieder?
- [ ] Speicher: 16 lange Stereo-Samples (bis 10 s) brauchen bis zu ~60 MB

### 4. Sound
- [ ] Kit auf der MPC abhören und abstimmen
- [ ] Weitere Klangparameter pro Lane (Tone/Filter); Drive ggf. mit Oversampling gegen Aliasing bei Hi-Hats
- [ ] Optional: Accent, Flam, Wahrscheinlichkeit pro Step

## Regeln

- Nichts als Feature ausgeben, was nicht auf der MPC getestet ist.
- Im Audio-Thread keine Dateizugriffe, keine Speicheranforderung, keine Locks.
- Parameter nur hinten anhängen, IDs nie ändern (alte Projekte müssen laden).
- Bei jeder Version: `plugin.json`, `info.version` und `CHANGELOG.md` anpassen (`scripts/build.py` prüft das).
- Keine Roland-Samples; eigene Synthese oder sauber lizenzierte Samples.
