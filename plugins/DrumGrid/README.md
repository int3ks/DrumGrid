# DrumGrid – Bedienungsanleitung

DrumGrid ist eine Drum-Machine als Plugin für die Akai MPC (gebaut und gedacht für die MPC Live III): 16 Drum-Sounds und 14 Pattern mit je eigener Länge (1–64 Steps). Programmiert wird im 8×8-Raster am Bildschirm oder mit den weißen Tasten ab C1 (Keyboard oder Pads). Die weißen Tasten C-1 bis B0 feuern die Pattern ab, wie Drumloops auf einem Sampler-Pad; Clip und Arranger nehmen diese Trigger auf.

> **Testversion:** DrumGrid ist auf echter MPC-Hardware noch nicht getestet. Externe Plugins laufen ohne Schutz in der MPC; stürzt eines ab, stürzt die MPC mit ab. Speichere dein Projekt, bevor du es ausprobierst.

## Installation

1. Den Ordner `int3ks - VST - DrumGrid` aus dem Zip **komplett** in einen Ordner namens `VST2 Plugins` im Hauptverzeichnis einer SD-Karte, eines USB-Sticks oder der internen MPC-Platte kopieren:

   ```text
   SD-KARTE/
   └── VST2 Plugins/
       └── int3ks - VST - DrumGrid/
           ├── plugin.json
           ├── version.xml
           ├── VST/
           ├── Plugin Skins/
           └── Content/
   ```

2. Auf der MPC (MPC OS 3.10.1 oder neuer): **Preferences → Enhancements (Beta)**, dort **Enable Enhancements** und **External Plugin Support** einschalten.
3. Eine Plugin-Spur anlegen und **External Plugins → DrumGrid** wählen.

Neue Version installieren: Projekt sichern, den alten Ordner durch den neuen ersetzen, Plugin auf der Spur neu laden (oder MPC neu starten).

## Die Seiten

Unten wählst du zwischen fünf Seiten:

- **GRID:** Pattern bauen (Raster und Velocity)
- **PATTERN:** Pattern wählen, Trigger-Einstellungen
- **SOUND:** Sample und alle Regler einer Lane
- **SETUP:** Summe, Reverb und Delay, Anzeigen
- **HILFE:** Kurzanleitung zum Nachschlagen

## Tasten und Pads

Es zählen nur die **weißen Tasten**, so wie die MPC-Pads sie senden (siehe „Pads einrichten“). Was zuletzt ankam und was es getan hat, zeigt **Note In** auf SETUP.

| Tasten | Was sie tun |
|---|---|
| **C-1 bis B0** (14 weiße Tasten) | feuern **Pattern 1–14** ab, immer, in jedem Mode |
| **ab C1** | was **Mode** sagt: **Edit** = Steps, **Sound** = Sounds |

**Mode** (oben links auf GRID, PATTERN und SOUND, überall derselbe Schalter):

| Mode | Weiße Tasten ab C1 |
|---|---|
| **Edit** | schalten Steps im Raster **ein**: C1 = Zelle 1, D1 = Zelle 2 … D2 = Zelle 9 |
| **Sound** | spielen die 16 Sounds: C1 = Kick, D1 = Snare, E1 = Clap … D3 = Clave. Der Schlag wählt die Lane auch auf SOUND und als **Top Lane** auf GRID: Wechselst du danach auf Edit, steht der zuletzt gespielte Sound oben im Raster |

Schwarze Tasten und Noten unter C-1 tun nichts. Das Pattern zum Bearbeiten wählst du nur am Bildschirm (PATTERN-Seite oder Regler **Pattern**).

### Pads einrichten

Ein Plugin kann die Pad-Einstellung der MPC nicht selbst setzen. So geht es von Hand:

1. Für die Pads den Pad-Modus **Notes** wählen, Tonart **C**, Skala **Major**, **Start on root note** einschalten (z.B. auf Pad-Bank B). Dann sendet Pad 1 ein C, Pad 2 ein D und so weiter, nur weiße Tasten.
2. Pad 1 schlagen und bei **Note In** ablesen, welche Note ankommt. **C1** heißt: die Pads sind Steps (Edit) bzw. Sounds (Sound). **C-1** heißt: die Pads feuern Pattern. Die Oktave stellst du an der MPC ein.

## GRID: Pattern bauen

Das Raster rechts zeigt das gewählte **Pattern**. Steps schaltest du auf zwei Wegen:

