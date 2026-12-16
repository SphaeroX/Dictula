# Dictula – Roadmap

Projektübergreifendes Gedächtnis. Agenten lesen diese Datei vor jedem Task und aktualisieren sie, wenn sich etwas ergibt, das über einen einzelnen Task hinausgeht. Regeln für die Arbeit: [AGENTS.md](AGENTS.md).

## Projektziel

Dictula ist ein kleines Diktiergerät für die Hosentasche: Button 1 s halten startet eine Aufnahme, die läuft, solange der Button gehalten wird. Aufnahmen werden komprimiert auf dem Gerät gespeichert, später per Bluetooth mit einer Android-App synchronisiert, dort auf Deutsch transkribiert und in die Cloud geladen, wo eine Claude-Routine (Abo des Nutzers) sie weiterverarbeitet. Die Akkulaufzeit im Standby soll Wochen betragen.

**Was die Software tut:**
- **Firmware (ESP32-C3, ESP-IDF):** Button-/LED-Bedienung, I2S-Aufnahme beider Mikrofone (gemischt zu mono), Opus-Kompression (16 kbps), Speicherung in einem stromausfallsicheren Log-Ring auf dem 16-MB-SPI-Flash, Energiesparen über zwei wählbare Sleep-Modi (Light Sleep mit Button-Wake oder Deep Sleep mit IMU-Wake), ein binäres Sync-Protokoll über USB und BLE, OTA-Updates.
- **Python-CLI (`tools/dictula_cli`):** Referenz-Client für Entwicklung und Tests (PCM-Dump, Aufnahmen ziehen, Flash inspizieren, OTA).
- **Android-App (Flutter):** Gerät koppeln, Aufnahmen synchronisieren, abspielen, löschen, Geräteeinstellungen (Sleep-Modus, Haltezeit, IMU-Schwelle), on-device Transkription (Whisper, Deutsch), Upload von Audio + Transkript nach Cloudflare R2.
- **Pipeline:** Eine Claude-Routine holt neue Transkripte aus R2 und verarbeitet sie.

**Zielgruppe:** Der Entwickler selbst (Einzelnutzer, ein Gerät, ein Android-Handy).

**Nicht-Ziele:**
- Änderungen an der gefertigten Platine V1 (final, siehe `docs/architecture.md`). Die zweite Hardware-Generation V2 wird ab Task_29 auf Wunsch des Nutzers daneben geplant (`docs/hardware/v2/README.md`).
- iOS-App.
- Wi-Fi-Transfer (SoftAP-Turbo) – nur bei Bedarf in einer späteren Roadmap, falls BLE in der Praxis zu langsam ist.
- Audio-Verarbeitung durch Claude selbst (Claude kann Audio nicht transkribieren; Transkription passiert auf dem Handy).
- Mehrere Nutzer, Benutzerkonten, eigener Server außer R2 (ggf. ein kleiner Worker).

## Aktueller Status

