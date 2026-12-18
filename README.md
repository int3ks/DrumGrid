# DrumGrid

Drum-Instrument mit eigenem Step-Sequencer für die **Akai MPC Live III** (und andere Standalone-MPCs), gebaut mit dem offiziellen [inMusic MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk).

- 16 Lanes mit eingebautem, 909-inspiriertem Kit oder eigenen WAV-Samples
- Step-Sequencer mit 16/32/64 Steps, Velocity pro Step und Swing, synchron zum Tempo der MPC
- Level, Tune, Decay und Drive pro Lane, Bus Drive und Bus Tone auf der Summe
- Experimentell: 16 Pads × 4 Viertel = 64 Steps (MPE), mit 8×8-Rasteransicht auf dem Touchscreen

**Bedienung und Installation:** [plugins/DrumGrid/README.md](plugins/DrumGrid/README.md). Diese Anleitung liegt auch jedem Release-Zip bei.

## Stand

Version 1.2.0 baut ohne Warnungen und besteht den Validator, alle Prüfungen des SDK-Host-Simulators und den eigenen Pad-Test. **Auf echter MPC-Hardware ist DrumGrid noch nicht getestet.** Was als Nächstes ansteht, steht in [PROJECT_PLAN.md](PROJECT_PLAN.md), was sich geändert hat, in [CHANGELOG.md](CHANGELOG.md).

## Test-Build auf die SD-Karte

**Fertig gebaut von GitHub:** Jeder Push baut das Plugin automatisch (Reiter *Actions* → Lauf auswählen → unter *Artifacts* `DrumGrid-…` herunterladen). Das entpackte Artifact enthält den Ordner `int3ks - VST - DrumGrid` und eine `INSTALL.txt`. Zusätzlich gibt es `DrumGrid-sounds-…` mit einer WAV-Datei aller 16 Sounds zum Reinhören.

**Release:** Ein Tag `v<version>` (passend zu `plugin.json`) erzeugt ein GitHub-Release mit dem MPC-Zip. Am einfachsten auf GitHub: *Releases → Draft a new release*, bei *Choose a tag* `v1.2.0` eintippen, *Create new tag* wählen, Ziel `main`, *Publish release*. Die Pipeline baut dann und hängt `drumgrid-1.2.0-mpc.zip` an das Release an (dauert ein paar Minuten). Alternativ von der Kommandozeile:

```bash
git tag v1.2.0
```

```bash
git push origin v1.2.0
```

## Selbst bauen

Voraussetzungen: Git, Bash, Python 3.9+, ein C++-Compiler (`c++`) für den Pad-Test. Den Compiler (Zig) lädt das SDK beim ersten Build selbst herunter.

```bash
scripts/build.sh
```

Das Skript prüft die Versionsnummern, klont das SDK (Tag `v1.2`) nach `.sdk/`, baut für ARM32, ARM64 und den eigenen Rechner, lässt den Validator, den Host-Simulator und den Pad-Test laufen und legt alles in `dist/` ab:

| Datei | Inhalt |
|---|---|
| `dist/drumgrid-<version>-mpc.zip` | das Plugin zum Weitergeben |
| `dist/package/` | dasselbe entpackt, direkt kopierbar |
| `dist/sounds.wav` | alle 16 Sounds nacheinander |

## Projektstruktur

```text
plugins/DrumGrid/     das Plugin (wird ins SDK kopiert und gebaut)
  src/                C++-Quellcode
  Content/            wird in den Plugin-Ordner auf der MPC kopiert
  ui.json             Touchscreen-Seiten (erzeugt von art.py)
  art.py, assets/     Grafiken der GRID-Seite
  plugin.json         Metadaten (Name, Version, ID)
  README.md           Bedienungsanleitung
scripts/build.sh      Build, Test, Paket
tests/                Pad-/Raster-Test
docs/TECHNIK.md       technische Notizen (Threads, Sequencer, Speicherformat)
.github/workflows/    GitHub-Actions-Pipeline
```

## Lizenz

MIT, siehe [LICENSE](LICENSE). Die eingebauten Sounds sind eigene Synthese, keine Samples einer Roland TR-909.
