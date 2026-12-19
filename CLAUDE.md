# CLAUDE.md

Anweisungen für Claude in diesem Projekt.

## Git: immer auf `main`

- Direkt auf `main` arbeiten, committen und pushen (`git push origin main`).
- **Keine Pull Requests, keine Feature-Branches.** Gibt die Umgebung einen anderen Branch vor, die Arbeit trotzdem auf `main` pushen (`git push origin HEAD:main`).

## Jede Änderung wird ein Release

Die Pipeline (`.github/workflows/build.yml`) legt das Release `v<version>` mit `drumgrid-<version>-mpc.zip` automatisch an, sobald auf `main` eine Version steht, für die es noch kein Release gibt. Deshalb bei **jedem** Push auf `main` die Version erhöhen:

1. `plugins/DrumGrid/plugin.json`: `"version"` (Fehlerbehebung: Patch +1, neue Funktion: Minor +1, große Umbauten: Major +1)
2. `plugins/DrumGrid/src/DrumGrid.cpp`: `info.version` = Major × 1000 + Minor × 100 + Patch
3. `CHANGELOG.md`: neuer Abschnitt `## <version>` oben, auf Deutsch, was sich für den Benutzer ändert

`scripts/build.sh` prüft, dass die drei zusammenpassen. Vor dem Push `bash scripts/build.sh` laufen lassen: Build, Validator, Host-Simulator und `tests/pad_grid_test.cpp` müssen ohne Fehler und Warnungen durchlaufen. Nach dem Push nachsehen, ob der Actions-Lauf grün ist und das Release entstanden ist.

## Sonst

- Sprache: Doku, Changelog und Antworten auf Deutsch; Code und Kommentare auf Englisch.
- Bedienungsanleitung `plugins/DrumGrid/README.md`, Technik `docs/TECHNIK.md` und `PROJECT_PLAN.md` bei Änderungen mitpflegen.
- `ui.json` und `assets/` werden von `plugins/DrumGrid/art.py` erzeugt: dort ändern, dann `python3 plugins/DrumGrid/art.py`.
- Weitere Regeln (Echtzeit, Parameter-IDs, keine Roland-Samples): `PROJECT_PLAN.md`, Abschnitt „Regeln“.