Stand: 2026-12-05 – Tasks 01–23 erledigt (Task_20 entfallen). Neu ist die Notizverwaltung: Ordner mit Anweisung an Claude, Mehrfachauswahl, wählbare Spracherkennung (Parakeet, Canary) und ein KI-Assistent für Titel und Sortierung (Qwen3.5 über llamadart). Neu (Task_26): Mehrmals halten ergibt eine Notiz aus Segmenten mit Piepton an den Grenzen, Kurzklick oder Zeitfenster schließt sie ab (Flash-Format 2, Firmware-Build 13). Neu (Task_25, vorgezogen): KiCad-Rekonstruktion der Platine mit Fertigungsdaten (`docs/hardware/kicad/`) und Elektronik-Review (`REVIEW.md`); dessen Firmware-Hinweise C2–C5 setzt Task_27 um (Brownout Stufe 4 mit Schutzschlaf bis USB, definierte I2S-/Flash-Pins im Schlaf, `PULL_UP_EN` am LSM6DSL); die Ruhestrom-Kennzahlen (C1) warten auf die µA-Messung. Neu (2026-12-16, Task_24): Sync per Kurzklick auch bei geschlossener App (CompanionDeviceManager, ab Android 16, Schalter „Automatisch synchronisieren“). Neu (Task_28): Entrauschen vor der Erkennung (DPDFNet über sherpa-onnx, Standard aus, nur bei lautem Hintergrund und gedämpft, weil volles Entrauschen die Erkennung verschlechtert). Beides wartet auf den Test am Pixel. **Neu (2026-12-15, Task_29 vorgezogen): Hardware V2** – zwei PDM-Mikrofone (IM73D122, 73 dB) auf der Front, seitlicher Taster, Vibrationsmotor, RGB-LED, 4 GB SD-NAND, ESP32-C6, Akku hinter der Platine, etwa halbes Volumen; Research `docs/research/Task_29-hardware-v2-bauteile.md`, Konzept `docs/hardware/v2/README.md`, Folge-Tasks 30–37 (Arbeitszweig `hardware-v2`). Entscheidungen E1–E7 stehen (Modul, Akku 402025, Taster rechts, RGB-LED auf der Front → beidseitige Standard-Bestückung, 4 GB, kein Testboard, 24 kbps); die maßstäbliche Konzeptzeichnung ist abgenommen (Task_30, 2026-12-15); der Schaltplan steht mit Review (Task_32: `docs/hardware/v2/kicad/`, Münzmotor statt SMD-Motor wegen Bauhöhe); das Layout mit Fertigungsdaten steht (Task_33: 22 × 33 mm, 4 Lagen, DRC sauber, unabhängiges Layout-Review eingearbeitet, Bestellanleitung im V2-README), ebenso das Gehäuse V3 (Task_34: 24,7 × 35,7 × 10,95 mm, rechnerische Passprüfung); die Firmware unterstützt V2 (Task_35: ein Quellstand, Builds `build/` für V1 und `build_v2/` für den C6, PDM-Dezimierer in Software, RGB-LED, Motor, Akkumessung per ADC, Deep Sleep mit Taster als V2-Standard, Opus-Bitrate 16/24/32 einstellbar, App/CLI zeigen die Hardware); der Speicher läuft auf dem SD-NAND (Task_36: Flash-Format 3 mit strikter Segmentkette, Stromausfall an jedem Block getestet, `flash-inspect` im CLI, App rechnet die Speicheranzeige je Hardware). Task_37 ist vorbereitet (`docs/hardware/v2/bring-up.md`, HIL-Tests `tests/hil/`) und ohne `RUN_` zurückgestellt, bis die Platinen da sind: Bestellung durch den Nutzer nach der Anleitung im V2-README. Handy-Prüfungen: `docs/test-checklist.md`. Diese Cloud-Umgebung „Dictula“ erlaubt huggingface.co, damit Modelle geprüft werden können.

