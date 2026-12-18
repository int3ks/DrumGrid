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
| **STEPS** | Lane (welcher Sound), Page (1–8, je 8 Steps), Length (16/32/64 Steps), Swing, Step 1–8 an/aus, Master. Oben rechts der Knopf **MPE** zu den MPE-Einstellungen |
| **GRID** | Alle 64 Steps der gewählten Lane als 8×8-Raster mit Lauflicht, dazu die Pad-Einstellungen (siehe „Pads als 8×8-Raster“) |
| **VELOCITY** | Anschlagstärke der 8 sichtbaren Steps der gewählten Lane |
| **MIXER** | Lautstärke jeder Lane |
| **TUNE** | Tonhöhe jeder Lane, ±12 Halbtöne |
| **DECAY** | Ausklingzeit jeder Lane (100 % = ganzer Sound) |
| **DRIVE** | Sättigung jeder Lane, 0 % = aus |
| **FX** | Bus Drive (Sättigung der Summe), Bus Tone (Tiefpass der Summe, 20000 Hz = offen), Master |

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

Die Noten gelten im Pads-Modus „Play“ (Standard) und, ohne MPE, auf den MIDI-Kanälen 1–15. „Pad Note“ auf der GRID-Seite verschiebt die Belegung, falls die Pads andere Noten senden. Noten außerhalb von 36–51 wiederholen die Belegung alle 16 Halbtöne (52 = Kick usw.). Die Closed Hat würgt eine klingende Open Hat ab, wie bei einer echten Drum Machine.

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

## Drive

Drive sättigt den Sound wie ein übersteuerter Mischpultkanal: Die Spitzen bleiben ungefähr gleich laut, der Rest wird dichter und bekommt mehr Obertöne. Kick und Snare werden davon spürbar fetter. **DRIVE** wirkt pro Lane, **Bus Drive** auf der Seite **FX** auf die ganze Summe. **Bus Tone** nimmt die Höhen der Summe weg (20000 Hz = aus).

## Pads als 8×8-Raster (experimentell)

Im Pads-Modus **„Steps“** (GRID-Seite) spielen die 16 Pads keine Sounds mehr, sondern schalten Steps der gewählten Lane. Beim Einschalten eines Steps hörst du den Sound kurz, die Anschlagstärke wird als Velocity gespeichert.

**Mit MPE (64 Steps):** Jedes Pad steht für 2×2 Zellen des Rasters. Welche davon geschaltet wird, hängt davon ab, wo du das Pad triffst: oben links, oben rechts, unten links oder unten rechts. Das Raster liest sich wie Text von oben links (Step 1) nach unten rechts (Step 64). Die oberste Pad-Reihe schaltet die Steps 1–16, die unterste die Steps 49–64.

So schaltest du es ein (auf der MPC noch nicht getestet):
1. Auf der Spur die MPE-Ausgabe einschalten (in den Spur-/Programm-Einstellungen der MPC).
2. In DrumGrid auf STEPS oben rechts **MPE** antippen und **MPE On** einschalten.
3. Auf GRID **Pads = Steps** wählen, dann die Lane wählen und auf die Pads tippen.

**Ohne MPE (16 Steps):** Pad 1–16 schaltet Step 1–16. Welche 16 Steps das sind, hängt von der gewählten Page ab: Page 1–2 sind die Steps 1–16, Page 3–4 die Steps 17–32 und so weiter.

**Einstellen, falls es nicht passt:** Die beiden Anzeigen **Pad In** und **Pad XY** zeigen, was beim letzten Anschlag angekommen ist:
- *Pad In*: Note, MIDI-Kanal, erkanntes Pad und Viertel, z.B. `N48 C3 P13 TL`.
- *Pad XY*: die Position, `B` = Pitch Bend (−1 links … +1 rechts), `S` = Slide/CC 74 (0 unten … 1 oben).

Damit lassen sich diese Einstellungen auf der GRID-Seite anpassen:

| Einstellung | Wofür |
|---|---|
| Pad Note | Note, die Pad 1 sendet (Standard 36) |
| Pad Order | `1 Bottom`: Pad 1 ist unten links (MPC-Standard). `1 Top`: Pad 1 ist oben links |
| Pad Axes | Welcher Wert die Links/Rechts-Position ist: `X=Bend` (Standard) oder `X=Slide` |
| Pad Flip | Links/rechts (`X`), oben/unten (`Y`) oder beides umdrehen |

Wichtig für den ersten Test: Falls die MPC die Position relativ zum ersten Aufsetzen schickt (Bend beginnt dann immer bei 0), funktioniert die Viertel-Erkennung so nicht. Das zeigt *Pad XY* sofort, schreib mir dann die Werte.

Das Lauflicht (Balken links und unter dem Raster) setzt DrumGrid, ohne die MPC zu benachrichtigen. Ob es sich auf dem Gerät bewegt, ist ebenfalls ein Testpunkt.

**Controller ohne MPE (z.B. Launchpad):** Bei ausgeschaltetem MPE schalten Noten 36–99 auf MIDI-Kanal 16 direkt die 64 Steps: je vier aufeinanderfolgende Noten gehören zu einem Pad (oben links, oben rechts, unten links, unten rechts), die Pads zählen von oben links zeilenweise.

Für die Pad-Beleuchtung bietet das SDK keine Schnittstelle.
