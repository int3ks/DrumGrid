# DrumGrid – Bedienungsanleitung

DrumGrid ist ein Drum-Instrument-Plugin für die Akai MPC (gebaut und gedacht für die MPC Live III): 16 Drum-Sounds und ein eigener Step-Sequencer mit bis zu 64 Steps, der im Tempo der MPC läuft.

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

## Die Seiten auf dem Touchscreen

| Seite | Inhalt |
|---|---|
| **STEPS** | Lane (welcher Sound), Page (1–8, je 8 Steps), Length (16/32/64 Steps), Swing, Step 1–8 an/aus, Master |
| **VELOCITY** | Anschlagstärke der 8 sichtbaren Steps der gewählten Lane |
| **MIXER** | Lautstärke jeder Lane |
| **TUNE** | Tonhöhe jeder Lane, ±12 Halbtöne |
| **DECAY** | Ausklingzeit jeder Lane (100 % = ganzer Sound) |

So baust du ein Pattern: Lane wählen, Page wählen, Steps antippen. Page 1 sind die Steps 1–8, Page 2 die Steps 9–16 und so weiter. Bei Length 16 werden nur die Pages 1–2 gespielt.

Der Sequencer läuft, solange die MPC abspielt, und folgt ihrem Tempo und ihrer Position. Bei gestoppter MPC ist er still; die Sounds lassen sich dann trotzdem über MIDI anspielen.

## Die Sounds

| Lane | Note | | Lane | Note |
|---|---|---|---|---|
| 1 Kick | 36 (C1) | | 9 Rim | 44 |
| 2 Snare | 37 | | 10 Shaker | 45 |
| 3 Clap | 38 | | 11 Cowbell | 46 |
| 4 CHat (Closed Hat) | 39 | | 12 Crash | 47 |
| 5 OHat (Open Hat) | 40 | | 13 Ride | 48 |
| 6 LTom | 41 | | 14 Conga | 49 |
| 7 HTom | 42 | | 15 Bongo | 50 |
| 8 Perc | 43 | | 16 Clave | 51 |

Die Noten gelten auf den MIDI-Kanälen 1–15. Noten außerhalb von 36–51 wiederholen die Belegung alle 16 Halbtöne (52 = Kick usw.). Die Closed Hat würgt eine klingende Open Hat ab, wie bei einer echten Drum Machine.

Die eingebauten Sounds sind eigene, 909-inspirierte Klänge, die beim Laden des Plugins erzeugt werden, keine Roland-Samples.

## Eigene Samples

Jede Lane kann statt des eingebauten Sounds eine WAV-Datei spielen. Erlaubt sind 8/16/24/32 Bit oder 32 Bit Float, Mono oder Stereo, jede Samplerate und höchstens 10 Sekunden (Längeres wird abgeschnitten). Samples werden beim Laden des Plugins eingelesen; nach einer Änderung das Plugin auf der Spur neu laden.

**Weg 1 – Datei in den Plugin-Ordner legen:** Unter `Content/Samples/` eine Datei mit dem Namen der Lane ablegen: `kick.wav`, `snare.wav`, `clap.wav`, `closedhat.wav`, `openhat.wav`, `lowtom.wav`, `hightom.wav`, `perc.wav`, `rim.wav`, `shaker.wav`, `cowbell.wav`, `crash.wav`, `ride.wav`, `conga.wav`, `bongo.wav`, `clave.wav`.

**Weg 2 – `Content/samples.txt`:** Pro Zeile `lane = datei`, zum Beispiel:

```text
kick  = Samples/meine-kick.wav
snare = /media/az0/Samples/Snare 01.wav
```

Relative Pfade beziehen sich auf den `Content`-Ordner, absolute Pfade können überall hinzeigen, z.B. auf die interne Platte der MPC. Statt des Namens geht auch die Lane-Nummer (1–16).

**`DrumGrid-Info.txt`:** Bei jedem Laden schreibt DrumGrid diese Datei in seinen Plugin-Ordner. Darin steht, welche Datei jede Lane spielt, was nicht geladen werden konnte und warum, und welche Laufwerke und Ordner das Plugin auf der MPC sieht. Daraus kannst du ablesen, unter welchem Pfad deine Samples auf der MPC liegen.

Eine Auswahl der Samples direkt am MPC-Bildschirm gibt es noch nicht, sie ist der nächste Schritt.

## Pads und Steps per MIDI (experimentell)

MIDI-Kanal 16, Noten 36–99 schalten die Steps 1–64 der gewählten Lane um. Je vier aufeinanderfolgende Noten gehören zu einem Pad (oben links, oben rechts, unten links, unten rechts), und die 16 Pads ergeben zusammen ein 8×8-Raster:

| Pad | oben links | oben rechts | unten links | unten rechts |
|---:|---:|---:|---:|---:|
| 1 | 1 | 2 | 9 | 10 |
| 2 | 3 | 4 | 11 | 12 |
| 3 | 5 | 6 | 13 | 14 |
| 4 | 7 | 8 | 15 | 16 |
| 5 | 17 | 18 | 25 | 26 |

… und so weiter bis Pad 16 (Steps 55, 56, 63, 64). Die Anschlagstärke der Note wird als Velocity des Steps gespeichert. Ob und wie die MPC ihre Pads auf diese Weise ans Plugin schickt, muss noch auf dem Gerät getestet werden. Für die Pad-Beleuchtung bietet das SDK keine Schnittstelle.
