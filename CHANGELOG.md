# Changelog

## 2.8.2

- Am Plugin ändert sich nichts. Bauen und direkt installieren geht jetzt auch unter Windows: `scripts/build.py` und `scripts/dev.py` (Python) ersetzen die Bash-Skripte, der Pattern-Test wird mit dem Zig des SDK gebaut. Visual Studio und Bash sind nicht nötig (siehe README).

## 2.8.1

- Am Plugin ändert sich nichts. Neu für die Entwicklung: `scripts/dev.sh` baut DrumGrid und installiert es direkt per SSH auf der MPC oder in MPC 3 Desktop auf dem PC, ohne Release und SD-Karte (siehe README).

## 2.8.0

- **Lauflicht im Raster:** Spielt das gewählte Pattern (abgefeuert oder mit Loop), leuchtet der laufende Step im Raster mit weißem Rand auf, in jeder sichtbaren Lane und auf leeren wie gesetzten Steps.
- Die Velocity im Raster hat jetzt 7 statt 8 Helligkeitsstufen (Platz für das Lauflicht).

## 2.7.0

- **Trigger pro Pattern:** Fire, Gate oder Loop wird jetzt für jedes Pattern einzeln gespeichert, z.B. Strophe auf Loop und Fill-in auf Fire. Der Regler zeigt und ändert den Trigger des gewählten Patterns.
- **Pressure pro Pattern:** Aftertouch wirkt nur noch auf Pattern, bei denen **Pressure** an ist (Standard aus). So kann der Grundbeat den Druck überhören, während ein Hihat-Pattern darauf reagiert. Das ist nötig, weil Keyboard und Pads einen Druckwert für alle Tasten senden.
- Projekte aus 2.6: Alle Pattern bekommen den gespeicherten Trigger, Pressure ist überall aus.

## 2.6.0

- **Reverb und Delay:** Auf SOUND hat jede Lane die neuen Regler **Reverb** und **Delay** (Anteil, Standard 0 %). Auf SETUP stellst du den Hall (**Rev Size**, **Rev Tone**) und das Echo (**Dly Time** im Tempo der MPC, 1/32 bis 1/2, **Dly Feedback**) ein.
- **Clear Lane** löscht jetzt die Lane, die du zuletzt geändert hast, nicht mehr immer die oberste. Ohne Änderung seit dem letzten Wechsel von Pattern oder Top Lane trifft es die Top Lane.
- **Sound-Mode wählt die Lane im Raster:** Spielst du im Mode Sound einen Sound, springt **Top Lane** auf diese Lane. Nach dem Wechsel auf Edit steht der Sound oben im Raster.
- **PATTERN-Seite in Lese-Reihenfolge:** Pattern 1 oben links, 13 und 14 unten, rechts unten bleiben zwei Felder frei.
- **Aftertouch formt das Pattern:** Hältst du eine Trigger-Taste (C-1 bis B0), macht mehr oder weniger Druck das laufende Pattern ab dem nächsten Step lauter oder leiser. Schalter **Pressure** auf PATTERN (Standard On). Ob Keyboard und MPC-Pads Aftertouch schicken, zeigt **Note In** (`G0 Press 64`).
- **Neue Seite HILFE** hinter SETUP: Kurzanleitung zu Tasten, Pads und Seiten.
- Die neuen Parameter stehen am Ende der Liste; Automation und Q-Link-Zuordnungen aus 2.5 bleiben, wo sie waren.

## 2.5.0

- **Feste Tastenbelegung, nur weiße Tasten:** **C-1 bis B0** (14 Tasten) feuern **Pattern 1–14** ab, immer und in jedem Mode. **Ab C1** gilt der Mode. **Pad Note** und **Low Key** sind entfallen, ebenso die 16 Sound-Noten unter C1.
- **Nur noch zwei Modi:** **Edit** – weiße Tasten ab C1 schalten Steps ein (mit Anschlagstärke). **Sound** – weiße Tasten ab C1 spielen die 16 Sounds (C1 = Kick, D1 = Snare … D3 = Clave), und die SOUND-Seite wählt die gespielte Lane. Der Mode **Select** ist weg: Das Pattern zum Bearbeiten wählst du nur noch am Bildschirm.
- **14 Pattern:** Die PATTERN-Seite zeigt 14 Pads (1 unten links, 13 oben links). Pattern 15 und 16 aus älteren Projekten bleiben gespeichert, sind aber nicht mehr erreichbar.
- **Top Lane statt Lanes:** Der Regler schaltet bei jedem Schritt eine Lane weiter, wie **Lane** auf SOUND (`1 Kick`, `2 Snare` …), und wählt die Lane der ersten Zeile. Die folgenden Lanes füllen das Raster auf: bei 32 Steps kommt ab der Mitte die nächste Lane. Zeilen hinter Lane 16 bleiben leer.
- **Clear Lane:** Der Schalter **Clear** ist jetzt ein Button. Er löscht im gewählten Pattern sofort alle Steps der Top Lane, ohne Rückfrage.
- Ältere Projekte: Ein gespeichertes **Lanes** kann als Top Lane um eine Lane verrutscht sein; ein im Mode Select gespeichertes Projekt öffnet im Mode Sound. Automation und Q-Link-Zuordnungen hinter den Zellen zeigen auf andere Parameter.

