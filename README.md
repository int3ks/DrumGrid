# DrumGrid — MPC Step-Sequencer Instrument

**Manufacturer:** int3ks  
**Target:** Akai MPC Live III (ARM64; SDK also emits ARM32)  
**Version:** 1.0.2  
**Type:** VST2 instrument plugin for the official inMusic MPC Plugin Builder SDK

DrumGrid is a 16-lane, tempo-synchronised step-sequencer instrument. It makes its own audio and therefore works within the MPC plugin model: plugins cannot send generated MIDI back to MPC tracks.

## Included functionality

- 16 synthesized drum/percussion lanes: Kick, Snare, Clap, Closed Hat, Open Hat, Low Tom, High Tom, Perc, Rim, Shaker, Cowbell, Crash, Ride, Conga, Bongo and Clave.
- 16 / 32 / 64 sixteenth-note steps.
- Host transport tempo and position sync (MPC PPQ clock).
- Swing control.
- Per-step on/off and per-step velocity.
- Per-lane level controls and master level.
- Pattern data stored in the plugin's extra state.
- MIDI note audition: notes 36–51 on channels 1–16 trigger lanes 1–16.
- MIDI step editing: channel 16, notes 36–99 represent 16 pads × 4 quadrants. Quadrants are ordered top-left, top-right, bottom-left, bottom-right and mapped to the contiguous 8×8 step grid. The incoming note velocity is stored when a step is turned on.

## MPC touchscreen pages

- **STEPS:** select lane, page (1–8), pattern length and swing; toggle eight steps at a time; master level.
- **VELOCITY:** edit the velocity of the eight visible steps.
- **MIXER:** levels for all 16 lanes.

## MPCe 16-pad / 64-step mapping

The logical grid is an 8×8 matrix. Each physical pad contributes four cells:

| MPCe pad | Top-left | Top-right | Bottom-left | Bottom-right |
|---:|---:|---:|---:|---:|
| 1 | 1 | 2 | 9 | 10 |
| 2 | 3 | 4 | 11 | 12 |
| 3 | 5 | 6 | 13 | 14 |
| 4 | 7 | 8 | 15 | 16 |
| 5 | 17 | 18 | 25 | 26 |

The same pattern continues for pads 6–16. MIDI channel 16 notes 36–99 encode pad-major order: four consecutive notes per pad, with quadrants TL, TR, BL, BR. The plugin translates that encoding into the 8×8 step index.

The MPC touchscreen skin still shows eight steps per page (eight pages total); the SDK skin format used here exposes a 4×4 control surface, so a simultaneous 8×8 touchscreen matrix is not implemented. Whether the MPCe pads send the required MIDI note events to an instrument plugin must be tested on the MPC Live III. **Physical pad RGB/LED feedback is not implemented or verified**; this code does not claim to control the MPC's pad lights.

## Build

This is a plugin project folder, not a compiled binary. Get the official SDK:

```bash
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
```

Copy the `plugins/DrumGrid` folder from this archive into the SDK checkout's `plugins/` directory, then run:

```bash
python tools/build.py plugins/DrumGrid
```

The build script generates the native host-simulator build and ARM32/ARM64 MPC libraries, plugin skins and a validated output folder. First build may download the Zig cross-compiler. Python 3.9+ is required.

## Installation auf der Akai MPC Live III

DrumGrid muss speziell für das MPC-Betriebssystem gebaut werden. Ein normales Windows- oder macOS-VST2-Plugin kann nicht einfach auf der standalone MPC installiert werden.

### 1. Plugin mit dem offiziellen MPC SDK bauen

1. Lade das offizielle SDK herunter und richte es gemäß dessen Anleitung ein:
   https://github.com/inmusic-software/mpc-plugin-builder-sdk
2. Kopiere den Ordner `plugins/DrumGrid/` aus diesem Projekt in den Ordner `plugins/` deiner SDK-Installation.
3. Öffne ein Terminal im Hauptverzeichnis des SDK und starte:

   ```bash
   python tools/build.py plugins/DrumGrid
   ```

