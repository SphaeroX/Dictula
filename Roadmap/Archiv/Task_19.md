# Task_19: OTA A/B mit Rollback

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_19.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Neue Firmware lässt sich über das Sync-Protokoll per App (BLE) oder CLI (USB/BLE) einspielen. Ein abgebrochenes oder defektes Update führt automatisch zur alten Firmware zurück.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_11 und Task_16 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md`: interner Flash mit zwei OTA-Slots (~1,75 MB) + NVS. Protokoll-Befehle `OTA_BEGIN/DATA/END` sind seit Task_08 reserviert. Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens.

## Umfang

**Gehört dazu:**

- Partitionstabelle mit zwei OTA-Slots (falls noch nicht geschehen) und App-Rollback (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`).
- Protokoll `OTA_BEGIN/DATA/END` mit Größe, SHA-256, fortsetzbar per Offset.
- Selbsttest nach Update (Peripherie, Ring-Recovery) → als gültig markieren, sonst Rollback.
- CLI `dictula ota <bin>` (USB und BLE).
- App: Firmware-Update im Screen „Gerät & Energie“ (Datei wählen, Fortschritt, Ergebnis).

**Gehört nicht dazu:**

- Automatische Update-Verteilung aus dem Internet.

## Umsetzungsschritte

1. Partitionierung und Bootloader-Optionen prüfen/setzen.
2. OTA-Befehle im Kern (Zustandslogik host-testbar) und HAL implementieren.
3. Selbsttest und Gültig-Markierung implementieren.
4. CLI-Befehl implementieren.
5. App-Funktion im bestehenden Screen ergänzen (im abgenommenen Design; fehlende Elemente vorher abnehmen lassen).
6. Tests am Gerät: erfolgreiches Update, Abbruch mittendrin, absichtlich defektes Image.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Tests der OTA-Zustandslogik (falsche Reihenfolge, falsche Prüfsumme, Fortsetzen).
- pytest/Dart-Tests der OTA-Befehle gegen Testvektoren.
- Widget-Test Update-Ablauf in der App mit Fake-Transport.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Update per CLI und per App funktioniert; Version in `STATUS` ändert sich.
- Abbruch mittendrin → Gerät startet weiter mit alter Firmware.
- Defektes Image (Selbsttest schlägt fehl) → automatischer Rollback (im Task protokolliert).
- Alle Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

- **Reihenfolge:** Task_16 (App-Screen) wartet auf die Abnahme von Task_15. Firmware, Protokoll und CLI dieses Tasks hängen nicht davon ab und sind umgesetzt; der App-Teil (Update im Screen „Gerät & Energie“) folgt nach Task_16. Der Task bleibt bis dahin laufend.
- **Protokoll (2026-12-03):** OTA_BEGIN 0x10 (size, sha256 → offset), OTA_DATA 0x11 (offset, Daten → next, auch bei BAD_ARG), OTA_END 0x12, OTA_ABORT 0x13; Spezifikation `docs/protocol.md`; Vektoren in `frames.json` (8 neue Fälle) geprüft in C (Dispatch byte-gleich zu den Vektor-Antworten), Python und Dart. Der bestehende C-Testbackend-Initialisierer bekam vier `NULL` für die neuen Felder (Verhalten unverändert: ohne OTA → UNSUPPORTED).
- **Tests:** ctest 13 Suiten (neu `test_sha256` FIPS-Vektoren inkl. 1 Mio. 'a', `test_ota_fsm` 6 Fälle, OTA-Dispatch 2); pytest 107 (neu `test_ota.py` 4); Dart: OTA-Client 3, Nutzdaten 1.
- **Gerät (2026-12-03, COM5):** USB 10→9 mit 1-KB-Blöcken (30 KB/s, alter Puffer), 9→10 mit 4-KB-Blöcken **101,8 KB/s**; Build 11 mit absichtlich fehlschlagendem Selbsttest → Bootlog „Selbsttest nach Update fehlgeschlagen -> Rollback“, „Rollback to previously worked partition“, danach wieder Build 10 (state 2 = gültig); Abbruch nach 4 s bei 35 % → Build 10 läuft weiter, zweiter Aufruf setzt fort (4,1 s statt 7,9 s), danach Build 9; BLE 9→10 in 49 s (**16,4 KB/s**); zurück auf Build 9 per USB.
- **Fund:** Mit 1 KB USB-Empfangspuffer gingen Bytes großer Rahmen verloren (Gerät antwortete nicht) → Puffer 4,5 KB.
- **App-Teil (2026-12-03, nach Task_16):** Zeile „Firmware-Update“ im Screen: Datei wählen (`file_picker`), Fortschritt mit KB/s, „Gerät startet neu …“, Ergebnis „Aktualisiert: Build a → b“ bzw. Rollback-/Fehlertexte. Firmware öffnet nach bestätigtem Update 60 s Advertising, damit die App ohne Kurzklick wieder verbindet. Tests: Ablauf 5, Zeile 1 (Fake-Gerät startet nach END mit nächster Build-Nummer). Gerät: 12 → 13 → 12 per USB-OTA. BLE-Update aus der App am Handy offen (PC-Kopplung derzeit durch Windows gestört, siehe Task_16).
- **Früher offen:** App-Teil (nach Task_16): `DeviceClient.ota` ist fertig und getestet, es fehlt die Bedienung im Screen. BLE-Durchsatz ließe sich mit Pipelining (wie READ) erhöhen.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Update aus der App am Handy durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** OTA über das Protokoll (USB und BLE) mit Fortsetzen, SHA-256, Rollback per Selbsttest; CLI `dictula ota`; App-Bedienung im Screen „Gerät & Energie“. Abweichung: Selbsttest prüft den Aufnahmespeicher, nicht die IMU (die hat einen eigenen Fallback).
- **Learnings & Stolpersteine:** USB-Serial-JTAG verwirft Bytes, wenn der RX-Puffer während Flash-Schreibvorgängen überläuft → Puffer ≥ ein ganzer Rahmen. `esp_ota_begin` löscht den Slot vorab (Antwort auf BEGIN dauert Sekunden, Timeout 30 s). Nach dem Neustart ist das Gerät ohne USB unsichtbar → Advertising-Fenster nach bestätigtem Update.
- **Wichtige Entscheidungen und ihre Gründe:** SHA-256 selbst im Kern (portabel, host-testbar) statt mbedTLS; Zustandslogik getrennt von der HAL. Testbilder über CMake-Variablen (`DICTULA_FW_BUILD`, `DICTULA_SELFTEST_FAIL`) in eigenen Build-Ordnern.
- **Auswirkungen auf Folge-Tasks:** keine Folge-Tasks mehr. Für schnellere BLE-Updates könnte `ota` wie READ pipelinen (Reihenfolge bleibt gewahrt).
- **Hinweise zu Tests und Befehlen:** `ctest -R "ota_fsm|sha256|proto"`, `uv run pytest tests/tools/test_ota.py`, `flutter test test/ble/ota_client_test.dart test/settings/firmware_update_test.dart`; Gerät: `uv run dictula ota firmware/build/dictula.bin --port COM5`, `OTAINFO`.
