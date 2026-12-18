# Build-Anleitung

## Voraussetzungen
- Python 3.9+
- Git
- Das offizielle inMusic MPC Plugin Builder SDK: https://github.com/inmusic-software/mpc-plugin-builder-sdk

Ein separater Compiler ist nicht nötig: `build.py` lädt beim ersten Build den Zig-Cross-Compiler (~50 MB) selbst herunter.

## Bauen

```bash
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
```

Den Ordner `plugins/DrumGrid` aus diesem Repository in den Ordner `plugins/` des SDK kopieren, dann im SDK-Hauptverzeichnis:

```bash
python tools/build.py plugins/DrumGrid
```

Das erzeugt einen nativen Test-Build für den Host-Simulator, die ARM32-/ARM64-Bibliotheken für die MPC, die Plugin-Skins und validiert das Ergebnis. Fertiger Plugin-Ordner:

```text
plugins/DrumGrid/build/int3ks - VST - DrumGrid/
```

Optional ein ZIP zum Weitergeben erzeugen:

```bash
python tools/package.py plugins/DrumGrid
```

## Im Host-Simulator testen

```bash
.sdk-tools/host_sim plugins/DrumGrid/build/native/drumgrid.so test --seconds 3 --wav test.wav
```

## Installation
Siehe `README.md`, Abschnitt „Installation auf der Akai MPC Live III“.

## Stand (18.12.2026)
Version 1.0.2 baut mit SDK 1.2 ohne Fehler und Warnungen (ARM32, ARM64, nativ); der SDK-Validator meldet 0 Fehler, `host_sim test` besteht alle Prüfungen. Ein Test auf echter MPC-Hardware steht noch aus.
