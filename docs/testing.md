# Testing-Strategie

> Wann lesen: bevor du Tests schreibst, Tests ausführst oder die Test-Konfiguration änderst.

## Testing-Suiten

Alle Tests liegen ausschließlich unter `tests/` im Projektroot (Vorgabe der Roadmap), nie in `firmware/`, `app/` oder `tools/`.

| Bereich | Ort | Suite | Warum |
|---|---|---|---|
| Firmware-Kern (`dictula_core`) | `tests/firmware/` | Unity + CMake/CTest, Host-Build mit MinGW-gcc | Kern ist plattformfrei; schnelle TDD-Zyklen ohne Board, Fakes für Flash/Zeit/Transport |
| Python-CLI | `tests/tools/` | pytest | Ökosystem-Standard, über `uv run` in der `.venv` |
| Flutter-App | `tests/app/` | flutter_test | eigenes Dart-Paket mit `path:`-Abhängigkeit auf `../../app`; liest Vektoren und `docs/design/tokens.json` relativ zu `tests/app/` |
| Gemeinsame Testvektoren | `tests/vectors/` | – | Protokoll-/Formatvektoren, von C, Python und Dart identisch geprüft |
| Hardware-in-the-Loop | `tests/hil/` | pytest + echtes Gerät per USB | nur für Verhalten, das Hardware braucht; als `hil` markiert und nicht Teil des Standardlaufs. Port aus `DICTULA_HIL_PORT`, sonst übersprungen: `$env:DICTULA_HIL_PORT='COM7'; uv run pytest tests/hil -m hil`. `test_v2_bringup.py`: V2-Kennung, SD-NAND gemountet, Akku gemessen, Laden, Bitrate, Aufnahmen vollständig lesbar (Task_37, `docs/hardware/v2/bring-up.md`) |

## TDD-Ablauf (verbindlich, siehe `AGENTS.md`)

1. Red: Test schreiben, ausführen, Fehlschlag prüfen.
2. Green: minimalen Code schreiben, bis der Test besteht.
3. Refactor: aufräumen, Tests bleiben grün.

## Befehle

```bash
# Python-CLI (Paket wird mit uv sync installiert; Befehl: uv run dictula ...)
uv run pytest                                   # alle Tool-Tests
uv run pytest tests/tools/test_<modul>.py       # eine Datei
uv run pytest tests/tools/test_<modul>.py::test_<name>   # ein Test

# Firmware-Kern (Host) – Unity 2.6.0 liegt vendored in tests/firmware/third_party/unity
cmake -S tests/firmware -B tests/firmware/build -G Ninja
cmake --build tests/firmware/build
ctest --test-dir tests/firmware/build --output-on-failure            # alle
ctest --test-dir tests/firmware/build -R <name> --output-on-failure  # gezielt

# Gerät: Entwicklungsbefehle über USB (Log bis zur passenden Zeile)
uv run dictula console --port COM5 --reset --until READY --timeout 15
uv run dictula console --port COM5 DLOGSTAT --until "DLOGSTAT recs" --timeout 60   # alle Aufnahmen prüfen
uv run dictula console --port COM5 "REC 30" --until "REC saved" --timeout 70           # Aufnahme 30 s simuliert, Drop-Zähler im Log
uv run dictula console --port COM5 "BENCH 250 o" --until "BENCH codec" --timeout 60     # Opus-Echtzeitfaktor (a = ADPCM)
uv run dictula status --port COM5 --list                                   # Protokoll: HELLO, STATUS, LIST
uv run dictula pull --port COM5 --out recordings                           # holen + COMMIT (recordings/ ist git-ignoriert)
uv run dictula console --port COM5 BATT --until BATT                         # Akku-Schätzung + Auto-Sleep-Statistik
uv run dictula console --port COM5 "AUTOSLEEP 30" --until AUTOSLEEP --timeout 5   # Auto-Light-Sleep trotz USB 30 s, dann Neustart
uv run dictula console --port COM5 SLEEPSTAT --until SLEEPSTAT                 # Ergebnis nach dem Neustart (Port ~35 s später öffnen)
uv run dictula config --port COM5 get                                         # Einstellungen (set name=wert)
uv run dictula console --port COM5 "IMUTEST 0" --until "IMUTEST stufe"       # IMU-Wake-Kette am Tisch (INT1 -> GPIO5)
uv run dictula console --port COM5 "DEEPTEST 5" --until "DEEP SLEEP" --timeout 5   # Deep Sleep 5 s, dann nach ~15 s: WAKEINFO
uv run dictula console --port COM5 WAKEINFO --until WAKEINFO                 # Wake-Grund, boot_id, Schlafdauer, Wake-to-Ready
uv run dictula ble-scan                                                       # Dictula in Funkreichweite?
uv run dictula console --port COM5 BLEPAIR --until Pairing-Fenster            # Pairing-Fenster öffnen (oder Dreifachklick)
uv run dictula status --ble --pair                                           # PC koppeln (alter Windows-Bond wird entfernt)
uv run dictula pull --ble --out recordings                                   # über BLE holen; gibt KB/s aus
uv run dictula console --port COM5 "BLEUSB 0" --until BLEUSB                  # Fenster-Test trotz USB; BLECLICK = Kurzklick
uv run dictula ota firmware/build/dictula.bin --port COM5        # Firmware-Update über USB (oder --ble), prüft danach die Build-Nummer
uv run dictula console --port COM5 OTAINFO --until OTAINFO        # laufender Slot und Zustand (2 = gültig)
cd firmware; ..\tools\scripts\idf.ps1 -B build_fail -DDICTULA_FW_BUILD=11 -DDICTULA_SELFTEST_FAIL=1 build   # defektes Testimage für den Rollback
uv run dictula console --port COM5 NORTEST --until "NORTEST done" --timeout 900    # 16-MB-Mustertest, LÖSCHT ALLES

# C-Format prüfen (clang-format 23 als uv-Dev-Abhängigkeit)
uv run clang-format --dry-run --Werror firmware/main/*.c firmware/components/*/src/*.c firmware/components/*/include/*.h tests/firmware/test_*.c tests/firmware/support/*.[ch]
```

