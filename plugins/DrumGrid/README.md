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

- **Lanes** schiebt das Fenster durch die 16 Lanes: bei 16 Steps `1-4`, `2-5` … `13-16`, bei 32 Steps `1-2`, `2-3` … `15-16`, bei 64 Steps eine Lane (`1` … `16`). Links neben dem Raster stehen Nummer und Name jeder angezeigten Lane.
- **Farben:** Jede Lane hat ihre feste Farbe (Standard: Kick gelb, Snare blau, Clap rot, CHat grün, OHat türkis …), im Raster und beim Namen. Schiebst du das Fenster, wandern die Farben mit: Bei 32 Steps zeigt `1-2` oben gelb (Kick) und unten blau (Snare), `2-3` oben blau und unten rot (Clap). Die Farbe stellst du auf SOUND mit **Color** ein. Die Helligkeit einer Zelle zeigt die Velocity.
- Die Keyboard-Tasten folgen dem Raster: Bei 32 Steps sind C1 bis F5 (32 weiße Tasten) die Steps der oberen Lane, ab G5 die der unteren. Meist reichen die ersten 32 Tasten.
- **Length** ist die Länge des gewählten Patterns, 1–64 Steps (ein Step = eine 16tel). Zellen hinter dem Pattern-Ende (z.B. die letzten 3 jeder Zeile bei 5 Steps) sind dunkel und lassen sich nicht schalten.
- **Swing** verschiebt jede zweite 16tel (0–50 %), für alle Pattern.
- **Clear** löscht das gewählte Pattern: einmal tippen, der Schalter zeigt `Sure?`; innerhalb von 3 Sekunden noch einmal tippen, alle Steps sind aus (die Länge bleibt). Ohne zweites Tippen springt er zurück, und nichts passiert.
- **Loop** (Standard **Off**): **On** spielt das gewählte Pattern im Takt mit, solange die MPC läuft, damit du beim Bauen hörst, was du baust. Bei **Off** laufen nur Pattern, die per Trigger-Note gestartet wurden; so stört nichts, wenn Clip oder Arranger die Pattern abspielen.
- Die Lauflicht-Balken links und unter dem Raster zeigen, welcher Step gerade spielt.

### PATTERN: wählen

Rechts auf PATTERN liegen die 16 Pattern als 4×4-Feld, angeordnet wie die Pads der MPC: Pattern 1 unten links, 4 unten rechts, 13 oben links, 16 oben rechts. Antippen wählt das Pattern, das GRID dann zeigt. Daneben: **Length** des Patterns, **Trigger**, **Voices**, **Play Vel**, **Pad Note** und **Playing** (welche Pattern gerade laufen).

Mit dem Keyboard wählst du ein Pattern im Mode **Select**: C1 = Pattern 1, D1 = Pattern 2 … D3 = Pattern 16.

### Pattern abfeuern (Pads, Clip, Arranger)

Die **16 weißen Tasten ab Pad Note** (PATTERN, Standard **C-2**) feuern Pattern 1–16 ab: C = Pattern 1, D = 2, E = 3 … das nächste C = 8 … das D zwei Oktaven höher = 16. Schwarze Tasten in diesem Bereich feuern nichts. Die Trigger wirken **in jedem Mode**, sofort beim Anschlag, im Tempo der MPC (fehlt die Tempo-Angabe der MPC, mit 120 BPM).

So richtest du die Pads ein (die Pad-Einstellung der MPC kann ein Plugin nicht selbst setzen):

1. Auf der MPC für die Pads den Pad-Modus **Notes** wählen, Tonart **C**, Skala **Major**, **Start on root note** einschalten (z.B. auf Pad-Bank B). Dann sendet Pad 1 ein C, Pad 2 ein D und so weiter, nur weiße Tasten.
2. Pad 1 schlagen und auf SETUP bei **Note In** ablesen, welche Note ankommt (z.B. `C3 -`).
3. **Pad Note** auf genau dieses C stellen (C-2 bis C6). Danach zeigt Note In beim Pad-Schlag `C3 Fire 1`.

Leg die Pads am besten in eine andere Oktave als die Keyboard-Tasten ab **Low Key**: Wo sich beide überschneiden, gewinnen die Trigger.

Dann spielst du mit den Pads die Pattern wie Drumloops auf einem Sampler-Pad, und **was Clip oder Arranger aufnehmen, sind genau diese Trigger**. Bearbeitest du währenddessen ein Pattern (Mode Edit, Keyboard und Raster), feuern die aufgenommenen Trigger weiter, und du hörst die Änderung beim nächsten Durchlauf.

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

Liegt **Pad Note** im Bereich der Keyboard-Tasten oder der Sound-Noten, gewinnen die Trigger-Noten (nur ihre weißen Tasten; schwarze Tasten dazwischen tun weiter das, was sie ohne Pad Note täten).

### Die Sounds direkt spielen

Die 16 Noten direkt unter **Low Key** spielen die 16 Sounds, in jedem Mode. Bei Low Key C1 sind das die Noten 20–35 (G#-1 bis B0): Note 20 = Kick, 21 = Snare … 35 = Clave. Im Mode **Sound** spielt dagegen jede Taste die Lane, die auf SOUND gewählt ist.

## SOUND: alles zu einer Lane

**Lane** (1–16) wählt die Lane, alle Regler der Seite gelten für sie. Im Mode **Sound** spielt jede Taste diese Lane, so hörst du jede Änderung sofort.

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


## Projekte aus Version 2.3

Pad Note bedeutet jetzt „16 weiße Tasten ab diesem C“ statt „16 Noten in Folge“. Der Standard C-2 bleibt C-2, andere Werte bitte neu einstellen. Samples, die mit 2.2 oder 2.3 von den Laufwerken gewählt wurden, lädt das Projekt weiter über ihren Pfad; auf SOUND zeigt **Sample** dann `Intern`, bis du eine Datei aus `Content` wählst. Automation und Q-Link-Zuordnungen auf Parametern hinter den Lane-Reglern zeigen nach dem Update auf andere Parameter.

## Projekte aus Version 2.2 und älter

Ab 2.3 gibt es den Mode **Play** nicht mehr; Pattern feuern die Trigger-Noten ab **Pad Note** ab. Ein Projekt, das im Mode Play gespeichert wurde, öffnet im Mode Select. Die Regler **Layout** und **Page** sind entfallen (das Raster folgt der Länge), **Top Lane** heißt jetzt **Lanes**. Automation und Q-Link-Zuordnungen auf Parametern hinter „Swing“ zeigen nach dem Update auf andere Parameter.

## Projekte aus Version 2.0

Pattern und Sounds bleiben erhalten. Die Pad- und MPE-Einstellungen (Pad Note, Pad Order, Pad Axes, Pad Flip, Pad Bank, Edit Vel) gibt es nicht mehr; an ihre Stelle treten **Low Key** und **Velocity**.

## Projekte aus Version 1.x

Ein mit DrumGrid 1.x gespeichertes Pattern wird beim Laden zu Pattern 1 (Länge 16, 32 oder 64 Steps, je nachdem, wie weit es benutzt war). Step-Velocities, Swing, Master, Bus Drive/Tone sowie Level, Tune, Decay und Drive der Lanes bleiben erhalten. Die alte Länge, Lane- und Seitenwahl und der Schalter „Pads“ (Play/Steps) gibt es nicht mehr; an seine Stelle tritt der Mode.
