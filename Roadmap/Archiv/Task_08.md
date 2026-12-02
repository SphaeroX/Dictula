# Task_08: Sync-Protokoll über USB und `dictula pull`

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_08.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Aufnahmen lassen sich über USB vom Gerät auf den PC ziehen, als Ogg-Opus-Dateien speichern und danach auf dem Gerät als synchronisiert markieren. Das Protokoll ist transportunabhängig und wird später von BLE und App unverändert benutzt.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_07 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md`, Abschnitt Transfer. Befehle: `HELLO`, `SET_TIME`, `STATUS`, `LIST(since_seq)`, `READ(rec_id, offset, len)`, `COMMIT(rec_id, crc32)`, `DISCARD(rec_id)`, `CONFIG_GET/SET` (Grundgerüst), `OTA_*` (nur reserviert).

## Umfang

**Gehört dazu:**

- Protokoll-Spezifikation `docs/protocol.md` (Framing mit Länge + CRC, Versionsfeld, Fehlercodes, Fortsetzen per Offset).
- `dictula_core/proto` (Parser/Encoder, Dispatcher) – transportunabhängig.
- USB-CDC-Transport in der Firmware.
- Zeitbasis `dictula_core/timebase`: `SET_TIME`, `(boot_id, rtc_ms)` → Unix-Zeit, nachträgliche lineare Korrektur.
- Gemeinsame Testvektoren (z. B. `tests/vectors/protocol/*.json` oder binär) für C, Python und später Dart.
- CLI: `dictula pull` (LIST → READ → Ogg-Opus/WAV schreiben → COMMIT), `dictula status`, `dictula set-time`.

**Gehört nicht dazu:**

- BLE (Task_11).
- Konfigurationsparameter für Sleep (Task_10/11 ergänzen sie).

## Umsetzungsschritte

1. Protokoll spezifizieren und Testvektoren erzeugen.
2. `proto` im Kern testgetrieben implementieren.
3. `timebase` testgetrieben implementieren.
4. USB-CDC-Transport anbinden.
5. CLI-Gegenseite in Python implementieren, inkl. Ogg-Opus-Container (bzw. WAV bei ADPCM) und JSON-Metadaten pro Aufnahme.
6. Ende-zu-Ende-Test: Aufnahme → `dictula pull` → Datei abspielen → Gerät zeigt SYNCED.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- C-Host-Tests gegen die gemeinsamen Testvektoren (Encode/Decode, CRC-Fehler, unbekannter Befehl, Fortsetzen ab Offset).
- pytest gegen dieselben Testvektoren.
- Host-Tests `timebase`: Korrektur bei Drift, Reset ohne Sync markiert Zeit als geschätzt.
- pytest: Ogg-Opus-Datei ist gültig (z. B. Prüfung per Parser / Abspielbarkeit mit bekannten Frames).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- `dictula pull` holt alle Aufnahmen als abspielbare Dateien mit korrekten Zeitstempeln und markiert sie auf dem Gerät als SYNCED.
- Abbruch mitten im Transfer und erneuter Aufruf setzt fort, ohne Daten doppelt oder kaputt zu schreiben.
- Alle Tests (C und Python) gegen dieselben Testvektoren grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- Magic ist `D1 C7` statt ASCII, damit Rahmen und Text-Entwicklungsbefehle sich auf USB nicht stören.
- Host: `test_proto` (13 Tests inkl. aller Vektoren), `test_timebase` (8), pytest `test_proto.py`, `test_media.py` (Ogg gegen mutagen, ADPCM gegen Referenz), `test_pull.py` (Fake-Gerät: Abbruch + Fortsetzen ohne doppelte Bytes, verlorener COMMIT) – 57 Python-Tests grün.
- Gerät (2026-12-02): `dictula status --list` ok; `set-time` → Aufnahmen danach mit `time_flags` 2 und korrekter UTC-Zeit; `pull` mit Abbruch nach 4 s (106 496 B von rec 19 in `.part`), zweiter Lauf setzt fort, alle 3 Aufnahmen als `.opus` + `.json`, Gerät danach 0 Aufnahmen. Durchsatz ~75 KB/s (2-min-Aufnahme in ~3 s).
- Offen (Nutzer): Abspielen einer echten Sprachaufnahme (`recordings/` enthält Raumrauschen-Testaufnahmen; Windows Media Player spielt `.opus`). Auf dem PC gab es keinen Opus-Decoder für einen automatischen Dekodiertest; die App (Task_13/14) dekodiert die Dateien.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Spezifikation `docs/protocol.md`, Vektorgenerator `tools/scripts/gen_proto_vectors.py`, `dictula_core/proto` (Parser, Encoder, Dispatcher), `dictula_core/timebase`, `main/sync.c` (Backend, NVS-Anker, Haltezeit-Konfiguration), CLI `status`, `set-time`, `pull`. Statt USB-CDC wird die vorhandene USB-Serial-JTAG-Konsole genutzt (gleiche Wirkung, kein zweites USB-Gerät nötig). Dart-Gegenseite folgt in Task_12.
- **Learnings & Stolpersteine:** Der Ogg-CRC ist nicht zlib (nicht reflektiert, Init 0). `mutagen` eignet sich als unabhängiges Orakel (Seiten parsen und byte-gleich neu schreiben). `ruff --fix` hat einmal Generator-Code umformatiert – danach Vektoren neu erzeugen und `git status tests/vectors` prüfen (muss leer bleiben).
- **Wichtige Entscheidungen und ihre Gründe:** Dateinamen im CLI stabil `dictula_r<rec_id>.opus/.json` (Fortsetzen unabhängig von der Zeit-Schätzung); Datum steht im JSON und im Ogg-Tag `DATE`. COMMIT prüft die CRC über den ganzen Frame-Strom am Gerät; NOT_FOUND bei Wiederholung gilt als Erfolg. READ-Blöcke 2048 B.
- **Auswirkungen auf Folge-Tasks:** Task_11 (BLE): `sync_handle_frame()` nimmt komplette Rahmen entgegen; Antworten über dieselbe Schreibfunktion, ggf. in MTU-Stücke teilen. Task_12/13 (App): Payload-Layouts und Vektoren aus `tests/vectors/protocol/frames.json` übernehmen; Ogg-Verpackung wie `tools/dictula_cli/media.py`. Task_09/10: CONFIG-Schlüssel für Sleep-Modus ergänzen (Spezifikation zuerst). `FW_BUILD` in `main/sync.h` bei relevanten Firmware-Änderungen erhöhen.
- **Hinweise zu Tests und Befehlen:** `ctest -R "proto|timebase"`, `uv run pytest tests/tools`, Gerät: `uv run dictula status --port COM5 --list`, `uv run dictula pull --port COM5 --out recordings`.