```powershell
# Firmware bauen/flashen (aus firmware/)
..\tools\scripts\idf.ps1 build
..\tools\scripts\idf.ps1 -p COM5 flash
# Hardware V2 (ESP32-C6, Task_35): eigener Build-Ordner und eigene sdkconfig; set-target nur beim ersten Mal
..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 set-target esp32c6
..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 build
# Boot-Log ohne interaktiven Monitor (IDF-venv-Python bringt pyserial mit)
& "$env:USERPROFILE\.espressif\python_env\idf6.1_py3.12_env\Scripts\python.exe" ..\tools\scripts\serial_capture.py COM5 8 --reset
```

```bash

# App – Testpaket tests/app/ (Task_12)
cd tests/app && flutter test                     # alle
cd tests/app && flutter test test/<datei>_test.dart   # eine Datei
cd tests/app && DICTULA_SCREENSHOTS=build/screenshots flutter test test/ui/screenshots_test.dart   # PNGs 390x844 hell/dunkel mit Roboto für den Design-Abgleich
cd tests/app && DICTULA_README_SHOTS=../../docs/media/app flutter test test/ui/readme_screenshots_test.dart   # App-Bilder der README (docs/media/app/) neu rendern
uv run python tools/scripts/gen_design_tokens.py   # app/lib/ui/theme/tokens.g.dart aus docs/design/tokens.json neu erzeugen
uv run python tools/scripts/gen_ogg_vectors.py     # Ogg-Opus-Referenz (CLI) für CLI- und App-Test neu erzeugen
cd tests/app && DICTULA_ASR_MODEL=<Ordner mit encoder/decoder/joiner.int8.onnx, tokens.txt> flutter test test/transcribe/sherpa_integration_test.dart   # echte Erkennung (Windows-DLL aus sherpa_onnx_windows), sonst übersprungen
cd app && flutter build apk --debug                # baut die App (Gerätetest: adb install)
```

Befehle, die erst mit einem Task entstehen, trägt der jeweilige Agent hier nach, sobald sie laufen.

## Welche Tests wann ausführen

- Änderungen in `firmware/components/dictula_core/` → `ctest` in `tests/firmware/`.
- Änderungen in `tools/` → `uv run pytest`.
- Änderungen in `app/` → `flutter test` in `tests/app/`.
- Änderungen am Protokoll, Flash-Format oder an `tests/vectors/` → **alle drei** Suiten.
- Firmware-Code außerhalb von `dictula_core` (HAL, `main`) → **beide** Builds (V1 und V2) müssen durchlaufen; Verhalten wird am Gerät geprüft und im Task protokolliert.

