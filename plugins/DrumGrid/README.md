# DrumGrid – Bedienungsanleitung

DrumGrid ist eine Drum-Machine als Plugin für die Akai MPC (gebaut und gedacht für die MPC Live III): 16 Drum-Sounds und 16 Pattern mit je eigener Länge (1–64 Steps). Programmiert wird im 8×8-Raster am Bildschirm oder mit den weißen Tasten eines Keyboards. Eigene Trigger-Noten (z.B. die MPC-Pads) feuern die Pattern ab, wie Drumloops auf einem Sampler-Pad; Clip und Arranger nehmen diese Trigger auf.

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

Unten wählst du zwischen vier Seiten:

- **GRID:** Pattern bauen (Raster und Velocity)
- **PATTERN:** Pattern wählen, Trigger-Einstellungen
- **SOUND:** Sample und alle Regler einer Lane
- **SETUP:** Summe, Tastatur und Anzeigen

## Die drei Modi

**Mode** (oben links auf GRID, PATTERN und SOUND, überall derselbe Schalter) bestimmt, was eine Taste auf dem Keyboard tut. Das Plugin erfährt nicht, welche Seite die MPC gerade zeigt, deshalb schaltest du den Mode selbst um.

| Mode | Tasten |
|---|---|
| **Edit** | weiße Tasten ab C1 schalten Steps im Raster **ein** |
| **Select** | weiße Tasten ab C1 wählen Pattern 1–16 zum Bearbeiten |
| **Sound** | jede Taste spielt die Lane, die auf SOUND gewählt ist (zum Einstellen des Klangs) |

Es zählen nur die **weißen Tasten**, ab **Low Key** (SETUP, Standard **C1** = Note 36): C1 ist die erste, D1 die zweite, E1 die dritte … C2 die achte, D2 die neunte. Schwarze Tasten tun nichts. Liegt dein Keyboard anders, transponierst du es oder stellst **Low Key** um (C-1, C0, C1, C2, C3).

Unabhängig vom Mode feuern die **Trigger-Noten** Pattern ab (siehe „Pattern abfeuern“). Was zuletzt ankam, zeigt **Note In** auf SETUP.

### EDIT: Pattern bauen

Das Raster rechts auf GRID zeigt das gewählte **Pattern**. Steps schaltest du auf zwei Wegen:

- **Am Bildschirm:** Zelle antippen schaltet den Step ein (mit dem Wert von **Velocity**) oder aus. **Ausschalten geht nur hier.**
- **Mit dem Keyboard:** Die weißen Tasten ab C1 schalten die Zellen in Lese-Reihenfolge (von links oben zeilenweise) **ein**, mit der Anschlagstärke der Taste. Ist der Step schon an, bekommt er die neue Anschlagstärke; so spielst du Velocities nach, ohne Steps zu verlieren.

Beim Einschalten hörst du den Sound.

**Velocity** (neben dem Raster) gilt immer für den **zuletzt eingeschalteten Step**: Nach einem Tastenanschlag zeigt sie dessen Anschlagstärke, und wenn du sie drehst, änderst du diesen Step. Für Steps, die du am Bildschirm einschaltest, ist sie zugleich die Velocity. Wechselst du das Pattern, ändert sie keinen Step mehr, bis du wieder einen einschaltest.

Die Farbe einer Zelle zeigt die Velocity: blass = leise, kräftig = laut (8 Stufen).

Wie viele Lanes das Raster zeigt, folgt aus der **Length** des Patterns:

| Length | Raster |
|---|---|
| 33–64 Steps | 1 Lane, alle 8 Zeilen |
| 17–32 Steps | 2 Lanes, je 4 Zeilen |
| 9–16 Steps | 4 Lanes, je 2 Zeilen |
| 1–8 Steps | 8 Lanes, eine Zeile pro Lane |

- **Lanes** schiebt das Fenster durch die 16 Lanes: bei 16 Steps `1-4`, `2-5` … `13-16`, bei 32 Steps `1-2`, `2-3` … `15-16`, bei 64 Steps eine Lane (`1` … `16`). Links neben dem Raster stehen Nummer und Name jeder angezeigten Lane. Die Lanes wechseln sich farblich ab (orange/türkis).
- Die Keyboard-Tasten folgen dem Raster: Bei 32 Steps sind C1 bis F5 (32 weiße Tasten) die Steps der oberen Lane, ab G5 die der unteren. Meist reichen die ersten 32 Tasten.
- **Length** ist die Länge des gewählten Patterns, 1–64 Steps (ein Step = eine 16tel). Zellen hinter dem Pattern-Ende (z.B. die letzten 3 jeder Zeile bei 5 Steps) sind dunkel und lassen sich nicht schalten.
- **Swing** verschiebt jede zweite 16tel (0–50 %), für alle Pattern.
- **Loop** (Standard **Off**): **On** spielt das gewählte Pattern im Takt mit, solange die MPC läuft, damit du beim Bauen hörst, was du baust. Bei **Off** laufen nur Pattern, die per Trigger-Note gestartet wurden; so stört nichts, wenn Clip oder Arranger die Pattern abspielen.
- Die Lauflicht-Balken links und unter dem Raster zeigen, welcher Step gerade spielt.

