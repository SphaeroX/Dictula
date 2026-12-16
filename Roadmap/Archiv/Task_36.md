# Task_36: Firmware – Aufnahmespeicher auf SD-NAND, Flash-Format 3 (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_36.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Auf V2 speichert die Firmware Aufnahmen stromausfallsicher auf dem SD-NAND (4 GB) statt im 16-MB-NOR. Das Log-Format ist als Flash-Format 3 spezifiziert und in C, Python und Dart mit Testvektoren abgesichert. Der Lastschalter hält das SD-NAND außerhalb von Aufnahme und Sync stromlos.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_35 archiviert.
- **Stand nach Task_35:** Auf V2 gibt `hal_nor` `ESP_ERR_NOT_SUPPORTED` zurück; `storage`/`dlog` laufen dort nicht, Aufnahmen enden mit Fehler-LED und Motor-Fehlermuster. NVS (Konfiguration) funktioniert. SD-Pins (SPI-Modus): CS 18, CLK 19, MOSI 20, MISO 21, Versorgung über Lastschalter `HAL_PIN_SD_PWR_EN` (14, HIGH = aus im Reset). Vor dem Abschalten SD-Leitungen LOW/hochohmig und Pull-ups aus, danach ≥ 0,3 s warten (`docs/hardware/v2/README.md`, Firmware-Regeln); `sleep_pins_deep_v2()` erledigt das für den Schlaf. Opus läuft auf V2 mit 24 kbps (Schlüssel 7) → Sektor-/Segmentgrößen für ~3 KB/s auslegen.
- **Heute:** `dictula_core/dlog` nutzt NOR-Semantik (4-KB-Sektoren, Zustandswechsel als Bitlöschungen); Spezifikation `docs/flash-format.md`.
- **Vorschlag aus Task_29** (Research, Abschnitt 3): append-only Ring aus 64-KB-Segmenten mit Kopfsektor (Magic, Version, 64-Bit-Sequenz, Aufnahme-ID, CRC32), Zustände als Journal-Einträge, Kopfsuche per Binärsuche, abgerissenes Ende per CRC verwerfen, Schreiben in Schüben aus RAM-Puffer.

## Research vorab

- SD-Karten-/SD-NAND-Verhalten bei Stromausfall, Schreib-Latenzspitzen, Ausrichtung an Allocation Units, Trim/Erase im SPI-Modus; Aufarbeitung in `docs/research/Task_36-sd-nand-log.md` mit Testorakeln.

## Umfang

**Gehört dazu:**

- Spezifikation Flash-Format 3 in `docs/flash-format.md`, Testvektoren unter `tests/vectors/`, Prüfung in C (Kern), Python (CLI `flash-inspect`) und Dart, soweit die App das Format liest.
- Block-Backend im Kern mit Fake für Host-Tests (Stromausfall an jeder Schreibstelle simulieren); `hal_sd` mit `sdspi_host` und Lastschalter.
- Sync/Protokoll unverändert nach außen, oder Änderungen mit Spezifikation und Vektoren.

**Gehört nicht dazu:**

- FAT-Dateisystem, USB-Massenspeicher.

## Tests

- Unity/CTest: Schreiben, Wiederfinden, Zustandswechsel, Ring-Überlauf, Stromausfall an jeder Stelle (Fake), Vektoren. pytest und flutter_test für die Vektoren. Alle Suiten, weil sich das Flash-Format ändert.

## Akzeptanzkriterien

- Spezifikation, Vektoren und Tests in allen drei Sprachen grün; Stromausfall-Test am Gerät steht in `docs/test-checklist.md`.

## Notizen zu diesem Task

- 2026-12-16: Research `docs/research/Task_36-sd-nand-log.md`. Entscheidung: strikter Ring aus 64-KB-Segmenten mit Position = `seq mod nseg`, Kopf/Status A/B/Daten mit `seq` in jeder CRC (keine Altdaten, kein Erase), Checkpoint A/B an Block 0/1 mit `tail_seq`/`next_seq`, Start liest nur ab `tail_seq`; ohne Checkpoint Binärsuche über die Durchlaufnummer. Zustände über Status-Kopien statt Journal (einfacher, gleich sicher). Schübe zu 8 Blöcken (Verlust bei Stromausfall bis ~1,3 s der laufenden Aufnahme).
- Spezifikation Flash-Format 3 in `docs/flash-format.md`; Vektoren `tests/vectors/flash/format3.{json,h}` aus `tools/scripts/gen_flash3_vectors.py` (unabhängig, struct + zlib, baut auch Kartenabbilder). Geprüft in C (`test_sdlog_vectors.c`) und Python (`test_flash3.py`, neues `flash-inspect`). Dart: Die App liest das Format nicht (nur den unveränderten Frame-Strom); geändert hat sich für die App nur die Bedeutung der STATUS-Speicherfelder auf V2 (Segmente à 64 KB) → `DeviceStorage.fromStatus` mit `hw` und Bitrate, Test `device_storage_test.dart`, Spezifikation in `docs/protocol.md`.
- Kern `sdlog` mit derselben Schnittstelle wie `dlog` (Typen und Fehlercodes geteilt); `main/rlog.h` wählt je Board, Recorder/Sync/Notizen nutzen nur noch `rlog_*`. Stromausfalltest schneidet an jedem der ~200 Blöcke eines Szenarios ab (alt/neu/Müll), alles grün. Zwei Annahmen im eigenen neuen Test korrigiert: Markierung im Abriss darf beide Ausgänge haben; `rec_id`-Untergrenze kommt wie in der Firmware aus NVS. Mutationsprobe: ohne Sequenzprüfung im Kopf schlägt der Test fehl.
- `hal_sd`: `sdspi_host` + `sdmmc` (IDF-intern), Lastschalter LOW = an, ≥ 300 ms aus vor dem Wiedereinschalten, 20 ms Anlauf, beim Abschalten Treiber lösen, Leitungen LOW ohne Pull-ups. Einschalten beim ersten Zugriff, Abschalten nach 10 s Leerlauf und vor dem Deep Sleep. Puffer `_Alignas(4)` für DMA.
- Builds: V1 0xc9680 B, V2 0xfc2e0 B, ohne Warnungen. Tests: CTest 24/24, pytest 214 + 1 übersprungen, flutter test 267, ruff/clang-format/dart format/analyze sauber.
- Nicht am Gerät geprüft (keine V2-Platine): `docs/test-checklist.md` 7.11–7.15 (Erkennung, Aufnahme/Sync, Aufnahmebeginn nach SD-Abschaltung, Stromausfall K2, Ruhestrom).

## Erkenntnisse für Folge-Agenten

- Flash-Format 3 ändern: zuerst `docs/flash-format.md`, dann `gen_flash3_vectors.py` und Vektoren neu erzeugen; C, Python (und ggf. App) prüfen dieselben Bytes. Alle Suiten laufen lassen.
- `sdlog` hält nur Aufnahmen ab dem Ringende im Index (512 in der Firmware); passen beim Start nicht alle hinein, nimmt das Gerät nichts auf, bis synchronisiert und neu gestartet wurde (`index_full`).
- Die Recorder-Queue muss den Einschaltvorgang des SD-NAND (≤ ~0,4 s nach Leerlauf) und Schreibspitzen (bis 250 ms) überbrücken; am Gerät prüfen (7.13).
