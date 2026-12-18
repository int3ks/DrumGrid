# DrumGrid

**Hersteller:** int3ks  
**Aktuelle Quellversion:** 1.0.2 (909 Sample Update)  
**Zielgerät:** Akai MPC Live III  
**Plugin-Typ:** Instrument für das offizielle inMusic MPC Plugin Builder SDK  
**Repository:** https://github.com/int3ks/DrumGrid

DrumGrid ist ein 16-spuriger, tempo-synchronisierter Drum-Stepsequencer mit bis zu 64 Steps. Die aktuelle Version enthält 16 eigens erzeugte, 909-inspirierte One-Shot-Samples. Es handelt sich ausdrücklich nicht um Originalaufnahmen oder extrahierte Samples einer Roland TR-909.

## Aktueller Stand in Version 1.0.2

- 16 Drum-Lanes: Kick, Snare, Clap, Closed Hat, Open Hat, Low Tom, High Tom, Perc, Rimshot, Shaker, Cowbell, Crash, Ride, Conga, Bongo und Clave.
- 16 / 32 / 64 Steps (Sechzehntel).
- Synchronisation mit dem MPC-Host-Transport (PPQ und Tempo).
- Swing-Steuerung.
- Step On/Off und Velocity für die editierbaren Steps.
- Lautstärke pro Lane und Master-Lautstärke.
- Pattern-State für 16 Lanes × 64 Steps.
- MIDI-Audition: Kanäle 1–16, Noten 36–51 triggern die Lanes 1–16.
- MIDI-Step-Eingabe: Kanal 16, Noten 36–99 sind als 16 Pads × 4 Quadranten definiert.
- 16 WAV-Dateien, mono PCM, 16-bit, 44,1 kHz.
- Sample-Daten sind zusätzlich in `plugins/DrumGrid/src/909_samples.h` eingebettet. Die Audio-Callback-Wiedergabe öffnet daher keine Dateien.

## 909-Sample-Pack

Die WAV-Dateien liegen unter `plugins/DrumGrid/Content/`:

- `909_kick.wav`
- `909_snare.wav`
- `909_clap.wav`
- `909_closedhat.wav`
- `909_openhat.wav`
- `909_lowtom.wav`
- `909_hightom.wav`
- `909_perc.wav`
- `909_rimshot.wav`
- `909_shaker.wav`
- `909_cowbell.wav`
- `909_crash.wav`
- `909_ride.wav`
- `909_conga.wav`
- `909_bongo.wav`
- `909_clave.wav`

Details: `plugins/DrumGrid/SAMPLES_909.md`.

## MPCe-Quadranten-Zuordnung

Das logische Layout ist ein zusammenhängendes 8×8-Grid. Jeder MPCe-Pad repräsentiert vier Zellen:

| Pad | Oben links | Oben rechts | Unten links | Unten rechts |
|---:|---:|---:|---:|---:|
| 1 | 1 | 2 | 9 | 10 |
| 2 | 3 | 4 | 11 | 12 |
| 3 | 5 | 6 | 13 | 14 |
| 4 | 7 | 8 | 15 | 16 |
| 5 | 17 | 18 | 25 | 26 |

Die Zuordnung setzt sich für Pads 6–16 fort. Im Code wird sie über die MIDI-Noten 36–99 auf MIDI-Kanal 16 abgebildet. **Wichtig:** Das ist die vereinbarte logische Zuordnung. Ob die MPC Live III diese Pad-/Quadranten-Events tatsächlich an das Plugin weiterleitet, muss am Gerät getestet werden.

## Touchscreen-Editor

Die MPC-Oberfläche bietet weiterhin acht Steps pro Seite und acht Seiten. Ein gleichzeitiges 8×8-Touchscreen-Grid ist in der aktuellen Skin nicht umgesetzt. Die aktuelle Oberfläche umfasst die Seiten STEPS, VELOCITY und MIXER.

## Noch nicht implementiert / nicht verifiziert

- Tune, Decay, Tone, Drive und weitere Klangparameter pro Instrument.
- Auswahl beliebiger WAV-Dateien aus den MPC-internen Sample-Verzeichnissen.
- Ein eigener Sample-Browser im Plugin.
- Hardware-RGB-/LED-Steuerung der MPCe-Pads.
- Verifizierte MPCe-MIDI-Weiterleitung zum Plugin.
- Erfolgreicher SDK-Build, Host-Simulator-Test und Test auf einer MPC Live III.

## Bauen

1. Offizielles SDK klonen: `https://github.com/inmusic-software/mpc-plugin-builder-sdk`
2. Den Ordner `plugins/DrumGrid/` aus diesem Projekt in den SDK-Ordner `plugins/` kopieren.
3. Im SDK-Repository ausführen:

```bash
python tools/build.py plugins/DrumGrid
```

Voraussetzung ist Python 3.9 oder neuer. Der erste Build kann zusätzliche Toolchains herunterladen. Installationsdetails und Einschränkungen stehen in `plugins/DrumGrid/README.md`.

**Status:** Dieses Repository enthält Quellcode und Sample-Assets, keine fertig kompilierte MPC-Plugin-Binärdatei. Der Build und der Hardwaretest sind noch offen.