- **Am Bildschirm:** Zelle antippen schaltet den Step ein (mit dem Wert von **Velocity**) oder aus. **Ausschalten geht nur hier.**
- **Mit Keyboard oder Pads** (Mode **Edit**): Die weißen Tasten ab C1 schalten die Zellen in Lese-Reihenfolge (von links oben zeilenweise) **ein**, mit der Anschlagstärke. Ist der Step schon an, bekommt er die neue Anschlagstärke; so spielst du Velocities nach, ohne Steps zu verlieren.

Beim Einschalten hörst du den Sound.

**Velocity** (neben dem Raster) gilt immer für den **zuletzt eingeschalteten Step**: Nach einem Tastenanschlag zeigt sie dessen Anschlagstärke, und wenn du sie drehst, änderst du diesen Step. Für Steps, die du am Bildschirm einschaltest, ist sie zugleich die Velocity. Wechselst du das Pattern, ändert sie keinen Step mehr, bis du wieder einen einschaltest.

Wie viele Lanes das Raster zeigt, folgt aus der **Length** des Patterns:

| Length | Raster |
|---|---|
| 33–64 Steps | 1 Lane, alle 8 Zeilen |
| 17–32 Steps | 2 Lanes, je 4 Zeilen |
| 9–16 Steps | 4 Lanes, je 2 Zeilen |
| 1–8 Steps | 8 Lanes, eine Zeile pro Lane |

- **Top Lane** wählt die Lane in der **ersten Zeile**, ein Schritt pro Lane, wie **Lane** auf SOUND (`1 Kick`, `2 Snare` …). Die nächsten Lanes füllen das Raster auf: Bei 32 Steps und Top Lane Kick kommt ab der Mitte die Snare, bei Top Lane Snare ab der Mitte die Clap. Zeilen hinter Lane 16 bleiben leer. Links neben dem Raster stehen Nummer und Name jeder Lane.
- **Farben:** Jede Lane hat ihre feste Farbe (Standard: Kick gelb, Snare blau, Clap rot, CHat grün, OHat türkis …), im Raster und beim Namen. Die Farbe stellst du auf SOUND mit **Color** ein. Die Helligkeit einer Zelle zeigt die Velocity (7 Stufen, blass = leise).
- Die Tasten folgen dem Raster: Bei 32 Steps sind C1 bis F5 (32 weiße Tasten) die Steps der oberen Lane, ab G5 die der unteren.
- **Length** ist die Länge des gewählten Patterns, 1–64 Steps (ein Step = eine 16tel). Zellen hinter dem Pattern-Ende (z.B. die letzten 3 jeder Zeile bei 5 Steps) sind dunkel und lassen sich nicht schalten.
- **Swing** verschiebt jede zweite 16tel (0–50 %), für alle Pattern.
- **Clear Lane** (Button) löscht im gewählten Pattern alle Steps der Lane, die du **zuletzt geändert** hast (Step ein- oder ausgeschaltet, am Bildschirm oder per Taste). Hast du seit dem letzten Wechsel von Pattern oder Top Lane (auch per Sound-Mode) nichts geändert, trifft es die Top Lane. Die Länge bleibt. Es gibt keine Rückfrage. Ob die Undo-Funktion der MPC das zurückholt, ist noch nicht getestet.
- **Loop** (Standard **Off**): **On** spielt das gewählte Pattern im Takt mit, solange die MPC läuft, damit du beim Bauen hörst, was du baust. Bei **Off** laufen nur Pattern, die per Trigger gestartet wurden; so stört nichts, wenn Clip oder Arranger die Pattern abspielen.
- **Lauflicht:** Spielt das gewählte Pattern (abgefeuert oder mit Loop), leuchtet der laufende Step im Raster mit weißem Rand auf, in jeder sichtbaren Lane. Dazu zeigen die Balken links und unter dem Raster die Position.

## PATTERN: wählen und abfeuern

Rechts auf PATTERN liegen die 14 Pattern in Lese-Reihenfolge: Pattern 1 oben links, 4 oben rechts, 13 und 14 in der untersten Reihe. Antippen wählt das Pattern, das GRID dann zeigt. Daneben: **Length** des Patterns, **Trigger**, **Voices**, **Play Vel**, **Pressure** und **Playing** (welche Pattern gerade laufen).