| Task | Titel | Status |
|---|---|---|
| 01 | Design-System festlegen (Abnahme) | erledigt |
| 02 | Kern-Screens entwerfen (Abnahme) | erledigt |
| 03 | Firmware-Durchstich: Bring-up | erledigt |
| 04 | Button-State-Machine und LED-Muster | erledigt (Gerätetest durch Nutzer offen) |
| 05 | I2S-Capture, DSP und CLI `dump-pcm` | erledigt (Hörprobe durch Nutzer offen) |
| 06 | Flash-Log-Ring (Research) | erledigt |
| 07 | Opus-Encoder und Aufnahme-Pipeline (Research) | erledigt (Buttontest durch Nutzer offen) |
| 08 | Sync-Protokoll über USB und `dictula pull` | erledigt |
| 09 | Light Sleep (LIGHT_BUTTON) und Akkumodell | erledigt (Button-/24-h-Test durch Nutzer offen) |
| 10 | Deep Sleep mit IMU-Wake (Research) | erledigt (Praxistest mit Bewegung durch Nutzer offen) |
| 11 | BLE-Transport | erledigt (Dreifachklick am Gerät durch Nutzer offen) |
| 12 | App-Durchstich: Design-Tokens und Pairing | erledigt (Kopplung am Handy durch Nutzer offen) |
| 13 | App: Aufnahmeliste und Sync | erledigt (Durchsatz und Sync am Handy durch Nutzer offen) |
| 14 | App: Aufnahme-Detail und Player | erledigt (Wiedergabe am Handy durch Nutzer offen) |
| 15 | Screen „Gerät & Energie“ entwerfen (Abnahme) | erledigt |
| 16 | App: Gerät & Energie | erledigt (Bedienung am Handy durch Nutzer offen) |
| 17 | On-device-Transkription Deutsch (Research) | erledigt (Echtzeitfaktor am Handy durch Nutzer offen) |
| 18 | R2-Upload und Claude-Routine | erledigt (Ende-zu-Ende mit echtem R2-Bucket durch Nutzer offen) |
| 19 | OTA A/B mit Rollback | erledigt (Update aus der App am Handy durch Nutzer offen) |
| 20 | Notizen verwalten, Modellwahl und KI-Titel entwerfen (Abnahme) | entfallen (Nutzer: „alles fertig machen“) |
| 21 | App: Mehrfachauswahl, Teilen, Löschen und Ordner | erledigt (Bedienung am Handy durch Nutzer offen) |
| 22 | Spracherkennung: Modell wählbar (Research) | erledigt (Canary am Handy durch Nutzer offen) |
| 23 | KI-Assistent: automatischer Titel und Ordner-Sortierung (Research) | erledigt (Praxistest am Handy durch Nutzer offen) |
| 24 | Sync per Knopf am Gerät auch bei geschlossener App (Research) | erledigt (Test am Pixel durch Nutzer offen) |
| 25 | KiCad-Projekt der Platine rekonstruieren mit Elektronik-Review | erledigt, vorgezogen (Platine nachmessen, `docs/test-checklist.md` Abschnitt 5, durch Nutzer offen) |
| 26 | Notiz aus mehreren Aufnahme-Segmenten, Abschluss per Kurzklick (Research) | erledigt, vorgezogen (Taster, Piepton, App am Handy durch Nutzer offen) |
| 27 | Firmware-Hinweise aus dem Elektronik-Review (Schlaf-Pins, IMU-Pullups, Brownout) | erledigt, vorgezogen (Flashen und Prüfungen `docs/test-checklist.md` 5.8–5.14 durch Nutzer offen) |
| 28 | Stimme isolieren und Rauschen entfernen vor der Transkription (Research) | erledigt (Test am Pixel durch Nutzer offen) |
| 29 | Hardware V2: Anforderungen und Bauteilrecherche (Research) | erledigt, vorgezogen |
| 30 | Hardware V2: Konzept-Abnahme (Abnahme) | erledigt (abgenommen 2026-12-15) |
| 31 | Hardware V2: Machbarkeitstest auf Entwicklungsboards (Research) | entfallen (Nutzer: kein Testboard; PDM-Dezimierer wandert in Task_35) |
| 32 | Hardware V2: Schaltplan mit Elektronik-Review | erledigt |
| 33 | Hardware V2: Layout und Fertigungsdaten für JLCPCB | erledigt |
| 34 | Hardware V2: Gehäuse V3 | erledigt |
| 35 | Firmware: Board-Unterstützung Hardware V2 | erledigt |
| 36 | Firmware: Aufnahmespeicher auf SD-NAND, Flash-Format 3 (Research) | erledigt (Gerätetests 7.11–7.15 offen) |
| 37 | Hardware V2: Bestellung und Inbetriebnahme | vorbereitet, zurückgestellt bis die Platinen da sind |

Status ist `offen`, `läuft` (Datei trägt das Präfix `RUN_`) oder `erledigt` (Datei liegt in `Archiv/`). Die Tabelle wird beim Archivieren eines Tasks aktualisiert.

## Design-Referenz

Verbindlich für alle Oberflächen-Tasks (Regeln: [AGENTS.md](AGENTS.md), Abschnitt "Design-Abnahme"). Die abgenommenen Werte stehen in `docs/design.md`.

- **Design-System:** abgenommen 2026-12-03: https://claude.ai/artifact/FZRB2zEAxE3FTC3CgxK2z6 (Werte: `docs/design.md`, `docs/design/tokens.json`)
- **Hardware V2, Konzeptzeichnung:** abgenommen 2026-12-15: https://claude.ai/artifact/K6eDV4W39eebmxGMYBJyF6 (Task_30; Werte: `docs/hardware/v2/README.md`)
- **Gerät & Energie (Task_15):** abgenommen 2026-12-03: https://claude.ai/artifact/P8k2qmni4vnLCLwNYpq7a5
- **Kern-Screens (Aufnahmeliste + Sync, Aufnahme-Detail, Pairing/Einrichtung):** abgenommen 2026-12-03: https://claude.ai/artifact/1jfWL8Mv6CoXr4M2FHHEpf