## 2.4.0

- **Pads in C-Dur:** Die Trigger-Noten sind jetzt die **16 weißen Tasten** ab **Pad Note**. Das passt zu den MPC-Pads mit Pad-Modus „Notes“, Tonart **C Major** und „Start on root note“ (Pad 1 = C, Pad 2 = D …). **Pad Note** wählt das C, bei dem es losgeht (C-2 bis C6); welche Note Pad 1 sendet, zeigt **Note In** auf SETUP. Die Pad-Einstellung der MPC selbst kann ein Plugin nicht ändern.
- **PATTERN-Seite wie die Pads angeordnet:** Pattern 1 unten links, 4 unten rechts, 13 oben links, 16 oben rechts.
- **Pattern löschen:** Neuer Schalter **Clear** auf GRID. Einmal tippen zeigt „Sure?“, ein zweites Tippen innerhalb von 3 Sekunden löscht alle Steps des gewählten Patterns (die Länge bleibt). Ohne zweites Tippen springt der Schalter zurück. Langes Drücken auf das Raster kann die MPC einem Plugin nicht melden.
- **Feste Lane-Farben:** Jede Lane hat ihre eigene Farbe (Kick gelb, Snare blau, Clap rot, CHat grün …), im Raster und beim Lane-Namen. Schiebst du das Fenster mit **Lanes**, wandern die Farben mit. Auf SOUND stellst du mit **Color** die Farbe der gewählten Lane ein (8 Farben). Die Velocity zeigt weiter die Helligkeit.
- **Samples aus dem Content-Ordner:** **Sample** auf SOUND blättert durch alle WAV-Dateien im Ordner `Content` des Plugins (auch in Unterordnern), ganz links **Intern**. Kopiere deine Samples dorthin. Die Laufwerkssuche und der Regler **Folder** sind entfallen.
- Ein gewähltes Sample spielt nicht mehr von selbst los. Zum Anhören Mode **Sound** wählen und eine Taste spielen.
- Das Projekt speichert den Pfad des Samples innerhalb von `Content`, so findet es die Datei auch, wenn der Plugin-Ordner auf einem anderen Laufwerk liegt.
- Automation und Q-Link-Zuordnungen auf Parametern hinter den Lane-Reglern zeigen nach dem Update auf andere Parameter (neue Farb-Parameter, Folder entfallen).

## 2.3.0

