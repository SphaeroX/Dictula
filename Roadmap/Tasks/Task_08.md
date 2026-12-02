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

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

<!-- ERKENNTNISSE-OFFEN: Vor der Archivierung ausfüllen und diese Zeile löschen. -->

Vor der Archivierung vom Agenten auszufüllen. Schreibe so, dass ein Agent, der diesen Task nie gesehen hat, davon bei späteren Tasks profitiert:

- **Umgesetzt (und Abweichungen vom Plan):**
- **Learnings & Stolpersteine:**
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:**
- **Hinweise zu Tests und Befehlen:**