## Taskübergreifende Entwicklungsinfos

Globale Informationen, Architekturentscheidungen und Wissen, das für das gesamte Projekt gilt. Wird laufend ergänzt; jeden Eintrag mit dem Task kennzeichnen, aus dem er stammt.

- **[Planung]** Vollständige Architektur, Pinout, Strombudget und Begründungen: `docs/architecture.md`. Hardware-Unterlagen (Schaltplan, STLs, ScanRuler-Projekt): `docs/hardware/`.
- **[Planung]** Firmware-Framework ESP-IDF (nicht Zephyr, nicht Arduino). Portabler, host-testbarer C-Kern `firmware/components/dictula_core` (Ring, Protokoll, FSMs, Zeitbasis, Akkumodell) ohne IDF-Abhängigkeiten; Hardware hinter `dictula_hal`-Interfaces.
- **[Planung]** Konsole ausschließlich über USB-Serial-JTAG (GPIO20/21 sind Flash-Pins). RTC-Watchdog immer aktiv (kein Reset-Taster, kein Schalter).
- **[Planung]** LEDs sind aktiv LOW (GPIO10 rot, GPIO8 grün). Button GPIO9 aktiv LOW mit internem Pull-up.
- **[Planung]** Ein transportagnostisches Binärprotokoll für USB-CDC und BLE; Testvektoren werden von C, Python und Dart gemeinsam genutzt.
- **[Planung]** Uhrzeit: kein RTC-Quarz; App/CLI senden bei jedem Connect UTC (`SET_TIME`), Aufnahmen tragen `(boot_id, rtc_ms)` und werden nachträglich korrigiert.

- **[Task_03]** ESP-IDF v6.1.1 mit Python 3.12; Firmware immer über `tools/scripts/idf.ps1` bauen/flashen, Logs mit `tools/scripts/serial_capture.py` lesen (Board = COM5). Details: `docs/architecture.md`, `docs/testing.md`.
- **[Task_03]** Peripherie-Bring-up nachgewiesen (IMU, NOR-Flash): `docs/hardware/bring-up.md`.

- **[Task_05]** Python-CLI ist ein installierbares Paket: `uv run dictula <befehl>`. Firmware-Konsole läuft über den USB-Serial-JTAG-Treiber (`pcm_dump_init`), Binärrahmen und Logs teilen sich den Port; Hosts finden Rahmen über Magic + CRC.

- **[Task_06]** Aufnahmespeicher `dlog` (Format `docs/flash-format.md`, Research `docs/research/Task_06-nor-log-ring.md`), am Gerät mit Reset-Tests bestätigt. Entwicklungsbefehle: `uv run dictula console --port COM5 <BEFEHL> --until <regex>`.
- **[Task_06]** FreeRTOS-Tick ist 1 kHz. Nach Änderungen an `sdkconfig.defaults` `firmware/sdkconfig` löschen.

- **[Task_07]** Aufnahmen laufen: Opus 16 kbps über micro-opus (2,59× Echtzeit am C3), Pipeline in `main/recorder.c`, 5-min-Aufnahme ohne Drops. Gerätetests ohne Button: `uv run dictula console --port COM5 "REC 30" --until "REC saved" --timeout 70`.

- **[Task_08]** Protokoll v1 (`docs/protocol.md`) mit gemeinsamen Vektoren in `tests/vectors/protocol/`; `uv run dictula pull --port COM5 --out recordings` holt Aufnahmen als Ogg Opus + JSON und markiert sie als synchronisiert. `recordings/` ist git-ignoriert (keine echten Aufnahmen committen).

- **[Task_09]** Light Sleep nur ohne USB (USB-Serial-JTAG überlebt ihn nicht); Tests mit USB über `AUTOSLEEP`/`SLEEPTEST` mit anschließendem Neustart. Akkustand ist eine Schätzung (`dictula_core/battery_model`).

