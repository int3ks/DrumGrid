# DrumGrid – Project Plan

**Projekt:** DrumGrid  
**Hersteller:** int3ks  
**Ziel:** 16-Lane Drum-Stepsequencer als MPC-Instrument-Plugin für die Akai MPC Live III  
**Stand:** 18.12.2026  
**Ausgangsbasis:** Quellversion 1.0.2 – 909 Sample Update

## 1. Projektziel

DrumGrid soll eine eigenständige Drum-Machine für die MPC werden: 16 Instrumente, bis zu 64 Steps, MPCe-Pad-Bedienung, visuelles Step-Feedback und ein charakteristischer, 909-inspirierter Grundsound. Eigene WAV-Samples sollen später zusätzlich geladen und pro Instrument bearbeitet werden können.

## 2. Aktueller Implementierungsstand

### Sequencer
- [x] 16 Drum-Lanes
- [x] Pattern-Länge 16 / 32 / 64 Steps
- [x] Host-Tempo- und PPQ-Synchronisation
- [x] Swing-Grundfunktion
- [x] Step-Zustand und Velocity-Daten pro Lane
- [x] Acht Steps pro Touchscreen-Editorseite, acht Seiten
- [x] Pattern-State-Speicherung im Plugin-State

### MPCe / Eingabe
- [x] Logische Zuordnung von 16 Pads × 4 Quadranten auf ein zusammenhängendes 8×8-Step-Grid im MIDI-Handling
- [ ] Verifizieren, welche MIDI-Events die MPC Live III für MPCe-Pads tatsächlich an ein Instrument-Plugin sendet
- [ ] Eingabe auf echter MPC testen und gegebenenfalls MIDI-Notenmapping anpassen
- [ ] Hardware-RGB-/Pad-LED-Feedback untersuchen und implementieren, falls das offizielle SDK eine geeignete Schnittstelle bietet

### Sound-Engine
- [x] 16 eigens erzeugte 909-inspirierte One-Shot-Sounds
- [x] 16 mono PCM WAV-Dateien, 16-bit / 44,1 kHz unter `plugins/DrumGrid/Content/`
- [x] Sample-Daten zusätzlich in `src/909_samples.h` eingebettet
- [x] Wiedergabe mit Sample-Rate-Anpassung und linearer Interpolation
- [x] MIDI-Velocity skaliert Sample-Lautstärke
- [ ] Audioqualität und Pegel aller 16 Sounds abhören und abstimmen
- [ ] Tune pro Instrument
- [ ] Decay / Sample-Start / Sample-Ende pro Instrument, wo sinnvoll
- [ ] Tone / Filter / Drive pro Instrument
- [ ] Optional globale Effekte: Saturation, Reverb, Delay

### Eigene Samples
- [x] WAV-Assets im Plugin-Content-Verzeichnis als Grundlage
- [ ] Prüfen, wie Nutzer-Samples in den Plugin-Content-Ordner gelangen
- [ ] User-facing Sample-Zuweisung pro Lane
- [ ] MPC-interne Sample-Verzeichnisse auffinden/öffnen, sofern SDK/Host das erlaubt
- [ ] Sample-Import und robuste Fehlerbehandlung (Format, Länge, Sample-Rate, Mono/Stereo)
- [ ] Verhindern von Datei-I/O im Audio-Callback; Laden/Decoding muss außerhalb des Audio-Threads stattfinden

### UI / Feedback
- [x] STEPS-, VELOCITY- und MIXER-Seiten
- [x] Acht Step-Schalter pro Seite
- [ ] Visuelle Darstellung des aktuellen Playheads
- [ ] Deutliche Zustandsfarben für aktive/inaktive Steps, soweit MPC-Skin-System dies unterstützt
- [ ] Bedienbarkeit auf MPC Live III prüfen
- [ ] Konzept für eine vollständige 8×8-Visualisierung prüfen; Skin-Format-Grenzen beachten

## 3. Bekannte technische Grenzen / offene Risiken

1. **MPCe-Events:** Die 8×8-Zuordnung ist im Quellcode vorgesehen, aber die tatsächliche Weiterleitung der MPCe-Quadranten als MIDI-Noten ist nicht auf Hardware bestätigt.
2. **RGB-LEDs:** Eine API zur direkten Steuerung der MPC-Pad-Beleuchtung ist bisher nicht nachgewiesen. Nicht als vorhandenes Feature darstellen.
3. **MPC-Sample-Browser:** Der öffentliche SDK-Stand bietet bisher keinen bestätigten Zugriff auf den vollständigen MPC-Sample-Browser oder beliebige interne Sample-Verzeichnisse.
4. **Plugin-MIDI-Ausgabe:** DrumGrid ist als Instrument gedacht und erzeugt Audio selbst. MIDI-Ausgabe des Plugins ist nicht der Weg, um MPC-Tracks oder die Hardware-Pads anzusteuern.
5. **Buildstatus:** Version 1.0.2 ist ein Quellcodepaket. SDK-Build, Host-Simulator, Validator und echter MPC-Test sind noch nicht erfolgreich dokumentiert.
6. **Klang:** Die aktuellen WAVs sind programmatisch erzeugte 909-inspirierte Sounds, keine authentischen TR-909-Aufnahmen.

