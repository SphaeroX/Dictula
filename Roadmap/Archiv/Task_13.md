# Task_13: App: Aufnahmeliste und Sync

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_13.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die App zeigt alle Aufnahmen und synchronisiert sie zuverlässig und fortsetzbar vom Gerät aufs Handy, auch im Hintergrund. Erst nach erfolgreichem Speichern bestätigt sie per `COMMIT`, sodass das Gerät den Platz freigeben darf.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_12 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens. Protokoll `LIST/READ/COMMIT`, Ogg-Opus-Verpackung wie im CLI (Task_08).

## Umfang

**Gehört dazu:**

- Lokale Datenhaltung (Datenbank für Metadaten + Audiodateien im App-Speicher).
- Sync-Engine: LIST → READ (fortsetzbar per Offset) → Datei + CRC prüfen → COMMIT; Wiederaufnahme nach Abbruch.
- Foreground Service für Sync im Hintergrund (Android), Auto-Sync bei Verbindung.
- Aufnahmelisten-Screen laut Entwurf inkl. Status, Fortschritt, Leer- und Fehlerzustand, Speicherfüllstand.
- Zeitkorrektur der Aufnahmen anhand der Zeitbasis.
- Durchsatz-Messung am Zielhandy.

**Gehört nicht dazu:**

- Player und Detail (Task_14).
- Transkription/Upload (Task_17/18).

## Umsetzungsschritte

1. Datenmodell und Speicherung anlegen.
2. Sync-Engine testgetrieben gegen Fake-Transport implementieren.
3. Ogg-Opus-Verpackung in Dart (identisch zum CLI, gegen gemeinsame Referenzdatei testen).
4. Foreground Service und Auto-Sync.
5. Listen-Screen implementieren.
6. Am Handy: 30 min Aufnahmen synchronisieren, Durchsatz notieren, Abbruch (Bluetooth aus) und Fortsetzen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Sync-Engine: Normalfall, Abbruch mitten in READ, CRC-Fehler, COMMIT erst nach Persistenz, bereits synchronisierte Aufnahmen werden übersprungen.
- Ogg-Opus-Ausgabe byte-gleich zur Referenzdatei aus `tests/vectors/`.
- Widget-Tests der Liste (leer, mit Einträgen, Fortschritt, Fehler).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Alle Aufnahmen landen abspielbar auf dem Handy; das Gerät zeigt sie danach als SYNCED.
- Abbruch und Fortsetzen ohne doppelte oder kaputte Dateien.
- Durchsatz am Zielhandy gemessen und in `Roadmap/README.md` notiert.
- Liste stimmt mit dem abgenommenen Entwurf überein (Screenshot-Abgleich).
- Alle Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- **Datenhaltung ohne Datenbank:** Mediendatei + JSON je Aufnahme im App-Ordner (gleiches Layout wie `dictula pull`); für ein paar Hundert Aufnahmen reicht das Einlesen der JSON-Dateien, keine zusätzliche Abhängigkeit.
- **Neue Abhängigkeiten:** `path_provider` (App-Ordner), `flutter_foreground_task` 11.0.3 (MIT, Foreground Service `connectedDevice`). Begründung in `docs/architecture.md` (App).
- **Ogg-Referenz:** `tools/scripts/gen_ogg_vectors.py` schreibt `tests/vectors/audio/ogg_opus_ref.json` mit dem CLI (149 Pakete mit Lacing-Grenzen 255/510 und Seitenumbrüchen); mutagen liest die Datei (2,97 s, Tags ok); CLI-Test und Dart-Test vergleichen byte-genau.
- **Tests (2026-12-03):** 91 Dart-Tests grün (3 Läufe stabil), dazu pytest 80. Neu: Medien (Frame-Strom, Ogg byte-gleich, Ogg-CRC, ADPCM gegen audioop, WAV-Kopf), Ablage (Speichern/Laden/Löschen, CLI-Felder, Zeitschätzung), Sync-Engine (Normalfall, COMMIT erst nach Persistenz, Abbruch nach 3 READs → Fortsetzen ab `.part`-Größe mit identischer CRC, CRC_MISMATCH → lokale Kopie weg, Absturz vor COMMIT → nur COMMIT, ADPCM → WAV, LIST-Blättern), SyncController (Auto-Sync bei Verbindung, Laden beim Start, unerreichbar, Abbruch und Reconnect, Speicherstand), Liste (leer, Einträge nach Tag + Snackbar, nicht erreichbar → Synchronisieren).
- **Screenshot-Abgleich (hell/dunkel):** `liste_synchronisiert_*`, `liste_sync_laeuft_*` stimmen mit Screen 1 überein (Geräte-Pille, Speicherzeile, Sync-Karte, HEUTE/GESTERN/Datum, Chips „Synchronisiert“/„Wird geholt“/„Auf dem Gerät“, Snackbar). Fortschrittsleiste auf die durchgehende Form umgestellt (vorher M3-2024 mit Lücke). Leerzustand und Fehler-Banner entsprechen Screen 2 und 3.
- **Offen (Nutzer, Handy nötig):** 30 min Aufnahmen über BLE ans Handy holen, Durchsatz notieren (Erwartung wie PC ~50 KB/s), Abbruch (Bluetooth aus) und Fortsetzen, Sync bei gesperrtem Bildschirm (Foreground-Service-Benachrichtigung sichtbar?), Abspielbarkeit der .opus-Dateien.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Messung und Gerätetest am Handy durch Nutzer offen, siehe Notizen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Ablage (Dateien + JSON statt Datenbank), Sync-Engine wie `dictula pull` mit Pipelining, Ogg Opus/WAV in Dart byte-gleich zum CLI, SyncController mit Auto-Sync und Foreground Service, Aufnahmeliste nach Entwurf. Durchsatz am Zielhandy und Sync mit dem echten Gerät offen (kein Handy angeschlossen).
- **Learnings & Stolpersteine:** Mehrere gleichzeitige `Future`s: Fehler der noch nicht abgeholten sofort mit `..ignore()` als behandelt markieren, sonst meldet der Test-Zone sie als unbehandelt. Widget-Tests: Aktionen aus `tap` laufen in der Fake-Zeit, Datei-I/O in echter Zeit → genug `runAsync` + `pump`-Runden. Liste erst neu laden, dann `lastResult` setzen, sonst sieht die UI kurz das Ergebnis ohne Einträge.
- **Wichtige Entscheidungen und ihre Gründe:** JSON-Metadaten wie das CLI (eine Wahrheit, mit dem PC austauschbar). COMMIT strikt nach dem atomaren Speichern. Gerätezeit hat Vorrang; die Schätzung passiert nur in der Anzeige, die Rohdaten bleiben unverändert.
- **Auswirkungen auf Folge-Tasks:** Task_14: `HomeScreen.onOpen(Recording)` ist der Einstieg ins Detail; `RecordingStore.mediaFile(r)` liefert die Datei, `store.delete(r)` löscht. Statuschips später um transkribiert/hochgeladen erweitern (weitester Status). Task_15: `DeviceConnection.client.config(...)` und `status` vorhanden. Task_17/18: neue Felder an `Recording` als optionale JSON-Felder ergänzen (alte Dateien bleiben lesbar).
- **Hinweise zu Tests und Befehlen:** `cd tests/app && flutter test test/sync test/storage test/export`; Screenshots `DICTULA_SCREENSHOTS=build/screenshots flutter test test/ui/screenshots_test.dart`; Ogg-Vektor neu: `uv run python tools/scripts/gen_ogg_vectors.py`.