## Fertig-Kriterien

Eine Aufgabe ist fertig, wenn mechanisch prüfbar gilt:

1. Die Suiten der betroffenen Bereiche laufen grün (Befehle oben).
2. `uv run ruff check .` und `uv run ruff format --check .` ohne Befund (bei Python-Änderungen).
3. `flutter analyze` ohne Befund und `dart format --set-exit-if-changed .` sauber (bei App-Änderungen).
4. `clang-format --dry-run --Werror` ohne Befund und `idf.py build` erfolgreich (bei Firmware-Änderungen).
5. Kein bestehender Test wurde geändert, gelöscht oder abgeschwächt (außer ausdrücklich beauftragt).

## Harte Regeln

- Bei fehlschlagendem Test wird die Implementierung korrigiert, nicht der Test.
- Höchstens 3 Reparaturversuche pro fehlschlagendem Test; danach anhalten und berichten.
- Muss ein bestehender Test geändert werden: Grund nennen und Freigabe abwarten.
- Kernlogik (Ring, Protokoll, FSMs, Zeitbasis, Akkumodell, Codec-Verpackung) wird immer auf dem Host getestet, nicht nur am Gerät.
- Hardware wird im Kern nie direkt angesprochen; Tests nutzen Fakes (z. B. NOR-Flash-Simulator mit Stromausfall-Injektion).

## Teststruktur