## 4. Nächste Arbeitsschritte – empfohlene Reihenfolge

### Schritt 1 – Quellcode und Build verifizieren
- [ ] Aktuelle ZIP entpacken und mit dem offiziellen SDK bauen.
- [ ] Compilerfehler und SDK-API-Abweichungen beheben.
- [ ] Plugin-Skin/Manifest validieren.
- [ ] Host-Simulator starten und Audioausgabe prüfen.

**Abnahmekriterium:** ARM64-Build wird ohne Fehler erzeugt und das Plugin wird vom Host-Simulator geladen.

### Schritt 2 – 909-Sound-Engine testen
- [ ] Alle 16 WAV-Samples anhören.
- [ ] Kick, Snare, Clap und Hi-Hats klanglich abstimmen.
- [ ] Prüfen, ob mehrere Stimmen gleichzeitig sauber laufen.
- [ ] Velocity, Lane-Level und Master-Level prüfen.
- [ ] Clipping, Voice-Stealing und Sample-Ende prüfen.

**Abnahmekriterium:** Alle 16 Lanes spielen stabil und musikalisch brauchbar, auch bei gleichzeitig ausgelösten Steps.

### Schritt 3 – MPC Live III Hardwaretest
- [ ] Plugin installieren und laden.
- [ ] Host-Transport, Tempo und Swing testen.
- [ ] Pattern-Längen 16/32/64 testen.
- [ ] MIDI-Audition testen.
- [ ] MPCe-Pad-/Quadranten-Events prüfen.
- [ ] Touchscreen-Steps und Velocity testen.

**Abnahmekriterium:** Sequencer läuft synchron und die Bedienung funktioniert auf dem Gerät.

### Schritt 4 – Sound-Bearbeitung
- [ ] Parameter-Konzept pro Lane festlegen.
- [ ] Zunächst Tune und Decay implementieren.
- [ ] Danach Tone/Filter und Drive ergänzen.
- [ ] UI-Bedienbarkeit und Parameter-Speicherung testen.

**Abnahmekriterium:** Jede Lane kann hörbar und reproduzierbar angepasst werden.

### Schritt 5 – Sample-Auswahl
- [ ] Zuerst eine unterstützte Lösung über Plugin-Content testen.
- [ ] Danach SDK-/Host-Möglichkeiten für MPC-interne Samples prüfen.
- [ ] Falls kein MPC-Browserzugriff möglich ist: dokumentierten Importweg anbieten.
- [ ] Laden/Decoding außerhalb des Audio-Threads umsetzen.

**Abnahmekriterium:** Nutzer kann ein eigenes WAV pro Lane zuweisen, ohne Audio-Aussetzer.

### Schritt 6 – Step-Visualisierung und RGB
- [ ] Playhead-Feedback in der Skin-Oberfläche untersuchen.
- [ ] Aktive/inaktive Step-Zustände visuell unterscheiden.
- [ ] 8×8-Darstellung gegen die SDK-UI-Grenzen prüfen.
- [ ] LED-/RGB-API recherchieren und nur bei nachgewiesener Unterstützung implementieren.

**Abnahmekriterium:** Visuelles Feedback funktioniert verlässlich; Hardware-RGB nur dann als Feature ausweisen, wenn es auf dem Gerät getestet wurde.

## 5. Arbeitsregeln für weitere Versionen

- Immer vom letzten tatsächlich vorhandenen Quell-ZIP bzw. GitHub-Stand ausgehen.
- Vor Änderungen README, Project Plan und Implementierungsnotizen aktualisieren.
- Keine Hardwarefähigkeit behaupten, die nicht auf der MPC Live III getestet wurde.
- Keine Original-Roland-Samples voraussetzen; 909-inspirierte Eigenklänge verwenden oder rechtmäßig lizenzierte Samples integrieren.
- Audio-Callback frei von Dateizugriff, Speicherallokationen und blockierenden Operationen halten.
- Jede ZIP-Version mit Versionsnummer, Änderungsnotizen und Inhaltsprüfung ausliefern.
- Quellcode-ZIP und kompilierte MPC-Plugin-Binärdatei klar unterscheiden.

## 6. Dateien, die morgen wichtig sind

- `README.md` – Projektüberblick und aktueller Funktionsstand
- `PROJECT_PLAN.md` – Roadmap und nächste Schritte
- `plugins/DrumGrid/README.md` – Build- und Installationsanleitung
- `plugins/DrumGrid/SAMPLES_909.md` – Sample-Pack und Sound-Engine
- `plugins/DrumGrid/src/DrumGrid.cpp` – Sequencer und Audio-Engine
- `plugins/DrumGrid/src/909_samples.h` – eingebettete PCM-Samples
- `plugins/DrumGrid/Content/` – WAV-Dateien

**Empfohlener Start morgen:** Zuerst den Build von Version 1.0.2 mit dem offiziellen MPC SDK verifizieren. Danach die 16 Sounds abhören und die Wiedergabe auf der MPC Live III testen, bevor wir neue Features hinzufügen.
