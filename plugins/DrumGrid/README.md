# DrumGrid – Bedienungsanleitung

DrumGrid ist eine Drum-Machine als Plugin für die Akai MPC (gebaut und gedacht für die MPC Live III): 16 Drum-Sounds und 16 Pattern mit je eigener Länge (1–64 Steps). Programmiert wird im 8×8-Raster am Bildschirm oder mit den weißen Tasten eines Keyboards. Im PLAY-Modus feuert jede Taste ein Pattern ab, wie ein Drumloop auf einem Sampler-Pad.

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
- **PATTERN:** Pattern wählen und abfeuern
- **SOUND:** Sample und alle Regler einer Lane
- **SETUP:** Summe, Tastatur und Anzeigen

## Die drei Modi

**Mode** (oben links auf GRID und PATTERN) bestimmt, was eine Taste auf dem Keyboard tut:

| Mode | Weiße Tasten ab C1 |
|---|---|
| **Edit** | schalten Steps im Raster ein und aus |
| **Play** | feuern Pattern 1–16 ab |
| **Select** | wählen Pattern 1–16 zum Bearbeiten |

Es zählen nur die **weißen Tasten**, ab **Low Key** (SETUP, Standard **C1** = Note 36): C1 ist die erste, D1 die zweite, E1 die dritte … C2 die achte, D2 die neunte. Schwarze Tasten tun nichts. Liegt dein Keyboard anders, transponierst du es oder stellst **Low Key** um (C-1, C0, C1, C2, C3).

Die Pads der MPC senden Noten wie ein Keyboard. Sie tun also, was ihre Note tut: Ein Pad auf Note 40 (E1) schaltet im Edit-Modus den dritten Step und feuert im Play-Modus Pattern 3. Welche Note ein Pad sendet, stellst du in der MPC ein. Was zuletzt ankam, zeigt **Note In** auf SETUP.

### EDIT: Pattern bauen

Das Raster rechts auf GRID zeigt das gewählte **Pattern**. Steps schaltest du auf zwei Wegen:

- **Am Bildschirm:** Zelle antippen schaltet den Step ein (mit dem Wert von **Velocity**) oder aus.
- **Mit dem Keyboard:** Die weißen Tasten ab C1 schalten die Zellen in Lese-Reihenfolge (von links oben zeilenweise), mit der Anschlagstärke der Taste. Noch einmal dieselbe Taste schaltet den Step wieder aus.

Beim Einschalten hörst du den Sound.

**Velocity** (neben dem Raster) gilt immer für den **zuletzt eingeschalteten Step**: Nach einem Tastenanschlag zeigt sie dessen Anschlagstärke, und wenn du sie drehst, änderst du diesen Step. Für Steps, die du am Bildschirm einschaltest, ist sie zugleich die Velocity. Wechselst du das Pattern, ändert sie keinen Step mehr, bis du wieder einen einschaltest.

Die Farbe einer Zelle zeigt die Velocity: blass = leise, kräftig = laut (8 Stufen).

Wie die 64 Zellen aufgeteilt sind, bestimmt **Layout**:

| Layout | Raster | Bedeutung |
|---|---|---|
| **1x64** | 1 Lane × 64 Steps | alle 8 Zeilen gehören zur gewählten Lane |
| **2x32** | 2 Lanes × 32 Steps | Zeilen 1–4: Lane, Zeilen 5–8: die nächste Lane |
| **4x16** | 4 Lanes × 16 Steps | je 2 Zeilen pro Lane |
| **8x8** | 8 Lanes × 8 Steps | jede Zeile eine Lane |

Die Keyboard-Tasten folgen dem Raster: Bei 2x32 sind C1 bis F5 (32 weiße Tasten) die Steps der oberen Lane, ab G5 folgen die der unteren.

- **Top Lane** wählt die oberste Lane; die weiteren folgen in der Reihenfolge der Sound-Liste (z.B. Kick, Snare, Clap, CHat). Die Lanes wechseln sich farblich ab (orange/türkis), der Streifen rechts vom Raster zeigt, welche Zeilen zusammengehören.
- **Length** ist die Länge des gewählten Patterns, 1–64 Steps (ein Step = eine 16tel). Zellen hinter dem Pattern-Ende sind dunkel und lassen sich nicht schalten.
- **Page** blättert, wenn das Pattern länger ist, als das Raster pro Lane zeigt. Beispiel: Layout 2x32 und ein Pattern mit 64 Steps: Page 1 zeigt die Steps 1–32, Page 2 die Steps 33–64. Bei 1x64 gibt es nur eine Seite. Die Anzeige nennt die Steps der Seite.
- **Swing** verschiebt jede zweite 16tel (0–50 %), für alle Pattern.
- Die Lauflicht-Balken links und unter dem Raster zeigen, welcher Step gerade spielt.