Die weißen Tasten **C-1 bis B0** feuern Pattern 1–14 ab: C-1 = 1, D-1 = 2, E-1 = 3 … B-1 = 7, C0 = 8 … B0 = 14. Sie wirken **in jedem Mode**, sofort beim Anschlag, im Tempo der MPC (fehlt die Tempo-Angabe der MPC, mit 120 BPM). Was Clip oder Arranger aufnehmen, sind genau diese Noten. Spielen sie ab, während du im Mode Edit ein Pattern bearbeitest (ab C1 oder am Bildschirm), feuern sie weiter, und du hörst die Änderung beim nächsten Durchlauf.

Wichtig: DrumGrid kann nicht unterscheiden, ob eine Note live gespielt oder vom Sequencer der MPC kommt. Getrennt wird nur über die Tonhöhe. Noten ab C1 sollten deshalb nicht in einem Clip landen, sonst schalten sie beim Abspielen Steps ein.

Wie ein Pattern läuft, bestimmt **Trigger**. Jedes Pattern hat seinen eigenen Trigger: Wähle das Pattern (PATTERN-Seite oder Regler **Pattern**) und stelle ihn ein, z.B. Strophe auf Loop, Fill-in auf Fire.

| Trigger | Verhalten |
|---|---|
| **Fire** | spielt das Pattern einmal bis zum Ende; ein neuer Anschlag derselben Note startet es von vorn |
| **Gate** | spielt (und wiederholt) das Pattern, solange die Note gehalten wird |
| **Loop** | wiederholt das Pattern, bis dieselbe Note noch einmal angeschlagen wird |

**Voices:** **Mono** (Standard) – ein neues Pattern beendet das laufende, z.B. vom Refrain ins Fill-in. **Poly** – Pattern überlagern sich.

**Play Vel:** **On** macht die Pattern so laut, wie du anschlägst; **Off** (Standard) spielt sie immer mit den gespeicherten Step-Velocities.

**Pressure** (Standard **Off**, für jedes Pattern einzeln): Ist es für ein Pattern an und drückst du seine gehaltene Trigger-Taste fester oder leichter (Aftertouch), spielt es ab dem nächsten Step lauter oder leiser, z.B. ein Hihat-Pattern, das du mit dem Druck formst. Pattern mit Pressure Off (etwa der Grundbeat) überhören den Druck. Das ist wichtig, weil viele Keyboards und die MPC-Pads nur einen Druckwert für alle Tasten senden (Kanal-Aftertouch). Leichter Druck bleibt hörbar (10 %), voller Druck spielt die gespeicherten Velocities. Bis der erste Aftertouch ankommt, gilt der Anschlag (Play Vel). Kanal-Aftertouch (ein Wert für die ganze Tastatur) wirkt auf alle gehaltenen Trigger-Tasten. Ob dein Keyboard oder die MPC-Pads Aftertouch an das Plugin schicken, zeigt **Note In** (`G0 Press 64`, bei Kanal-Aftertouch `Press 64 (all)`).

Beispiel: Pattern 1 = Strophe (32 Steps), Pattern 2 = Refrain (32 Steps), Pattern 3 = Fill-in (8 Steps). Mit Trigger **Fire** und Voices **Mono** spielst du den Song über C-1, D-1 und E-1 und nimmst ihn im Arranger auf.

## SOUND: alles zu einer Lane

**Lane** (1–16) wählt die Lane, alle Regler der Seite gelten für sie. Im Mode **Sound** wählt auch ein Tasten- oder Pad-Schlag die Lane (C1 = Kick …) und spielt sie, so hörst du jede Änderung sofort.

### Sample wählen

**Sample** blättert durch alle WAV-Dateien im Ordner `Content` des Plugins, auch in Unterordnern, alphabetisch nach Pfad (z.B. erst `Kicks/…`, dann `Snares/…`). Ganz links steht **Intern**, der eingebaute Sound der Lane.

So kommen deine Samples dorthin: Kopiere sie auf der Platte, SD-Karte oder dem USB-Stick in den Plugin-Ordner unter `VST2 Plugins/int3ks - VST - DrumGrid/Content/`, gern in eigene Unterordner wie `Content/Kicks/`. Dann das Plugin auf der Spur neu laden.

Sobald du den Regler kurz loslässt, lädt DrumGrid die Datei im Hintergrund. Sie spielt **nicht** von selbst los: Zum Anhören Mode **Sound** wählen und eine Taste spielen. Lange Namen werden in der Mitte gekürzt (`Kick_Vintage_Analog_042` wird zu `Kick_Vint..log_042`).