4. Warte, bis der Build erfolgreich abgeschlossen ist. Der erste Build kann zusätzliche Build-Werkzeuge herunterladen.

### 2. Den fertigen Plugin-Ordner kopieren

Nach einem erfolgreichen Build liegt der fertige Plugin-Ordner hier:

```text
plugins/DrumGrid/build/int3ks - VST - DrumGrid/
```

Kopiere den **gesamten Ordner** `int3ks - VST - DrumGrid` auf einen USB-Stick oder eine SD-Karte. Lege ihn dort in einen Ordner mit dem Namen `VST2 Plugins` im Hauptverzeichnis des Datenträgers.

Die Verzeichnisstruktur muss anschließend ungefähr so aussehen:

```text
USB-STICK/
└── VST2 Plugins/
    └── int3ks - VST - DrumGrid/
        ├── plugin.json
        ├── version.xml
        ├── VST/
        │   └── drumgrid-arm64.so
        ├── Plugin Skins/
        └── Content/
```

Wichtig: Kopiere nicht nur die `.so`-Datei. Der komplette Plugin-Ordner einschließlich Metadaten, Skin und Content muss erhalten bleiben.

### 3. Externe Plugins auf der MPC aktivieren

1. Verbinde den USB-Stick bzw. die SD-Karte mit der MPC Live III.
2. Stelle sicher, dass auf der MPC eine kompatible MPC-OS-Version installiert ist (laut aktueller SDK-/inMusic-Anleitung MPC OS 3.10.1 oder neuer).
3. Öffne **Preferences → Enhancements (Beta)**.
4. Aktiviere **Enable Enhancements** und anschließend **External Plugin Support**. Beachte den dort angezeigten Beta-Hinweis.
5. Erstelle eine Instrumentenspur und öffne die Plugin-Auswahl.
6. Wähle **External Plugins → DrumGrid**.

### 4. Eine neue Version installieren

Wenn du später eine aktualisierte Version baust:

1. Erstelle zuerst ein Backup deiner MPC-Projekte.
2. Ersetze auf dem USB-Stick bzw. der SD-Karte den bisherigen Ordner `int3ks - VST - DrumGrid` durch den neu gebauten Ordner.
3. Starte die MPC bei Bedarf neu. Falls die Plugin-Auswahl die neue Version nicht erkennt, entferne DrumGrid aus der Spur und lade es erneut.

### Hinweise und Einschränkungen

- Diese Anleitung beschreibt die Installation eines **erfolgreich kompilierten** MPC-Plugins. Das hier bereitgestellte ZIP enthält den Quellcode, nicht die fertige `.so`-Datei.
- Ein erfolgreicher Build allein bestätigt noch nicht, dass alle Funktionen auf der MPC Live III korrekt laufen. DrumGrid muss anschließend auf dem Gerät getestet werden.
- Drittanbieter-Plugins können laut Hersteller zu Audio-Problemen oder Abstürzen führen. Speichere dein MPC-Projekt vor dem Test.
- Ein gewöhnliches Desktop-VST2-Plugin ist nicht automatisch mit der standalone MPC kompatibel; erforderlich ist der spezielle Build für MPC.

## Validation status

The source and project metadata are assembled against the current public SDK framework and example conventions. This environment could not clone the SDK or run its cross-compiler, so **the C++ build, SDK UI validator, host simulator and real MPC hardware have not yet been run**. Treat this as a complete first implementation source package, not as a verified installable plugin binary.

## License

MIT. Original DrumGrid source by int3ks. It uses only the official SDK framework and standard C++ library; no third-party DSP source is bundled.


## Version 1.0.2 – 909-inspired samples

DrumGrid now plays 16 original 909-inspired PCM one-shots. See `plugins/DrumGrid/SAMPLES_909.md` for the sample list and current limitations. The WAV assets are in `plugins/DrumGrid/Content/`; playback data is embedded in `src/909_samples.h`.
