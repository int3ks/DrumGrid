# DrumGrid – Bedienungsanleitung

DrumGrid ist eine Drum-Machine als Plugin für die Akai MPC (gebaut und gedacht für die MPC Live III): 16 Drum-Sounds, 16 Pattern mit je eigener Länge (1–64 Steps), und die 16 Pads als 8×8-Raster zum Programmieren. Im PLAY-Modus feuert jedes Pad ein Pattern ab, wie ein Drumloop auf einem Sampler-Pad.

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

## Die zwei Modi

Oben links auf der Seite **GRID** schaltest du zwischen **Edit** und **Play** um.

### EDIT: Pattern bauen

Das Raster rechts auf GRID zeigt das gewählte **Pattern**. Jede Zelle ist ein Step; antippen schaltet ihn ein oder aus (beim Einschalten hörst du den Sound). Mit MPE schalten auch die Pads die Zellen (siehe unten).

Wie die 64 Zellen aufgeteilt sind, bestimmt **Layout**:

| Layout | Raster | Bedeutung |
|---|---|---|
| **1x64** | 1 Lane × 64 Steps | alle 8 Zeilen gehören zur gewählten Lane |
| **2x32** | 2 Lanes × 32 Steps | Zeilen 1–4: Lane, Zeilen 5–8: die nächste Lane |
| **4x16** | 4 Lanes × 16 Steps | je 2 Zeilen pro Lane |
| **8x8** | 8 Lanes × 8 Steps | jede Zeile eine Lane |

- **Lane** wählt die oberste Lane; die weiteren folgen in der Reihenfolge der Sound-Liste (z.B. Kick, Snare, Clap, CHat). Die Lanes wechseln sich farblich ab (orange/türkis), der Streifen rechts vom Raster zeigt, welche Zeilen zusammengehören.
- **Length** ist die Länge des gewählten Patterns, 1–64 Steps (ein Step = eine 16tel). Zellen hinter dem Pattern-Ende sind dunkel und lassen sich nicht schalten.
- **Page** blättert, wenn das Pattern länger ist als das Raster zeigt (z.B. 8x8 und 32 Steps: Page 1 = Steps 1–8, Page 2 = 9–16 …). Die Anzeige nennt die Steps der Seite.
- **Swing** verschiebt jede zweite 16tel (0–50 %), für alle Pattern.
- Die Lauflicht-Balken links und unter dem Raster zeigen, welcher Step gerade spielt.

Während die MPC abspielt, läuft das gewählte Pattern im Edit-Modus im Takt mit, damit du hörst, was du baust. Bei gestoppter MPC ist es still.

### PLAY: Pattern abfeuern

Im Play-Modus startet **Pad 1–16 das Pattern 1–16**, sofort beim Anschlag, im Tempo der MPC (fehlt die Tempo-Angabe der MPC, mit 120 BPM). Wie es läuft, bestimmt **Trigger**:

| Trigger | Verhalten |
|---|---|
| **Fire** | spielt das Pattern einmal bis zum Ende; ein neuer Schlag auf dasselbe Pad startet es von vorn |
| **Gate** | spielt (und wiederholt) das Pattern, solange das Pad gedrückt ist |
| **Loop** | wiederholt das Pattern, bis dasselbe Pad noch einmal geschlagen wird |

**Voices** auf SETUP: **Mono** (Standard) – ein neues Pattern beendet das laufende, z.B. vom Refrain ins Fill-in. **Poly** – Pattern überlagern sich.

**Play Vel** auf SETUP: **On** macht die Pattern so laut, wie du das Pad schlägst; **Off** (Standard) spielt sie immer mit den gespeicherten Step-Velocities.

Beispiel: Pattern 1 = Strophe (32 Steps), Pattern 2 = Refrain (32 Steps), Pattern 3 = Fill-in (8 Steps). Mit Trigger **Fire** und Voices **Mono** spielst du den Song live über die Pads. **Playing** auf SETUP zeigt, welche Pattern gerade laufen.

Pattern bearbeiten geht auch im Play-Modus: Pattern wählen und im Raster antippen.

### Die Sounds direkt spielen

Die 16 Noten oberhalb der Pattern-Pads (Standard: 52–67, also Pad-Bank B) spielen die 16 Sounds direkt, in beiden Modi.

## SOUND: alles zu einer Lane

**Sound** wählt die Lane, alle Regler darunter gelten für sie:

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
| Voices, Play Vel | siehe PLAY |
| Pad Note | Note, die Pad 1 sendet (Standard 36) |
| Pad Order | `1 Bottom`: Pad 1 ist unten links (MPC-Standard). `1 Top`: Pad 1 ist oben links |
| Pad Axes, Pad Flip | Richtung der Pad-Position bei MPE (siehe unten) |
| Pad Bank | ohne MPE: welche zwei Raster-Zeilen die 16 Pads schalten |
| Edit Vel | Velocity neuer Steps: `Pad` = Anschlagstärke (Antippen am Bildschirm = 100), sonst fester Wert |
| Playing, Pad In, Pad XY | Anzeigen: laufende Pattern, letzter Pad-Anschlag und seine Position |

## Pads als 8×8-Raster (EDIT)