Nach dem Laden des Plugins zeigt **Sample** kurz `Scanning`, bis der Ordner durchsucht ist. Neue Dateien sieht DrumGrid erst, wenn du das Plugin neu lädst.

Das Projekt speichert für jede Lane den Pfad der Datei innerhalb von `Content`. Fehlt die Datei beim nächsten Laden, spielt die Lane ihren eingebauten Sound.

**Color** wählt die Farbe der Lane im Raster (Yellow, Orange, Red, Pink, Purple, Blue, Cyan, Green).

### Klang

| Regler | Wirkung |
|---|---|
| Level | Lautstärke |
| Pan | Panorama (L100 … C … R100) |
| Mute | Lane stumm |
| Tune | Tonhöhe ±12 Halbtöne |
| Decay | Ausklingzeit, 100 % = ganzer Sound |
| Start | Startpunkt im Sample, 0–90 % |
| Vel Sens | wie stark die Velocity die Lautstärke ändert (0 % = immer volle Lautstärke) |
| Filter | Tiefpass, ganz rechts = Off |
| Reso | Resonanz des Filters |
| Drive | Sättigung, 0 % = aus |
| Reverb | wie viel von der Lane in den Hall geht, 0 % = nichts |
| Delay | wie viel von der Lane ins Echo geht, 0 % = nichts |

Jede Lane hat diese Werte auch als eigene Parameter (z.B. „Snare Lvl“), die sich automatisieren lassen.

## SETUP

| Einstellung | Wofür |
|---|---|
| Master | Gesamtlautstärke |
| Bus Drive, Bus Tone | Sättigung und Tiefpass auf der Summe (Bus Tone 20000 Hz = offen) |
| Rev Size | Größe des Halls, von kleinem Raum bis langer Halle |
| Rev Tone | Klang des Halls, dunkel bis hell |
| Dly Time | Abstand der Echos im Tempo der MPC: 1/32 bis 1/2, auch triolisch (T) und punktiert (D) |
| Dly Feedback | wie viele Echos folgen, 0 % = ein einziges |
| Note In | Anzeige: die letzte Note und was sie getan hat, z.B. `E1 Kick 3` (Step 3 der Kick), `E-1 Fire 3` (Pattern 3 abgefeuert), `E1 Clap` (Sound gespielt), `C#1 -` (nichts), `A3 past end` (Zelle hinter dem Pattern-Ende), `G0 Press 64` (Aftertouch auf G0), `Press 64 (all)` (Kanal-Aftertouch) |

## Reverb und Delay

Hall und Echo gibt es je einmal für alle Lanes. Auf SOUND stellst du mit **Reverb** und **Delay** ein, wie viel jede Lane hineinschickt; auf SETUP, wie sie klingen. Eine stummgeschaltete Lane schickt nichts.

## HILFE

Die letzte Seite fasst Tasten, Pads und die Seiten kurz zusammen.

## Die Sounds

| Lane | | Lane | | Lane | | Lane |
|---|---|---|---|---|---|---|
| 1 Kick | | 5 OHat (Open Hat) | | 9 Rim | | 13 Ride |
| 2 Snare | | 6 LTom | | 10 Shaker | | 14 Conga |
| 3 Clap | | 7 HTom | | 11 Cowbell | | 15 Bongo |
| 4 CHat (Closed Hat) | | 8 Perc | | 12 Crash | | 16 Clave |

Die Closed Hat würgt eine klingende Open Hat ab, wie bei einer echten Drum Machine. Die eingebauten Sounds sind eigene, 909-inspirierte Klänge, die beim Laden des Plugins erzeugt werden, keine Roland-Samples.

## Eigene Samples

Am einfachsten legst du Samples in den Ordner `Content` und wählst sie auf der Seite SOUND (siehe oben). Die folgenden Wege legen fest, was **Intern** für eine Lane bedeutet, also ihren Standard-Sound.

Erlaubt sind 8/16/24/32 Bit oder 32 Bit Float, Mono oder Stereo, jede Samplerate und höchstens 10 Sekunden (Längeres wird abgeschnitten). Diese Samples werden beim Laden des Plugins eingelesen; nach einer Änderung das Plugin auf der Spur neu laden.