### PATTERN: wählen

Rechts auf PATTERN liegen die 16 Pattern als 4×4-Feld, Pattern 1 oben links. Antippen wählt das Pattern, das GRID dann zeigt. Daneben: **Length** des Patterns, **Trigger**, **Voices**, **Play Vel**, **Pad Note** und **Playing** (welche Pattern gerade laufen).

Mit dem Keyboard wählst du ein Pattern im Mode **Select**: C1 = Pattern 1, D1 = Pattern 2 … D3 = Pattern 16.

### Pattern abfeuern (Pads, Clip, Arranger)

Die 16 Noten ab **Pad Note** (PATTERN, Standard **C-2**, also die Noten 0–15) feuern Pattern 1–16 ab: Note 0 = Pattern 1, Note 1 = Pattern 2 … Note 15 = Pattern 16. Sie wirken **in jedem Mode**, sofort beim Anschlag, im Tempo der MPC (fehlt die Tempo-Angabe der MPC, mit 120 BPM).

So richtest du es ein: Lege die 16 Pads der MPC auf die Noten 0–15 (Pad 1 = Note 0 …). Dann spielst du mit den Pads die Pattern wie Drumloops auf einem Sampler-Pad, und **was Clip oder Arranger aufnehmen, sind genau diese Trigger**. Bearbeitest du währenddessen ein Pattern (Mode Edit, Keyboard und Raster), feuern die aufgenommenen Trigger weiter, und du hörst die Änderung beim nächsten Durchlauf.

Wichtig: DrumGrid kann nicht unterscheiden, ob eine Note live gespielt oder vom Sequencer der MPC kommt. Getrennt wird nur über die Tonhöhe. Nimm deshalb nur die Trigger-Noten auf; Keyboard-Tasten zum Bearbeiten sollten nicht in einem Clip landen (sonst schalten sie beim Abspielen Steps ein).

Wie ein Pattern läuft, bestimmt **Trigger**:

| Trigger | Verhalten |
|---|---|
| **Fire** | spielt das Pattern einmal bis zum Ende; ein neuer Anschlag derselben Note startet es von vorn |
| **Gate** | spielt (und wiederholt) das Pattern, solange die Note gehalten wird |
| **Loop** | wiederholt das Pattern, bis dieselbe Note noch einmal angeschlagen wird |

**Voices:** **Mono** (Standard) – ein neues Pattern beendet das laufende, z.B. vom Refrain ins Fill-in. **Poly** – Pattern überlagern sich.

**Play Vel:** **On** macht die Pattern so laut, wie du anschlägst; **Off** (Standard) spielt sie immer mit den gespeicherten Step-Velocities.

Beispiel: Pattern 1 = Strophe (32 Steps), Pattern 2 = Refrain (32 Steps), Pattern 3 = Fill-in (8 Steps). Mit Trigger **Fire** und Voices **Mono** spielst du den Song über die Pads 1, 2 und 3 und nimmst ihn im Arranger auf.

Liegt **Pad Note** im Bereich der Keyboard-Tasten oder der Sound-Noten, gewinnen die Trigger-Noten.

### Die Sounds direkt spielen