- **Mode Edit / Select / Sound** auf GRID, PATTERN und SOUND (überall derselbe Schalter). **Edit:** weiße Tasten schalten Steps ein. **Select:** weiße Tasten wählen das Pattern. **Sound:** jede Taste spielt die Lane, die auf SOUND gewählt ist, zum Einstellen des Klangs. Welche Seite gerade angezeigt wird, kann das Plugin nicht erkennen, deshalb der Schalter.
- **Keyboard schaltet nur ein:** Eine weiße Taste schaltet ihren Step immer ein; ist er schon an, bekommt er die neue Velocity. Ausschalten geht nur durch Antippen am Bildschirm.
- **Pattern-Trigger auf eigenen Noten:** Die 16 Noten ab **Pad Note** (Seite PATTERN, Standard C-2 bis D#-1, Noten 0–15) feuern Pattern 1–16 ab, in **jedem** Mode. So spielen Clip und Arranger ihre aufgenommenen Trigger weiter, während du ein Pattern bearbeitest. Lege die MPC-Pads auf diese Noten. Der Mode **Play** entfällt.
- **Layout folgt der Länge:** 64 Steps zeigen 1 Lane, 32 Steps 2 Lanes, 16 Steps 4, 8 Steps 8 Lanes. Die Regler **Layout** und **Page** sind weg.
- **Lanes** (statt Top Lane) schiebt das Fenster: z.B. `1-4`, `2-5` … `13-16` bei 16 Steps, `1-2`, `2-3` bei 32. Links neben dem Raster stehen Nummer und Name jeder angezeigten Lane.
- **Loop** auf GRID (Standard aus): Spielt das gewählte Pattern im Takt mit, solange die MPC läuft, zum Mithören beim Bearbeiten. Ausgeschaltet laufen nur die getriggerten Pattern, damit Clip und Arranger nicht gestört werden.
- Automation und Q-Link-Zuordnungen auf Parametern hinter „Swing“ zeigen nach dem Update auf andere Parameter (Layout und Page sind entfallen).

## 2.2.0

- **Samples von der MPC wählen:** Auf SOUND wählt **Folder** einen Ordner mit WAV-Dateien von den Laufwerken der MPC (unter `Expansions` und `samples` auf interner Platte, SD-Karte und USB) oder `Intern` (den eingebauten Sound), **Sample** die Datei darin. DrumGrid lädt sie im Hintergrund ohne Aussetzer und spielt sie einmal an.
- Das Projekt speichert für jede Lane die gewählte Datei.
- Auf SOUND heißt die Lane-Auswahl jetzt **Lane** und zeigt die Nummer (`1 Kick` … `16 Clave`); auf GRID heißt sie **Top Lane**.
- Die Seite SOUND ist neu geordnet: Lane, Folder, Sample und Mute links, die Klangregler rechts daneben.

## 2.1.0

- **MPE und die Pad-Einstellungen sind entfernt** (Pad Note, Pad Order, Pad Axes, Pad Flip, Pad Bank, Edit Vel, Pad XY). Die MPC-Pads senden je nach Einstellung beliebige Noten; sie tun jetzt das, was ihre Note tut, wie eine Keyboard-Taste.
- **Keyboard, weiße Tasten ab C1** (einstellbar mit **Low Key** auf SETUP): Im Mode **Edit** schaltet jede weiße Taste einen Step ein und aus, in der Reihenfolge des Rasters (C1 = 1, D1 = 2 … D2 = 9), mit der Anschlagstärke der Taste. Im Mode **Play** feuert sie Pattern 1–16 ab (C1 = Pattern 1 … D3 = Pattern 16). Schwarze Tasten tun nichts.
- **Neuer Mode Select:** Die weißen Tasten wählen das Pattern zum Bearbeiten.
- **Velocity-Regler** auf GRID neben dem Raster: gilt immer für den zuletzt eingeschalteten Step und ist die Velocity für Steps, die du am Bildschirm einschaltest.
- **Velocity im Raster:** Eingeschaltete Zellen zeigen ihre Velocity in 8 Farbstufen (blass = leise, kräftig = laut).
- **Neue Seite PATTERN** zwischen GRID und SOUND: die 16 Pattern als 4×4-Feld zum Antippen (Pattern 1 oben links), dazu Length, Trigger, Voices, Play Vel und Playing.
- Die 16 Sounds spielst du jetzt mit den 16 Noten unter Low Key (bei C1: Noten 20–35).
- **Note In** auf SETUP zeigt die letzte Note und was sie getan hat (z.B. `E1 Kick 3`, `E1 Pattern 3`).
- Das Menü am Pattern-Regler listet jetzt die 16 Pattern.
- Automation, die mit 2.0 auf Parametern hinter „Bus Tone“ aufgenommen wurde, zeigt nach dem Update auf andere Parameter.

## 2.0.0
Umbau nach dem ersten Eindruck auf der MPC: zwei Modi, 16 Pattern, anklickbares Raster, eine Sound-Seite pro Lane.

- **Modus EDIT / PLAY** (Seite GRID). EDIT: Raster und Pads bearbeiten das gewählte Pattern. PLAY: Pad 1–16 feuert Pattern 1–16 ab, wie ein Drumloop auf einem Sampler-Pad.
- **16 Pattern** mit je eigener Länge (1–64 Steps), z.B. 32 Steps für Strophe und Refrain, 8 Steps fürs Fill-in.
- **Trigger** im PLAY-Modus: Fire (einmal bis zum Ende, neuer Schlag startet von vorn), Gate (läuft, solange das Pad gedrückt ist), Loop (läuft, bis das Pad noch einmal geschlagen wird). **Voices** Mono/Poly, **Play Vel** (Pad-Anschlag als Lautstärke).
- **Layout** 1x64, 2x32, 4x16, 8x8: das 8×8-Raster zeigt 1, 2, 4 oder 8 Lanes; die MPE-Pads schalten alle 64 Zellen. Lanes wechseln sich farblich ab, Zellen hinter dem Pattern-Ende sind dunkel, **Page** blättert in langen Pattern.
- **Raster antippbar:** Jede Zelle schaltet ihren Step beim Antippen (unsichtbare Buttons über den Zellen, siehe `scripts/patch_skin.py`).
- **Seite SOUND:** Lane wählen, dann alle Einstellungen dieser Lane auf einer Seite: Level, Pan, Mute, Tune, Decay, Start, Vel Sens, Filter, Reso, Drive. Neu sind Pan, Mute, Start, Filter/Reso und Vel Sens.
- **Seite SETUP:** Master, Bus Drive/Tone, Voices, Pad-Einstellungen, Anzeigen. Die alten Seiten STEPS, VELOCITY, MIXER, TUNE, DECAY, DRIVE und FX sind weg.
- Die 16 Noten über den Pattern-Pads (Standard 52–67) spielen die Sounds direkt.
- Projekte aus 1.x laden ihr Pattern als Pattern 1.
- Test erweitert: Pattern, Layouts, Antippen, PLAY-Modus mit Timing, SOUND-Seite, Speichern/Laden.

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