- **[Task_10]** Schlafmodus wählbar (`dictula config ... set sleep_mode=DEEP_IMU`), Default LIGHT_BUTTON. Gerätezeit `devtime_ms()` läuft über Deep Sleep weiter, `boot_id` bleibt. Kein Tap-Wake (zu stromhungrig).

- **[Task_11]** BLE-Sync läuft (`dictula pull --ble`, 50 KB/s mit Pipelining). Pairing nur im Fenster (Dreifachklick/`BLEPAIR`). Heap ist knapp (C3 ohne PSRAM): neue RAM-Verbraucher vorher prüfen. Keine blockierenden NimBLE-HCI-Aufrufe in Callbacks.

- **[Task_12]** App unter `app/`, Tests unter `tests/app/` (66). BLE über `universal_ble` hinter `DictulaCentral`/`ByteLink`; Fake-Gerät für Tests in `tests/app/test/support/`. Theme nur aus `docs/design/tokens.json` (Generator `tools/scripts/gen_design_tokens.py`). Kein Android-Handy am Entwicklungs-PC: Gerätetests der App macht der Nutzer.
- **[Task_13]** App-Sync wie `dictula pull` (Dateien + JSON im App-Ordner `recordings/`, keine DB). **Durchsatz am Zielhandy: noch nicht gemessen** (kein Handy am PC) – Nutzer misst beim ersten Sync (Erwartung ~50 KB/s wie am PC). Ogg-Ausgabe von CLI und App ist byte-gleich (gemeinsamer Vektor).
- **[Task_17]** Spracherkennung offline mit sherpa-onnx + Parakeet-TDT v3 (Modell 670 MB, Download in der App). Ergebnis `<name>.md` mit Frontmatter neben der Audiodatei. PC-Referenz: wortgleich, Echtzeitfaktor 0,24. Release-APK arm64 45,5 MB.
- **[Task_18]** Upload direkt nach R2 mit bucket-begrenztem Token (ADR 0001), Zugang im Keystore. Routine-Prompt `pipeline/routine.md` mit Standard-Verarbeitung (vom Nutzer bestätigt); Ende-zu-Ende-Test braucht das Cloudflare-Konto des Nutzers.
- **[Task_19]** Firmware-Update über das Protokoll mit Rollback: `dictula ota` (USB 101 KB/s, BLE 16 KB/s), Fortsetzen nach Abbruch, defektes Image → Rollback (am Gerät belegt). USB-Empfangspuffer 4,5 KB. `FW_BUILD` = 9.
- **[Task_16]** Screen „Gerät & Energie“ fertig; neue Befehle BATTERY_FULL/UNPAIR. **Windows-PC koppelt derzeit nicht neu** (Fehler im Windows-Bluetooth-Stack, mit Task_11-Firmware gegengeprüft) → Bluetooth am PC aus/an oder Neustart; die Firmware ist nicht betroffen.

- **[Task_21–23]** Ordner und Titel liegen in `library.json` (nicht im Aufnahme-JSON, das teilen Sync und CLI). Modellkataloge (Spracherkennung, KI) über `AsrModels` mit eigenem `prefsKey`. Echte Modelle lassen sich auf dem Linux-Host testen (sherpa_onnx_linux, llamadart-Build-Hook), Befehle in `docs/testing.md`.
- **[2026-12-05]** Release-Manifest braucht Berechtigungen, die Debug implizit hat (`INTERNET`); Test `tests/app/test/android/manifest_test.dart`. Der App-Start wartet nicht mehr auf den Bluetooth-Connect (`DeviceConnection.loadPaired`).

## Auffälligkeiten & Details

Dinge, die global noch zu beachten sind: Besonderheiten, bekannte Einschränkungen, kleinere Details. Wird laufend ergänzt.