Die 16 Noten direkt unter **Low Key** spielen die 16 Sounds, in jedem Mode. Bei Low Key C1 sind das die Noten 20–35 (G#-1 bis B0): Note 20 = Kick, 21 = Snare … 35 = Clave. Im Mode **Sound** spielt dagegen jede Taste die Lane, die auf SOUND gewählt ist.

## SOUND: alles zu einer Lane

**Lane** (1–16) wählt die Lane, alle Regler der Seite gelten für sie. Im Mode **Sound** spielt jede Taste diese Lane, so hörst du jede Änderung sofort.

### Sample von der MPC wählen

- **Folder:** `Intern` ist der eingebaute Sound der Lane. Weiter rechts folgen alle Ordner mit WAV-Dateien, die DrumGrid auf den Laufwerken der MPC gefunden hat: unter `Expansions` und `samples` auf der internen Platte, der SD-Karte und angeschlossenen USB-Laufwerken. Angezeigt wird der Ordnername, bei Expansions mit dem Namen der Expansion davor (z.B. `Vintage Kit/Kicks`).
- **Sample:** die WAV-Datei in diesem Ordner.

Sobald du einen Regler kurz loslässt, lädt DrumGrid die Datei im Hintergrund und spielt sie einmal an. Beim Ordnerwechsel ist das die erste Datei des Ordners. Lange Namen werden in der Mitte gekürzt (`Kick_Vintage_Analog_042` wird zu `Kick_Vint..log_042`).

Nach dem Laden des Plugins zeigt **Folder** kurz `Scanning`, bis die Laufwerke durchsucht sind. Neue Dateien auf der Platte sieht DrumGrid erst, wenn du das Plugin neu lädst.

Das Projekt speichert für jede Lane den Pfad der Datei. Fehlt die Datei beim nächsten Laden, spielt die Lane ihren eingebauten Sound.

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

Jede Lane hat diese Werte auch als eigene Parameter (z.B. „Snare Lvl“), die sich automatisieren lassen.

## SETUP

| Einstellung | Wofür |
|---|---|
| Master | Gesamtlautstärke |
| Bus Drive, Bus Tone | Sättigung und Tiefpass auf der Summe (Bus Tone 20000 Hz = offen) |
| Low Key | erste weiße Taste: C-1, C0, **C1** (Standard, Note 36), C2 oder C3 |
| Note In | Anzeige: die letzte Note und was sie getan hat, z.B. `E1 Kick 3` (Step 3 der Kick), `E1 Pattern 3`, `D-2 Fire 3` (Trigger-Note), `G#-1 Kick` (Sound gespielt), `C#1 -` (nichts), `A3 past end` (Zelle hinter dem Pattern-Ende) |

## Die Sounds

| Lane | | Lane | | Lane | | Lane |
|---|---|---|---|---|---|---|
| 1 Kick | | 5 OHat (Open Hat) | | 9 Rim | | 13 Ride |
| 2 Snare | | 6 LTom | | 10 Shaker | | 14 Conga |
| 3 Clap | | 7 HTom | | 11 Cowbell | | 15 Bongo |
| 4 CHat (Closed Hat) | | 8 Perc | | 12 Crash | | 16 Clave |

Die Closed Hat würgt eine klingende Open Hat ab, wie bei einer echten Drum Machine. Die eingebauten Sounds sind eigene, 909-inspirierte Klänge, die beim Laden des Plugins erzeugt werden, keine Roland-Samples.

## Eigene Samples

Am einfachsten wählst du Samples auf der Seite SOUND (siehe oben). Die folgenden Wege legen fest, was **Intern** für eine Lane bedeutet, also ihren Standard-Sound.

Erlaubt sind 8/16/24/32 Bit oder 32 Bit Float, Mono oder Stereo, jede Samplerate und höchstens 10 Sekunden (Längeres wird abgeschnitten). Diese Samples werden beim Laden des Plugins eingelesen; nach einer Änderung das Plugin auf der Spur neu laden.

**Weg 1 – Datei in den Plugin-Ordner legen:** Unter `Content/Samples/` eine Datei mit dem Namen der Lane ablegen: `kick.wav`, `snare.wav`, `clap.wav`, `closedhat.wav`, `openhat.wav`, `lowtom.wav`, `hightom.wav`, `perc.wav`, `rim.wav`, `shaker.wav`, `cowbell.wav`, `crash.wav`, `ride.wav`, `conga.wav`, `bongo.wav`, `clave.wav`.

**Weg 2 – `Content/samples.txt`:** Pro Zeile `lane = datei`, zum Beispiel:

```text
kick  = Samples/meine-kick.wav
snare = /media/az0/Samples/Snare 01.wav
```

Relative Pfade beziehen sich auf den `Content`-Ordner, absolute Pfade können überall hinzeigen, z.B. auf die interne Platte der MPC. Statt des Namens geht auch die Lane-Nummer (1–16).

**`DrumGrid-Info.txt`:** Bei jedem Laden schreibt DrumGrid diese Datei in seinen Plugin-Ordner. Darin steht, welche Datei jede Lane spielt, was nicht geladen werden konnte und warum, und welche Laufwerke und Ordner das Plugin auf der MPC sieht.


## Projekte aus Version 2.2 und älter

Ab 2.3 gibt es den Mode **Play** nicht mehr; Pattern feuern die Trigger-Noten ab **Pad Note** ab. Ein Projekt, das im Mode Play gespeichert wurde, öffnet im Mode Select. Die Regler **Layout** und **Page** sind entfallen (das Raster folgt der Länge), **Top Lane** heißt jetzt **Lanes**. Automation und Q-Link-Zuordnungen auf Parametern hinter „Swing“ zeigen nach dem Update auf andere Parameter.

## Projekte aus Version 2.0

Pattern und Sounds bleiben erhalten. Die Pad- und MPE-Einstellungen (Pad Note, Pad Order, Pad Axes, Pad Flip, Pad Bank, Edit Vel) gibt es nicht mehr; an ihre Stelle treten **Low Key** und **Velocity**.

## Projekte aus Version 1.x

Ein mit DrumGrid 1.x gespeichertes Pattern wird beim Laden zu Pattern 1 (Länge 16, 32 oder 64 Steps, je nachdem, wie weit es benutzt war). Step-Velocities, Swing, Master, Bus Drive/Tone sowie Level, Tune, Decay und Drive der Lanes bleiben erhalten. Die alte Länge, Lane- und Seitenwahl und der Schalter „Pads“ (Play/Steps) gibt es nicht mehr; an seine Stelle tritt der Mode.