**Weg 1 – Datei in den Plugin-Ordner legen:** Unter `Content/Samples/` eine Datei mit dem Namen der Lane ablegen: `kick.wav`, `snare.wav`, `clap.wav`, `closedhat.wav`, `openhat.wav`, `lowtom.wav`, `hightom.wav`, `perc.wav`, `rim.wav`, `shaker.wav`, `cowbell.wav`, `crash.wav`, `ride.wav`, `conga.wav`, `bongo.wav`, `clave.wav`.

**Weg 2 – `Content/samples.txt`:** Pro Zeile `lane = datei`, zum Beispiel:

```text
kick  = Samples/meine-kick.wav
snare = /media/az0/Samples/Snare 01.wav
```

Relative Pfade beziehen sich auf den `Content`-Ordner, absolute Pfade können überall hinzeigen, z.B. auf die interne Platte der MPC. Statt des Namens geht auch die Lane-Nummer (1–16).

**`DrumGrid-Info.txt`:** Bei jedem Laden schreibt DrumGrid diese Datei in seinen Plugin-Ordner. Darin steht, welche Datei jede Lane spielt, was nicht geladen werden konnte und warum, und welche Laufwerke und Ordner das Plugin auf der MPC sieht.


## Projekte aus Version 2.6

**Trigger** und **Pressure** gehören jetzt zu jedem Pattern. Ein Projekt aus 2.6 gibt allen Pattern den Trigger, der gespeichert war, und schaltet Pressure überall aus.

## Projekte aus Version 2.5

Neue Regler (Reverb, Delay, Rev Size, Rev Tone, Dly Time, Dly Feedback, Pressure) stehen am Ende der Parameterliste; Automation und Q-Link-Zuordnungen aus 2.5 bleiben, wo sie waren. Reverb und Delay sind in alten Projekten aus.

## Projekte aus Version 2.4

Die Pattern-Trigger liegen jetzt fest auf C-1 bis B0 (Pad Note entfällt), es gibt 14 statt 16 Pattern (15 und 16 bleiben im Projekt gespeichert, sind aber nicht mehr erreichbar). Low Key entfällt (Steps immer ab C1), ebenso der Mode Select und die 16 Sound-Noten unter C1; ein im Mode Select gespeichertes Projekt öffnet im Mode Sound. **Lanes** heißt jetzt **Top Lane** und zeigt die Lane der ersten Zeile; ein gespeicherter Wert kann um eine Lane verrutscht sein. **Clear** ist jetzt der Button **Clear Lane**. Automation und Q-Link-Zuordnungen hinter den Zellen zeigen nach dem Update auf andere Parameter.

## Projekte aus Version 2.3

Pad Note bedeutet jetzt „16 weiße Tasten ab diesem C“ statt „16 Noten in Folge“. Der Standard C-2 bleibt C-2, andere Werte bitte neu einstellen. Samples, die mit 2.2 oder 2.3 von den Laufwerken gewählt wurden, lädt das Projekt weiter über ihren Pfad; auf SOUND zeigt **Sample** dann `Intern`, bis du eine Datei aus `Content` wählst. Automation und Q-Link-Zuordnungen auf Parametern hinter den Lane-Reglern zeigen nach dem Update auf andere Parameter.

## Projekte aus Version 2.2 und älter

Ab 2.3 gibt es den Mode **Play** nicht mehr; Pattern feuern die Trigger-Noten ab **Pad Note** ab. Ein Projekt, das im Mode Play gespeichert wurde, öffnet im Mode Select. Die Regler **Layout** und **Page** sind entfallen (das Raster folgt der Länge), **Top Lane** heißt jetzt **Lanes**. Automation und Q-Link-Zuordnungen auf Parametern hinter „Swing“ zeigen nach dem Update auf andere Parameter.

## Projekte aus Version 2.0

Pattern und Sounds bleiben erhalten. Die Pad- und MPE-Einstellungen (Pad Note, Pad Order, Pad Axes, Pad Flip, Pad Bank, Edit Vel) gibt es nicht mehr; an ihre Stelle treten **Low Key** und **Velocity**.

## Projekte aus Version 1.x

Ein mit DrumGrid 1.x gespeichertes Pattern wird beim Laden zu Pattern 1 (Länge 16, 32 oder 64 Steps, je nachdem, wie weit es benutzt war). Step-Velocities, Swing, Master, Bus Drive/Tone sowie Level, Tune, Decay und Drive der Lanes bleiben erhalten. Die alte Länge, Lane- und Seitenwahl und der Schalter „Pads“ (Play/Steps) gibt es nicht mehr; an seine Stelle tritt der Mode.
