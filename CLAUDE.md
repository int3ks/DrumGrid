# CLAUDE.md

Anweisungen für Claude in diesem Projekt.

## Git: immer auf `main`

- Direkt auf `main` arbeiten, committen und pushen (`git push origin main`).
- **Keine Pull Requests, keine Feature-Branches.** Gibt die Umgebung einen anderen Branch vor, die Arbeit trotzdem auf `main` pushen (`git push origin HEAD:main`).

## Jeder Push wird ein Release

Die Pipeline (`.github/workflows/build.yml`) legt das Release `v<version>` mit `drumgrid-<version>-mpc.zip` automatisch an, sobald auf `main` eine Version steht, für die es noch kein Release gibt. Deshalb bei **jedem** Push auf `main` die Version erhöhen:

1. `plugins/DrumGrid/plugin.json`: `"version"` (Fehlerbehebung: Patch +1, neue Funktion: Minor +1, große Umbauten: Major +1)
2. `plugins/DrumGrid/src/DrumGrid.cpp`: `info.version` = Major × 1000 + Minor × 100 + Patch
3. `CHANGELOG.md`: neuer Abschnitt `## <version>` oben, auf Deutsch, was sich für den Benutzer ändert

`scripts/build.py` prüft, dass die drei zusammenpassen. Vor dem Push `python scripts/build.py` laufen lassen: Build, Validator, Host-Simulator und `tests/pad_grid_test.cpp` müssen ohne Fehler und Warnungen durchlaufen. Nach dem Push nachsehen, ob der Actions-Lauf grün ist und das Release entstanden ist.

## Entwickeln ohne Release

Zum Ausprobieren nicht pushen, sondern lokal bauen und direkt installieren (Claude Code auf Toms Windows-PC, im selben Netz wie die MPC; aus der Cloud-Umgebung ist die MPC nicht erreichbar):

- `python scripts/dev.py mpc`: bauen und per SSH auf die MPC kopieren (Entwicklermodus und External Plugin Support an). Danach DrumGrid auf dem Track entfernen und neu laden. `--restart` startet die MPC-App neu (nötig bei Erstinstallation und Skin-Änderungen); vorher fragen, ob das Projekt gespeichert ist.
- `python scripts/dev.py desktop`: mit Windows-DLL bauen und in MPC 3 Desktop (ab 3.10.2) installieren.
- Dabei Version nicht erhöhen und nichts pushen. Erst wenn Tom es sagt: Version erhöhen, `python scripts/build.py`, pushen (wird das Release).

## Sonst

- Sprache: Doku, Changelog und Antworten auf Deutsch; Code und Kommentare auf Englisch.
- Bedienungsanleitung `plugins/DrumGrid/README.md`, Technik `docs/TECHNIK.md` und `PROJECT_PLAN.md` bei Änderungen mitpflegen.
- `ui.json` und `assets/` werden von `plugins/DrumGrid/art.py` erzeugt: dort ändern, dann `python3 plugins/DrumGrid/art.py`.
- Weitere Regeln (Echtzeit, Parameter-IDs, keine Roland-Samples): `PROJECT_PLAN.md`, Abschnitt „Regeln“.
