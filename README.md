# DrumGrid

Drum-Machine für die **Akai MPC Live III** (und andere Standalone-MPCs), gebaut mit dem offiziellen [inMusic MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk).

- 16 Lanes mit eingebautem, 909-inspiriertem Kit oder WAV-Samples aus dem Content-Ordner des Plugins, jede Lane in ihrer eigenen Farbe
- 14 Pattern mit je eigener Länge (1–64 Steps), Velocity pro Step und Swing, im Tempo der MPC
- **EDIT:** 8×8-Raster auf dem Touchscreen (antippbar, Velocity farbig) und auf den weißen Tasten eines Keyboards ab C1; je nach Länge 1, 2, 4 oder 8 Lanes, **Top Lane** wählt die erste; **Clear Lane** löscht sie
- Reverb und Delay als Send pro Lane, Seite HILFE mit Kurzanleitung
- **Trigger-Noten** (14 weiße Tasten C-1 bis B0, passend zu den MPC-Pads in C-Dur) feuern Pattern 1–14 ab (Fire, Gate, Loop und Aftertouch je Pattern), wie Drumloops auf einem Sampler-Pad, in jedem Mode, auch aus Clip und Arranger; Seite PATTERN mit 14 Pattern-Pads
- Seite SOUND: Level, Pan, Mute, Tune, Decay, Start, Vel Sens, Filter, Reso und Drive der gewählten Lane; Bus Drive und Bus Tone auf der Summe

**Bedienung und Installation:** [plugins/DrumGrid/README.md](plugins/DrumGrid/README.md). Diese Anleitung liegt auch jedem Release-Zip bei.

## Stand

Version 2.8.0 baut ohne Warnungen und besteht den Validator, alle Prüfungen des SDK-Host-Simulators und den eigenen Pattern- und Raster-Test. **Auf echter MPC-Hardware ist DrumGrid noch nicht getestet.** Was als Nächstes ansteht, steht in [PROJECT_PLAN.md](PROJECT_PLAN.md), was sich geändert hat, in [CHANGELOG.md](CHANGELOG.md).

## Test-Build auf die SD-Karte

**Fertig gebaut von GitHub:** Jeder Push baut das Plugin automatisch (Reiter *Actions* → Lauf auswählen → unter *Artifacts* `DrumGrid-…` herunterladen). Das entpackte Artifact enthält den Ordner `int3ks - VST - DrumGrid` und eine `INSTALL.txt`. Zusätzlich gibt es `DrumGrid-sounds-…` mit einer WAV-Datei aller 16 Sounds zum Reinhören.

**Release:** Automatisch. Sobald auf `main` eine Versionsnummer in `plugins/DrumGrid/plugin.json` steht, für die es noch kein Release gibt, legt die Pipeline das Release `v<version>` mit `drumgrid-<version>-mpc.zip` an. Für ein neues Release also nur die Version erhöhen (`plugin.json`, `info.version` in `DrumGrid.cpp`, Abschnitt in `CHANGELOG.md`; `scripts/build.sh` prüft, dass alles zusammenpasst) und auf `main` pushen. Weitere Pushes mit derselben Version ändern das Release nicht, ihre Builds gibt es unter *Actions*.

## Selbst bauen

Voraussetzungen: Git und Python 3.9+, unter Windows, macOS oder Linux. Einen C++-Compiler braucht es nicht: Den Compiler (Zig) lädt das SDK beim ersten Build selbst herunter, er baut auch den Pattern- und Raster-Test (mit `CXX` lässt sich ein anderer wählen). Visual Studio wird nicht benutzt.

```bash
python scripts/build.py              # Plugin für die MPC, Tests, Zip
python scripts/build.py --desktop    # dazu die Windows-DLL für MPC 3 Desktop
```

Das Skript prüft die Versionsnummern, klont das SDK (Tag `v1.2`) nach `.sdk/`, baut für ARM32, ARM64 und den eigenen Rechner, macht das Raster antippbar (`scripts/patch_skin.py`), lässt Validator, Host-Simulator und den Pattern-Test laufen und legt alles in `dist/` ab:

| Datei | Inhalt |
|---|---|
| `dist/drumgrid-<version>-mpc.zip` | das Plugin zum Weitergeben |
| `dist/package/` | dasselbe entpackt, direkt kopierbar |
| `dist/sounds.wav` | alle 16 Sounds nacheinander |

## Direkt auf die MPC oder an den PC (Entwicklung)

Ohne Release, Zip und SD-Karte, mit den Werkzeugen des SDK (`mpc_remote.py` per SSH, `mpc_local.py`):

```bash
python scripts/dev.py mpc            # bauen, per SSH auf die MPC kopieren
python scripts/dev.py mpc --restart  # dazu die MPC-App neu starten (Erstinstallation, Skin-Änderungen)
python scripts/dev.py desktop        # mit Windows-DLL bauen und in MPC 3 Desktop installieren
python scripts/dev.py find           # MPCs im Netz anzeigen
```

**MPC:** Entwicklermodus an (Preferences → Info: Versionswert 3× antippen, Seriennummer 2×, Firmware-Version 1×; das startet den SSH-Server, Benutzer `root`), External Plugin Support an, MPC und PC im selben Netz. Ohne `--restart` danach DrumGrid auf dem Track entfernen und neu laden. `--restart` startet nur die MPC-App neu, Ungespeichertes geht verloren. Adresse und Passwort bei Bedarf über `MPC_ADDRESS` und `MPC_SSH_PASSWORD`.

**PC:** MPC 3 Desktop ab 3.10.2. Läuft es schon: Tools → *Rescan External Plugins*, dann DrumGrid neu laden. Seit MPC 3.11 zeigt der Desktop die Touchscreen-Oberfläche der MPC in einem eigenen Fenster. `python scripts/build.py --desktop` baut die DLL ohne Installation (`DESKTOP_PLATFORMS` für andere Plattformen). Das Release-Zip enthält sie nicht, weil sie nicht signiert ist.

Unter Windows braucht `scripts/dev.py` zusätzlich den OpenSSH-Client (Einstellungen → Apps → Optionale Features).

## Projektstruktur

```text
plugins/DrumGrid/     das Plugin (wird ins SDK kopiert und gebaut)
  src/                C++-Quellcode
  Content/            wird in den Plugin-Ordner auf der MPC kopiert
  ui.json             Touchscreen-Seiten (erzeugt von art.py)
  art.py, assets/     Grafiken der GRID-Seite (erzeugt auch ui.json)
  plugin.json         Metadaten (Name, Version, ID)
  README.md           Bedienungsanleitung
scripts/build.py      Build, Test, Paket
scripts/dev.py        bauen und direkt auf MPC oder MPC 3 Desktop installieren
scripts/patch_skin.py Buttons über die Rasterzellen (nach dem Build)
tests/                Pattern-/Raster-Test
docs/TECHNIK.md       technische Notizen (Threads, Sequencer, Speicherformat)
.github/workflows/    GitHub-Actions-Pipeline
```

## Lizenz

MIT, siehe [LICENSE](LICENSE). Die eingebauten Sounds sind eigene Synthese, keine Samples einer Roland TR-909.