Während die MPC abspielt, läuft das gewählte Pattern im Edit-Modus im Takt mit, damit du hörst, was du baust. Bei gestoppter MPC ist es still.

### PATTERN: wählen und abfeuern

Rechts auf PATTERN liegen die 16 Pattern als 4×4-Feld, Pattern 1 oben links. Antippen wählt das Pattern, das GRID dann zeigt. Daneben: **Length** des Patterns, **Trigger**, **Voices**, **Play Vel** und **Playing** (welche Pattern gerade laufen).

Mit dem Keyboard wählst du ein Pattern im Mode **Select**: C1 = Pattern 1, D1 = Pattern 2 … D3 = Pattern 16.

### PLAY: Pattern abfeuern

Im Play-Modus startet die **weiße Taste n ab C1 das Pattern n** (C1 = 1, D1 = 2 … C2 = 8, D2 = 9 … D3 = 16), sofort beim Anschlag, im Tempo der MPC (fehlt die Tempo-Angabe der MPC, mit 120 BPM). Wie es läuft, bestimmt **Trigger**:

| Trigger | Verhalten |
|---|---|
| **Fire** | spielt das Pattern einmal bis zum Ende; ein neuer Anschlag derselben Taste startet es von vorn |
| **Gate** | spielt (und wiederholt) das Pattern, solange die Taste gedrückt ist |
| **Loop** | wiederholt das Pattern, bis dieselbe Taste noch einmal angeschlagen wird |

**Voices:** **Mono** (Standard) – ein neues Pattern beendet das laufende, z.B. vom Refrain ins Fill-in. **Poly** – Pattern überlagern sich.

**Play Vel:** **On** macht die Pattern so laut, wie du die Taste anschlägst; **Off** (Standard) spielt sie immer mit den gespeicherten Step-Velocities.

Beispiel: Pattern 1 = Strophe (32 Steps), Pattern 2 = Refrain (32 Steps), Pattern 3 = Fill-in (8 Steps). Mit Trigger **Fire** und Voices **Mono** spielst du den Song live über C1, D1 und E1.

Pattern bearbeiten geht auch im Play-Modus: Pattern auf PATTERN antippen und im Raster antippen.

### Die Sounds direkt spielen

Die 16 Noten direkt unter **Low Key** spielen die 16 Sounds, in jedem Modus. Bei Low Key C1 sind das die Noten 20–35 (G#-1 bis B0): Note 20 = Kick, 21 = Snare … 35 = Clave.

## SOUND: alles zu einer Lane

**Lane** (1–16) wählt die Lane, alle Regler der Seite gelten für sie.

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
| Note In | Anzeige: die letzte Note und was sie getan hat, z.B. `E1 Kick 3` (Step 3 der Kick), `E1 Pattern 3`, `G#-1 Kick` (Sound gespielt), `C#1 -` (nichts), `A3 past end` (Zelle hinter dem Pattern-Ende) |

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


## Projekte aus Version 2.0

Pattern und Sounds bleiben erhalten. Die Pad- und MPE-Einstellungen (Pad Note, Pad Order, Pad Axes, Pad Flip, Pad Bank, Edit Vel) gibt es nicht mehr; an ihre Stelle treten **Low Key** und **Velocity**.

## Projekte aus Version 1.x

Ein mit DrumGrid 1.x gespeichertes Pattern wird beim Laden zu Pattern 1 (Länge 16, 32 oder 64 Steps, je nachdem, wie weit es benutzt war). Step-Velocities, Swing, Master, Bus Drive/Tone sowie Level, Tune, Decay und Drive der Lanes bleiben erhalten. Die alte Länge, Lane- und Seitenwahl und der Schalter „Pads“ (Play/Steps) gibt es nicht mehr; an seine Stelle tritt der Mode.