- **[Task_01/Task_03]** Abweichung von der strikten Reihenfolge auf Anweisung des Nutzers: Design-Tasks warten auf Abnahme, Firmware-Tasks laufen weiter. Task_15 wurde nach Task_17–19 (Code) abgenommen; Task_16 und der App-Teil von Task_19 folgten danach. Alle noch offenen Hardware-, Handy- und Cloud-Prüfungen stehen in `docs/test-checklist.md`.
- Kein Akkuspannungs-Messpfad und kein Lade-Status-Pin: Akkustand ist nur eine Software-Schätzung (±20–30 %).
- GPIO9 (Button) ist BOOT-Strap: Button gedrückt beim Reset → Download-Modus. Gewollt, aber bei Brownout-Resets beachten.
- Kein µA-Messgerät vorhanden (Stand Planung): Stromwerte sind bis auf Weiteres Rechnungen aus Datenblättern.
- Deep Sleep kann beim ESP32-C3 nur über GPIO0–5 geweckt werden → Button (GPIO9) weckt nur aus Light Sleep; Deep Sleep nutzt IMU INT1 (GPIO5).
- **[Task_35]** Firmware für beide Boards: `HAL_HW_V2` trennt in HAL und `main`, der Kern bleibt boardfrei. HAL/`main` geändert → V1- und V2-Build müssen bauen. V2 hat einen messbaren Akku (`batt_meter`) und keinen IMU-Pfad; V2-Prüfungen am Gerät: `docs/test-checklist.md`, Abschnitt 7.
- **[Task_28]** Entrauschen schadet Parakeet/Canary, wenn es voll arbeitet; nur gedämpft (12 dB) und nur unter 10 dB geschätztem SNR (`transcribe/denoise.dart`). Modell-URLs auf Hugging Face immer auf einen Commit pinnen, nie `resolve/main` (Test `model_urls_pinned_test.dart`).
- **[Task_24]** `main()` läuft auch ohne Oberfläche (eine Flutter-Engine je Prozess, `EngineHolder.kt`); die Kette Sync → Erkennung → Assistent → Upload ist `lib/pipeline/pipeline.dart`. Android weckt die App über den CompanionDeviceManager, wenn das Gerät advertised (`lib/wake/`, nur ab Android 16, Schalter „Automatisch synchronisieren“).
- **[Task_36]** Aufnahmespeicher je Board über `firmware/main/rlog.h` (`dlog` NOR / `sdlog` SD-NAND, gleiche Schnittstelle). Flash-Format 3 ist in C (`sdlog`) und Python (`flash3.py`) umgesetzt, Vektoren aus `gen_flash3_vectors.py`; die App liest es nicht. STATUS-Speicherfelder zählen auf V2 64-KB-Segmente.
- **[Task_34]** Gehäuse V3 in SolidCraft (`docs/hardware/v2/mechanics/Gehaeuse_V3.sc`); die Passprüfung `tests/tools/test_case_v2.py` liest das Einbaulage-STL und die KiCad-Platine (Courtyards, `HEIGHT_MM`). Nach Änderungen an Platzierung oder Bauteilhöhen beide Tests laufen lassen. Der SolidCraft-MCP schreibt nur in seinen Temp-Ordner; Dateien danach ins Repo kopieren.
- **[Task_33]** Layout per Skript (`kicad_build_v2.py`, Freerouting mit mehreren Versuchen, ~5–15 min). In1 bleibt reine GND-Ebene; Versorgungs- und enge Pin-Ausgänge (Lader, ESD) sind fest vorverlegt. Nach jeder Änderung: Vorverlegung DRC-sauber, dann voller Lauf, dann `test_kicad_v2.py` (DRC ohne Fehler und Warnungen).
- **[Task_32]** V2-Schaltplan und Footprints entstehen per Skript (`kicad_build_v2.py`, `easyeda_import.py`); Platz auf der Akkuseite ist knapp (≈ 85 % Courtyard-Belegung) → Layout mit 4 Lagen und Passiven/Testpads auf der Front.
- **[Task_29]** Hardware V2 entsteht neben V1: V1-Dateien (`docs/hardware/`, `kicad_build.py`, V1-Tests) nie für V2 ändern; V2 liegt unter `docs/hardware/v2/`. Die Firmware wird für beide Boards gebaut (Board-Auswahl ab Task_35). ESP32-C3/C6 können PDM nur roh lesen → Dezimierung in Software im Kern (Task_31). Alle Kernteile sind bei JLCPCB Extended; Bestände vor jeder Bestellung live prüfen.
