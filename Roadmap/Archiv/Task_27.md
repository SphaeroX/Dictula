# Task_27: Firmware-Hinweise aus dem Elektronik-Review (Schlaf-Pins, IMU-Pullups, Brownout)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_27.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die per Firmware umsetzbaren Hinweise aus `docs/hardware/kicad/REVIEW.md`, Abschnitt C (Punkte 2–5), sind umgesetzt: definierte Pegel an Mikrofon- und Flash-Pins im Schlaf, interne Pullups an den offenen LSM6DSL-Pins, eine Brownout-Schwelle oberhalb des Flash-Minimums und ein Schutzschlaf nach einem Brownout-Reset.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_25 archiviert (Review liegt vor). Unabhängig von Task_24 (App/Android, keine gemeinsamen Dateien); auf Anweisung der startenden Session vor Task_24 umgesetzt.
- **Auftrag (2026-12-05):** Teil C des Reviews per Firmware umsetzen, Teil B (Platinenrevision) ausdrücklich nicht.
- **Nicht ändern:** Ruhestrom-Kennzahlen und `BM_CURRENT_UA`. Die kommen erst nach der µA-Messung (`docs/test-checklist.md` 5.4).
- **Betroffen:** `firmware/main/power.c`, `firmware/main/main.c`, `firmware/components/dictula_hal` (Mikrofon, IMU), `firmware/components/dictula_core` (neue reine Logik), `firmware/sdkconfig(.defaults)`, `docs/architecture.md`, `docs/test-checklist.md`.

## Umfang

**Gehört dazu:**

- **C2:** Nach dem Löschen des I2S-Kanals GPIO2 (SCK) und GPIO3 (WS) als Ausgang LOW; im Light Sleep über `gpio_sleep_sel_dis` behalten, im Deep Sleep mit `gpio_hold_en` halten. Auch beim Start (vor der ersten Aufnahme) LOW.
- **C3:** Flash-CLK (GPIO0) und -MOSI (GPIO20) im Schlaf definiert: Light Sleep über `gpio_sleep_sel_dis` (SPI-Ruhepegel bleibt getrieben), Deep Sleep als GPIO-Ausgang LOW mit Hold. CS (GPIO21) bleibt HIGH wie bisher.
- **C4:** LSM6DSL-Init setzt `PULL_UP_EN` (Bit 3) in `MASTER_CONFIG` (0x1A).
- **C5:** Brownout-Schwelle Stufe 4 (2,92 V) statt 7 (2,51 V). Nach einem Brownout-Reset ohne Funk in den Deep Sleep, bis USB erkannt wird (Brownout-Wächter).

**Gehört nicht dazu:**

- Platinenänderungen (Teil B).
- Änderung der Ruhestrom-Kennzahlen / `BM_CURRENT_UA` (C1).
- eFuse `UART_PRINT_CONTROL` (C7, irreversibel).

## Umsetzungsschritte

1. Reine Logik in `dictula_core`, TDD: `sleep_pins` (Pinplan für den Deep Sleep: Pin + Pegel), `brownout_guard` (Zustandsautomat des Schutzschlafs, RTC-Zustand mit Prüfwert), `lsm6dsl.h` (Registerkonstanten laut Datenblatt).
2. HAL: `hal_mic_park()` (SCK/WS LOW, nach Stop und beim Start), `hal_imu_init` setzt `PULL_UP_EN`.
3. `power.c`: Light-Sleep-Auswahl für CLK/MOSI/SCK/WS, Deep Sleep hält alle Pins aus dem Pinplan, `power_early_init` löst die Holds; Brownout-Wächter `power_brownout_guard()` vor `ble_init`.
4. `sdkconfig` / `sdkconfig.defaults`: Stufe 4.
5. Host-Tests, Firmware-Build, Doku (`docs/architecture.md`, `docs/test-checklist.md`).

## Tests

- Firmware (Unity/CTest): `test_sleep_pins` (alle fünf Pins mit richtigem Pegel, keine Doppelten, dazu die LSM6DSL-Registerkonstanten), `test_brownout_guard` (Brownout → Prüfen; ohne USB → Schlaf; mit USB → Weiterlaufen und Zustand gelöscht; Deep-Wake zählt hoch, nach `BOG_MAX_WAKES` normaler Start; Kaltstart / Müll im RTC-Speicher → normaler Start; normaler DEEP_IMU-Wake ohne Wächter → normaler Start).
- Firmware-Build mit `tools/scripts/idf.ps1 build`.
- Gerät (Nutzer): siehe `docs/test-checklist.md`, neue Punkte zu Brownout-Schwelle, Schutzschlaf und Ruhestrom mit den neuen Pin-Pegeln.