**Mit MPE (64 Zellen):** Jedes Pad steht für 2×2 Zellen des Rasters. Welche davon geschaltet wird, hängt davon ab, wo du das Pad triffst: oben links, oben rechts, unten links oder unten rechts. Die Pad-Reihen entsprechen den Raster-Reihen: die oberste Pad-Reihe schaltet die Zeilen 1–2, die unterste die Zeilen 7–8. Das gilt in jedem Layout, d.h. bei 2x32 schalten die oberen zwei Pad-Reihen die erste Lane, die unteren zwei die zweite.

So schaltest du es ein (auf der MPC noch nicht getestet):
1. Auf der Spur die MPE-Ausgabe einschalten (in den Spur-/Programm-Einstellungen der MPC).
2. In DrumGrid auf GRID oben rechts **MPE** antippen und **MPE On** einschalten.
3. Mode **Edit**, Pattern und Layout wählen, auf die Pads tippen.

**Ohne MPE (16 Zellen):** Jedes Pad schaltet eine Zelle in den zwei Zeilen, die **Pad Bank** auswählt (Bank 1 = Zeilen 1–2, …). Die obere Pad-Reihe ist die linke Hälfte der ersten Zeile, die zweite die rechte Hälfte, und so weiter.

**Einstellen, falls es nicht passt:** **Pad In** zeigt Note, MIDI-Kanal, erkanntes Pad und Viertel (z.B. `N48 C3 P13 TL`), **Pad XY** die Position (`B` = Pitch Bend −1 links … +1 rechts, `S` = Slide/CC 74, 0 unten … 1 oben). Mit **Pad Axes** (welcher Wert links/rechts ist) und **Pad Flip** (Richtung umdrehen) lässt sich das anpassen. Falls die MPC die Position relativ zum ersten Aufsetzen schickt (Bend beginnt dann immer bei 0), funktioniert die Viertel-Erkennung so nicht. Das zeigt *Pad XY* sofort, schreib mir dann die Werte.

**Controller ohne MPE (z.B. Launchpad):** Im Edit-Modus und bei ausgeschaltetem MPE schalten Noten 36–99 auf MIDI-Kanal 16 direkt die 64 Zellen: je vier aufeinanderfolgende Noten gehören zu einem Pad (oben links, oben rechts, unten links, unten rechts), die Pads zählen von oben links zeilenweise.

Für die Pad-Beleuchtung bietet das SDK keine Schnittstelle.

## Die Sounds

| Lane | | Lane | | Lane | | Lane |
|---|---|---|---|---|---|---|
| 1 Kick | | 5 OHat (Open Hat) | | 9 Rim | | 13 Ride |
| 2 Snare | | 6 LTom | | 10 Shaker | | 14 Conga |
| 3 Clap | | 7 HTom | | 11 Cowbell | | 15 Bongo |
| 4 CHat (Closed Hat) | | 8 Perc | | 12 Crash | | 16 Clave |

Die Closed Hat würgt eine klingende Open Hat ab, wie bei einer echten Drum Machine. Die eingebauten Sounds sind eigene, 909-inspirierte Klänge, die beim Laden des Plugins erzeugt werden, keine Roland-Samples.

## Eigene Samples

Jede Lane kann statt des eingebauten Sounds eine WAV-Datei spielen. Erlaubt sind 8/16/24/32 Bit oder 32 Bit Float, Mono oder Stereo, jede Samplerate und höchstens 10 Sekunden (Längeres wird abgeschnitten). Samples werden beim Laden des Plugins eingelesen; nach einer Änderung das Plugin auf der Spur neu laden.

**Weg 1 – Datei in den Plugin-Ordner legen:** Unter `Content/Samples/` eine Datei mit dem Namen der Lane ablegen: `kick.wav`, `snare.wav`, `clap.wav`, `closedhat.wav`, `openhat.wav`, `lowtom.wav`, `hightom.wav`, `perc.wav`, `rim.wav`, `shaker.wav`, `cowbell.wav`, `crash.wav`, `ride.wav`, `conga.wav`, `bongo.wav`, `clave.wav`.

**Weg 2 – `Content/samples.txt`:** Pro Zeile `lane = datei`, zum Beispiel:

```text
kick  = Samples/meine-kick.wav
snare = /media/az0/Samples/Snare 01.wav
```

Relative Pfade beziehen sich auf den `Content`-Ordner, absolute Pfade können überall hinzeigen, z.B. auf die interne Platte der MPC. Statt des Namens geht auch die Lane-Nummer (1–16).

**`DrumGrid-Info.txt`:** Bei jedem Laden schreibt DrumGrid diese Datei in seinen Plugin-Ordner. Darin steht, welche Datei jede Lane spielt, was nicht geladen werden konnte und warum, und welche Laufwerke und Ordner das Plugin auf der MPC sieht.

Eine Auswahl der Samples direkt am MPC-Bildschirm gibt es noch nicht.

## Projekte aus Version 1.x

Ein mit DrumGrid 1.x gespeichertes Pattern wird beim Laden zu Pattern 1 (Länge 16, 32 oder 64 Steps, je nachdem, wie weit es benutzt war). Step-Velocities, Swing, Master, Bus Drive/Tone, die Pad-Einstellungen sowie Level, Tune, Decay und Drive der Lanes bleiben erhalten. Die alte Länge, Lane- und Seitenwahl und der Schalter „Pads“ (Play/Steps) gibt es nicht mehr; an seine Stelle tritt der Mode.
