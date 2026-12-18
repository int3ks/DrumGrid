# Build-Anleitung

## Voraussetzungen
- inMusic MPC Plugin Builder SDK
- Python gemäß SDK-Anforderungen
- C++ Build-Toolchain gemäß SDK-Dokumentation
- MPC Live III mit passender Firmware und aktiviertem External Plugin Support

SDK:
https://github.com/inmusic-software/mpc-plugin-builder-sdk

## SDK beziehen
```bash
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
```

## Beispiel bauen
Das SDK enthält unter anderem das Beispiel `DrumSynth`. Die genaue Build-Anweisung und benötigten Abhängigkeiten bitte anhand der zum SDK gehörenden Dokumentation prüfen.

Beispielaufruf aus der SDK-Dokumentation:
```bash
python tools/build.py examples/DrumSynth
```

## Installation
Das erzeugte MPC-Plugin-Paket entsprechend der SDK-Anleitung auf den von der MPC unterstützten Speicher übertragen und in der MPC laden.

## Hinweis
Dieses ZIP enthält noch keinen vollständigen DrumGrid-Quellcode und kein installierbares Plugin-Paket. Es ist die Dokumentations- und Planungsbasis für die Implementierung.