## Akzeptanzkriterien

- ctest grün, Firmware baut.
- Im Deep Sleep: CS HIGH, CLK/MOSI/SCK/WS LOW, alle gehalten; nach dem Wake normal funktionsfähig (Flash, Mikrofon).
- Nach einem Brownout-Reset startet kein Funk; ohne USB folgt Deep Sleep mit Timer-Prüfung, mit USB läuft das Gerät normal weiter.
- `docs/architecture.md` beschreibt Pinpegel im Schlaf, Brownout-Stufe und Wächter; Geräteprüfungen in `docs/test-checklist.md`.

## Offene Fragen / Annahmen

- Annahme: Prüfintervall im Schutzschlaf 5 min, USB-Fenster je Wake 1,5 s, nach 72 Wakes (6 h) ein normaler Startversuch (Laden am Netzteil ohne Host erkennt die Firmware nicht, C9). Bricht die Spannung dann wieder ein, greift der Wächter erneut.
- Annahme: Der Taster kann den C3 nicht aus dem Deep Sleep wecken (GPIO9). Im Schutzschlaf reagiert das Gerät deshalb nicht auf Tastendruck; das ist gewollt (Akku leer).

## Notizen zu diesem Task

- **Reihenfolge (2026-12-05):** Von einer anderen Session gezielt beauftragt, vor Task_24 umgesetzt (keine gemeinsamen Dateien, Task_24 ist App/Android).
- **Host-Tests:** `test_brownout_guard` (8 Fälle) und `test_sleep_pins` (4 Fälle, inkl. LSM6DSL-Konstanten) zuerst rot (Header fehlten), dann grün; alle 17 ctest-Suiten grün.
- **Build:** `tools/scripts/idf.ps1 build` ohne Fehler, `dictula.bin` 0xc93a0 Bytes (58 % frei). `build/config/sdkconfig.h`: `CONFIG_ESP_BROWNOUT_DET_LVL 4`.
- **Gerätetest (2026-12-05, COM5, nach Commit e3fd9d3 geflasht):** Boot ok, `SELFTEST imu who_am_i=0x6a OK` (mit `PULL_UP_EN`), `SELFTEST nor … OK`. `DEEPTEST 5` → Wake per Timer nach 5431 ms, `ready_after_wake=434 ms`. Danach `REC 3` → rec 61, 4,1 s, keine Drops: Mikrofon und Flash arbeiten nach dem Lösen der Holds. Offen für den Nutzer: Ruhestrom und Brownout (`docs/test-checklist.md` 5.10–5.14).
- **Entscheidungen:** Prüfintervall 5 min, USB-Fenster 1,5 s, nach 72 Prüfungen (6 h) ein normaler Startversuch. Der Wächter läuft nach `power_init` (Akkumodell bucht den Brownout, RTC-Zustand wird beim Einschlafen versiegelt, damit der nächste Wake die Zeit korrekt als Deep Sleep bucht) und vor `ble_init`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Praxis am Gerät durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- Deep-Sleep-Pins kommen aus `dictula_core/sleep_pins`; `power.c` gleicht die Nummern per `_Static_assert` mit `hal_pins.h` ab. Neue Pins, die im Schlaf einen Pegel brauchen, dort eintragen: `power_early_init` löst die Holds und `hold_sleep_pins()` setzt sie automatisch.
- `gpio_set_level` allein wirkt nicht auf Pins, die SPI/I2S über die GPIO-Matrix treiben; vor dem Hold deshalb `gpio_config` als Ausgang (schaltet auf `SIG_GPIO_OUT_IDX` um).
- `go_deep(timer_us, imu_wake)`: Der Schutzschlaf nach Brownout nutzt denselben Pfad ohne IMU-Wake. Ein Brownout vor `ota_confirm` führt beim Wake zum Rollback (Image unbestätigt) – sicher, Update dann wiederholen.
- Der Taster kann den C3 nicht aus dem Deep Sleep wecken; im Schutzschlaf reagiert das Gerät nur auf USB (geprüft alle 5 min).