- SigV4 (R2-Upload): App (`tests/app/test/upload/sigv4_test.dart`) und CLI (`tests/tools/test_r2.py`) gegen die Beispiele der AWS-Doku in `tests/vectors/s3/sigv4_aws_examples.json`; der R2-Client der App gegen einen lokalen Testserver.
- Ogg-Opus-Ausgabe: CLI (`test_media.py`) und App (`media_test.dart`) erzeugen aus `tests/vectors/audio/ogg_opus_ref.json` byte-gleiche Dateien; die Referenz schreibt das CLI (mit mutagen geprüft).
- Entrauschen (Task_28): `test/transcribe/denoise_step_test.dart` (Schalter, Ausfall, Länge, Abtastrate), `test/transcribe/denoise_gate_test.dart` (SNR-Schätzung auf synthetischen Tonstößen, Schwelle 10 dB, 60-s-Blöcke), `test/transcribe/denoise_settings_test.dart`, `test/transcribe/denoise_model_test.dart`, `test/ui/denoise_tile_test.dart`, `test/transcribe/model_urls_pinned_test.dart` (Modell-URLs auf feste Commits). Mit echtem Modell (Testorakel: SI-SDR steigt bei weißem Rauschen 0 dB um ≥ 5 dB, gemessen 8,3 dB): `DICTULA_DENOISE_MODEL=<pfad>/dpdfnet_baseline.onnx flutter test test/transcribe/denoise_integration_test.dart`; ohne Variable übersprungen.
- Sync bei geschlossener App (Task_24): `test/pipeline/pipeline_test.dart` (Kette Sync → Erkennung → Assistent → Upload), `test/wake/wake_coordinator_test.dart` (Weckereignis mit `FakeWakeSource` aus `test/support/fake_wake_source.dart`: Einstellung aus, Reihenfolge, Trennen und `done`, Gerät unerreichbar, doppeltes Ereignis, Abbruch, gepuffertes Ereignis), `test/wake/auto_sync_test.dart`, `test/ui/device_settings_autosync_test.dart`, `test/ble/device_connection_suspend_test.dart`, `test/sync/sync_controller_init_test.dart`, `test/android/companion_manifest_test.dart`. Den Kotlin-Teil (CDM, Engine) prüft nur das Handy (`docs/test-checklist.md` 2.13). Kotlin kompilieren ohne Handy: `cd app/android; ./gradlew :app:compileDebugKotlin`.
- App-Tests nutzen `FakeDevice`/`FakeCentral` (`tests/app/test/support/`): simuliertes Gerät hinter `ByteLink` mit LIST/READ/COMMIT/DISCARD, das Antworten wie die Firmware in MTU-Stücke zerlegt und Verlust, Umordnung, Trennung nach n READs und CRC-Fehler beim COMMIT nachstellen kann. Widget-Tests mit Datei-I/O laufen über `tester.runAsync`. Echte BLE-Verbindungen prüft nur der Gerätetest am Handy.
- Echte Erkennung je Katalogmodell (Task_22): `DICTULA_ASR_DIR_PARAKEET_TDT_0_6B_V3_INT8=<ordner> DICTULA_ASR_DIR_CANARY_180M_FLASH_INT8=<ordner> flutter test test/transcribe/asr_catalog_integration_test.dart`. Unter Linux kommt die Bibliothek aus `sherpa_onnx_linux` im Pub-Cache.
- KI-Assistent mit echtem Modell (Task_23): `DICTULA_LLM_MODEL=<datei.gguf> flutter test test/assistant/llama_integration_test.dart` gegen das Orakel `tests/vectors/assistant/sorting.json` (mindestens 3 von 4). Die Laufzeit kommt über den Build-Hook von `llamadart`, auch für Linux.
- KiCad-Platine (Task_25): `tests/tools/test_kicad_board.py` liest `docs/hardware/kicad/dictula.kicad_pcb` als S-Expression und prüft Umriss, Netze der Modulpins gegen das Pinout, Mikrofon-Schalllöcher über den Gehäuseschlitzen, USB-C-Lage und Sperrflächen unter den Deckel-Niederhaltern; ERC und DRC (mit Schaltplan-Abgleich) laufen über `kicad-cli` und werden übersprungen, wenn KiCad 10 fehlt. Gehört zu Änderungen an `tools/scripts/kicad_build.py`.
- KiCad Hardware V2 (Task_32 ff.): `tests/tools/test_kicad_v2.py` exportiert die Netzliste von `docs/hardware/v2/kicad/dictula_v2.kicad_sch` mit `kicad-cli` und prüft: jedes bestückte Teil hat eine LCSC-Nummer, Testpads und Akkupads stehen nicht in der Stückliste, die K1-Option R13 ist DNP, die Modulpins entsprechen der Pintabelle in `docs/hardware/v2/README.md`, Taster auf einem LP-GPIO ohne Strap, Strap-Pins GPIO8/9 mit Pull-up und ohne Last, Mikrofon-Slots, Lader-Beschaltung, SD-Lastschalter aus im Reset, jeder Projekt-Footprint hat ein Pad je angeschlossenem Pin, Schallloch und Ankerpunkt des Mikrofon-Footprints, ERC ohne Fehler. Ab Task_33 zusätzlich die Platine `dictula_v2.kicad_pcb`: Umriss 22 × 33 mm mit 4 Kupferlagen und 0,8 mm, USB-C bündig im Ausschnitt, auf der Front nur LED, R/C und Testpads, Schalllöcher an der Konzeptposition, Antennenstreifen frei, Taster an der Seitenkante, Bauhöhen je Seite (`HEIGHT_MM`), Fertigungsdaten (BOM/CPL im JLCPCB-Format, beide Seiten, Gerber mit In1/In2) und DRC mit Schaltplan-Abgleich ohne Meldung. Seit dem Layout-Review zusätzlich: In1 ohne Leiterbahnen und als eine GND-Fläche, 3V3/SYS ≥ 0,4 mm, 10 µF am Modulpin, kein Via in einem Pad desselben Netzes, D2 an den Motorpads, +/−-Beschriftung. Neu erzeugen: `"C:/Program Files/KiCad/10.0/bin/python.exe" tools/scripts/kicad_build_v2.py` (Routing mit bis zu 5 Versuchen, je ~3–5 min; `V2_ROUTE_ATTEMPTS`). Netzlisten-Tests werden ohne KiCad 10 übersprungen. Gehört zu Änderungen an `tools/scripts/kicad_build_v2.py` und `tools/scripts/easyeda_import.py` (Footprints aus den JLCPCB/EasyEDA-Daten, Cache unter `docs/hardware/v2/kicad/build/easyeda/`, nicht eingecheckt).
- Gehäuse V3 (Task_34): `tests/tools/test_case_v2.py` prüft das Gehäuse-STL `docs/hardware/v2/mechanics/Gehaeuse_V3_Einbaulage.stl` (Schale und Deckel in Einbaulage) rechnerisch gegen die Platine: Punkte in Platine, Bauteilen (Courtyards aus `dictula_v2.kicad_pcb`, Höhen aus `HEIGHT_MM`), Akku und Schaumpolster, Schallkanälen, LED-Fenster und USB-Stecker müssen frei sein; Dichtringe, Auflagen, Wände und Tasterzunge müssen Material haben. Punkt-im-Netz per Strahl, ohne Zusatzpakete. Gehört zu Änderungen an `Gehaeuse_V3.sc` (STL danach neu exportieren) und an der Platzierung der Platine.
- Hardware V2 (Task_35): `test_pdm_decim.c` prüft den PDM-Dezimierer gegen einen Sigma-Delta-Modulator zweiter Ordnung als Orakel (Pegel, SNR ≥ 60 dB bei 300 Hz–6 kHz, Sperrbereich, Stille, Kanaltrennung, beide Takte, falsche Bitreihenfolge fällt auf); `tests/tools/test_pdm_filters.py` vergleicht die eingecheckte Tabelle `pdm_filters.c` mit `tools/scripts/gen_pdm_filters.py` und prüft die Filterkennwerte. `test_haptic.c` (Muster, Sperre bei aktiven Mikrofonen, Tastgrad), `test_batt_meter.c` (Kurve, Glättung, Laden entprellt, Abschaltgrenze), `test_proto_hw.c` (HELLO-Byte `hw`, V2-Standards), `test_sleep_pins_v2.c`. App: `tests/app/test/protocol/hardware_test.dart`, `settings/device_settings_v2_test.dart`, `ui/device_settings_v2_screen_test.dart` (`FakeDevice(hw: 1)`).
- Flash-Format 3 (Task_36): `test_sdlog_vectors.c` prüft Kopf-, Status-, Checkpoint- und Datenblöcke byte-genau gegen `tests/vectors/flash/format3.{json,h}` (erzeugt von `tools/scripts/gen_flash3_vectors.py`, nur struct + zlib); `test_sdlog.c` prüft Schreiben, Lesen, Markieren, Notizen, Ringumlauf ohne Altdaten, vollen Speicher, Start ohne Checkpoint und schneidet an **jedem** geschriebenen Block den Strom ab (abgerissener Block alt, neu oder Müll; `tests/firmware/support/blk_sim.c`). `tests/tools/test_flash3.py` liest Kartenabbilder des Generators mit `dictula_cli/flash3.py` (`uv run dictula flash-inspect <abbild> [--export <ordner>]`). App: `tests/app/test/sync/device_storage_test.dart` (Speicheranzeige je Hardware und Bitrate). Die App liest das Flash-Format nicht.
- Namensschema: C `tests/firmware/test_<modul>.c`, Python `tests/tools/test_<modul>.py`, Dart `tests/app/test/<bereich>/<name>_test.dart`.
- `tests/firmware/support/nor_sim.c` simuliert den W25Q128 (1→0, Erase auf 0xFF, Stromausfall nach N Operationen mit halb programmierten Bytes und halb gelöschten Sektoren); `test_dlog.c` schneidet an jeder Operation eines Szenarios den Strom ab.
- ADPCM-Orakel: `tests/vectors/audio/ima_adpcm_ref.{json,h}` aus `audioop` (Python 3.12) – neu erzeugen nur mit `uv run --python 3.12 --no-project python tools/scripts/gen_adpcm_vectors.py`. C-Tests finden Vektoren über das Include-Verzeichnis `tests/vectors`.
- Jede `tests/firmware/test_*.c` wird automatisch ein eigenes CTest-Programm (Glob in `tests/firmware/CMakeLists.txt`) mit eigenem `main()` (`UNITY_BEGIN/RUN_TEST/UNITY_END`). Gemeinsame Fakes liegen in `tests/firmware/support/`. Der Kern wird dort mit `-Wall -Wextra -Werror -Wconversion` gebaut.
- Protokoll-Vektoren `tests/vectors/protocol/frames.{json,h}` erzeugt `tools/scripts/gen_proto_vectors.py` unabhängig vom CLI-Code (nur struct + zlib); C (`test_proto.c`), Python (`test_proto.py`) und Dart (`tests/app/test/protocol/frame_test.dart`) prüfen dieselben Bytes. Ogg-Ausgabe wird mit `mutagen` (Dev-Abhängigkeit, eigene Ogg-Implementierung) als Orakel geprüft.
- Testvektoren: ein Ordner pro Thema (`tests/vectors/protocol/`, `tests/vectors/flash/`, `tests/vectors/audio/`); Dateien werden nie stillschweigend geändert, Änderungen gelten als Protokolländerung.
- Zeit wird immer injiziert (keine echte Uhr in Unit-Tests).

---
Pflege: Bei Änderungen an Testing-Suiten, Befehlen oder Teststruktur diese Datei sofort aktualisieren.
